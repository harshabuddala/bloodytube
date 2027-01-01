package app.bloodytube.play

import java.io.Closeable
import java.io.InputStream
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.UUID
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.SynchronousQueue
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

internal class CastPart(val type: String, val size: Long, val open: (Long, Long) -> InputStream)

/** One session, one receiver. Paths are random capabilities for specific tracks, never file names or upstream URLs. */
internal class CastRelay(local: InetAddress, private val receiver: InetAddress) : Closeable {
    private val server = ServerSocket(0, 8, local)
    private val clients = ConcurrentHashMap.newKeySet<Socket>()
    private val parts = ConcurrentHashMap<String, () -> CastPart>()
    private val workers = ThreadPoolExecutor(0, 8, 15, TimeUnit.SECONDS, SynchronousQueue())

    init {
        thread(name = "Cast relay") {
            while (!server.isClosed) {
                val socket = try { server.accept() } catch (_: java.io.IOException) { break }
                if (socket.inetAddress != receiver) { socket.close(); continue }
                clients.add(socket)
                try {
                    workers.execute {
                        try { socket.use { serve(it) } }
                        catch (_: java.io.IOException) { /* A seek cancels outstanding requests. */ }
                        finally { clients.remove(socket) }
                    }
                } catch (_: java.util.concurrent.RejectedExecutionException) {
                    clients.remove(socket)
                    socket.close()
                }
            }
        }
    }

    fun publish(name: String, tracks: Map<String, () -> CastPart>): String {
        val path = "/${UUID.randomUUID()}/"
        tracks.forEach { (part, open) -> parts[path + part] = open }
        return "http://${server.inetAddress.hostAddress}:${server.localPort}$path$name"
    }

    override fun close() {
        server.close()
        workers.shutdownNow()
        clients.forEach { try { it.close() } catch (_: java.io.IOException) {} }
        parts.clear()
    }

    private fun serve(socket: Socket) {
        socket.soTimeout = 5000
        val input = socket.getInputStream().buffered()
        val output = socket.getOutputStream()
        fun reply(status: String, length: Long = 0, headers: String = "") {
            val cors = "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: GET, HEAD, OPTIONS\r\n" +
                "Access-Control-Allow-Headers: Range, Content-Type\r\nAccess-Control-Expose-Headers: Content-Range, Accept-Ranges\r\n"
            output.write(("HTTP/1.1 $status\r\nConnection: close\r\nCache-Control: no-store\r\n" +
                "Content-Length: $length\r\n$cors$headers\r\n").toByteArray())
        }
        val request = StringBuilder()
        while (!request.endsWith("\r\n\r\n")) {
            if (request.length >= 8192) return reply("431 Request Header Fields Too Large")
            val b = input.read()
            if (b < 0) return
            request.append(b.toChar())
        }
        val lines = request.toString().split("\r\n")
        val start = lines.first().split(' ')
        if (start.size != 3) return reply("400 Bad Request")
        val resolve = parts[start[1]] ?: return reply("404 Not Found")
        when (start[0]) {
            "OPTIONS" -> return reply("204 No Content")
            "GET", "HEAD" -> Unit
            else -> return reply("405 Method Not Allowed")
        }
        val part = try { resolve() } catch (_: Exception) { return reply("502 Bad Gateway") }
        val ranges = lines.filter { it.startsWith("Range:", ignoreCase = true) }
        val range = when (ranges.size) {
            0 -> 0L until part.size
            1 -> byteRange(ranges[0].substringAfter(':').trim(), part.size)
            else -> null
        } ?: return reply("416 Range Not Satisfiable", headers = "Content-Range: bytes */${part.size}\r\n")
        val length = range.last - range.first + 1
        val headers = "Content-Type: ${part.type}\r\nAccept-Ranges: bytes\r\n"
        fun ok() {
            if (ranges.isEmpty()) reply("200 OK", length, headers)
            else reply("206 Partial Content", length, headers + "Content-Range: bytes ${range.first}-${range.last}/${part.size}\r\n")
        }
        if (start[0] == "HEAD") return ok()
        val data = try { part.open(range.first, length) } catch (_: Exception) { return reply("502 Bad Gateway") }
        data.use { ok(); it.copyTo(output, 32 * 1024) }
    }
}

private val singleRange = Regex("bytes=([0-9]*)-([0-9]*)", RegexOption.IGNORE_CASE)

internal fun byteRange(header: String, size: Long): LongRange? {
    val (start, end) = singleRange.matchEntire(header)?.destructured ?: return null
    val first = if (start.isEmpty()) (size - (end.toLongOrNull() ?: return null)).coerceAtLeast(0) else start.toLongOrNull() ?: return null
    val last = if (start.isEmpty() || end.isEmpty()) size - 1 else minOf(end.toLongOrNull() ?: return null, size - 1)
    return if (first in 0..last) first..last else null
}
