package app.bloodytube.play

import app.bloodytube.engine.Film
import app.bloodytube.engine.Stream
import java.io.ByteArrayInputStream
import java.net.InetAddress
import java.net.Socket
import java.net.SocketException
import java.net.URI
import javax.xml.parsers.DocumentBuilderFactory
import org.junit.Assert.*
import org.junit.Test

class CastTest {
    private val picture = Stream("https://example.invalid/secret", "private", "video/mp4; codecs=\"avc1.640028\"", 3000000, 90123, 600, 499, 500, 999)
    private val sound = picture.copy(mime = "audio/webm; codecs=\"opus\"", initEnd = 99, indexStart = 100, indexEnd = 399)
    private val film = Film(picture, sound, 1280, 720, 30, listOf(720))

    @Test fun separateTracks() {
        val xml = dash(film)
        assertFalse(xml.contains("secret"))
        assertFalse(xml.contains("private"))
        val doc = DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(xml.byteInputStream())
        assertEquals("PT90.123S", doc.documentElement.getAttribute("mediaPresentationDuration"))
        fun attr(tag: String, i: Int, name: String) = doc.getElementsByTagName(tag).item(i).attributes.getNamedItem(name).nodeValue
        assertEquals("500-999", attr("SegmentBase", 0, "indexRange"))
        assertEquals("100-399", attr("SegmentBase", 1, "indexRange"))
        assertEquals("0-99", attr("Initialization", 1, "range"))
        assertEquals("avc1.640028", attr("Representation", 0, "codecs"))
        assertEquals("opus", attr("Representation", 1, "codecs"))
        assertEquals("picture", doc.getElementsByTagName("BaseURL").item(0).textContent)
        assertEquals("heard", doc.getElementsByTagName("BaseURL").item(1).textContent)
    }

    @Test fun musicOnly() {
        val xml = dash(sound)
        assertTrue(xml.contains("<BaseURL>sound</BaseURL>"))
        assertTrue(xml.contains("audio/webm"))
        assertFalse(xml.contains("video/"))
    }

    @Test fun rejectUnusableManifests() {
        for (bad in listOf(film.copy(ended = true), film.copy(live = "live"), film.copy(sound = sound.copy(indexEnd = 0)),
            film.copy(picture = picture.copy(mime = "video/mp4; codecs=\"/><bad")))) {
            assertThrows(IllegalArgumentException::class.java) { dash(bad) }
        }
    }

    @Test fun ranges() {
        assertEquals(8L..9L, byteRange("bytes=8-", 10))
        assertEquals(8L..9L, byteRange("bytes=-2", 10))
        assertEquals(0L..9L, byteRange("bytes=0-50", 10))
        assertEquals(0L..0L, byteRange("bytes=0-0", 10))
        for (bad in listOf("bytes=10-", "bytes=-0", "bytes=-", "bytes=4-1", "bytes=2-3,5-6", "bytes=999999999999999999999-")) {
            assertNull(byteRange(bad, 10))
        }
    }

    private val local = InetAddress.getByName("127.0.0.1")

    @Test fun rejectOtherDevices() {
        CastRelay(local, InetAddress.getByName("127.0.0.2")).use { relay ->
            val url = URI(relay.publish("sound", mapOf("sound" to { error("unexpected request") })))
            val reply = try { request(url, "GET") } catch (_: java.io.IOException) { "" }
            assertEquals("", reply)
        }
    }

    @Test fun serveOnlyPublishedPartsUntilDisconnect() {
        val bytes = "0123456789".toByteArray()
        val uri = CastRelay(local, local).use { relay ->
            val url = URI(relay.publish("picture", mapOf("picture" to {
                CastPart("video/mp4", 10) { at, n -> ByteArrayInputStream(bytes, at.toInt(), n.toInt()) }
            })))
            assertTrue(request(url, "GET").endsWith("\r\n\r\n0123456789"))
            val partial = request(url, "GET", "range: bytes=3-6\r\n")
            assertTrue(partial.startsWith("HTTP/1.1 206"))
            assertTrue(partial.contains("Content-Range: bytes 3-6/10"))
            assertTrue(partial.endsWith("\r\n\r\n3456"))
            assertTrue(request(url, "GET", "Range: bytes=-2\r\n").endsWith("\r\n\r\n89"))
            assertTrue(request(url, "HEAD").endsWith("\r\n\r\n"))
            assertTrue(request(url, "OPTIONS").contains("Access-Control-Allow-Origin: *"))
            assertTrue(request(url, "GET", "Range: bytes=10-\r\n").startsWith("HTTP/1.1 416"))
            assertTrue(request(url, "GET", path = "/picture").startsWith("HTTP/1.1 404"))
            assertTrue(request(url, "POST").startsWith("HTTP/1.1 405"))
            url
        }
        assertDisconnected(uri)
    }
}

private fun request(uri: URI, method: String, range: String = "", path: String = uri.path) =
    Socket(uri.host, uri.port).use {
        it.soTimeout = 3000
        it.getOutputStream().write("$method $path HTTP/1.1\r\nHost: localhost\r\n$range\r\n".toByteArray())
        it.getInputStream().bufferedReader().readText()
    }

internal fun assertDisconnected(uri: URI) {
    // Closing a listener can refuse the connection, reset it or return EOF to a pending client.
    val reply = try { request(uri, "GET") } catch (_: SocketException) { "" }
    assertEquals("Relay still responded after disconnect", "", reply)
}
