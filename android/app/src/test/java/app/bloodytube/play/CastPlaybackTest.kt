package app.bloodytube.play

import app.bloodytube.engine.Film
import app.bloodytube.engine.Stream
import java.io.ByteArrayInputStream
import java.io.File
import java.net.InetAddress
import java.net.URI
import java.util.concurrent.TimeUnit
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

/** Exercises the production manifest and HTTP server with a real DASH player, without a Cast session. */
class CastPlaybackTest {
    @get:Rule val temp = TemporaryFolder()

    @Test fun videoWithAac() = play(video = true, opus = false)
    @Test fun videoWithOpus() = play(video = true, opus = true)
    @Test fun aacOnly() = play(video = false, opus = false)
    @Test fun opusOnly() = play(video = false, opus = true)

    private fun runTool(vararg command: String) {
        val process = ProcessBuilder(*command).directory(temp.root).inheritIO().start()
        try {
            check(process.waitFor(60, TimeUnit.SECONDS)) { "${command.first()} timed out" }
            check(process.exitValue() == 0) { "${command.first()} exited with ${process.exitValue()}" }
        } finally {
            process.destroyForcibly()
        }
    }

    private fun generate(name: String, source: String, vararg options: String): ByteArray {
        runTool("ffmpeg", "-loglevel", "error", "-nostdin", "-f", "lavfi", "-i", "$source:duration=24",
            *options, "-threads", "2", name)
        return File(temp.root, name).readBytes()
    }

    private fun play(video: Boolean, opus: Boolean) {
        val flags = "+dash+global_sidx+skip_trailer"
        val tone = "sine=frequency=443"
        val audio = if (opus) generate("a.webm", tone, "-c:a", "libopus", "-cluster_time_limit", "2000", "-cues_to_front", "1", "-dash", "1")
            else generate("a.mp4", tone, "-c:a", "aac", "-frag_duration", "2000000", "-movflags", flags)
        val sound = if (opus) audio.track("audio/webm", "opus") else audio.track("audio/mp4", "mp4a.40.2")
        val tracks = mutableMapOf<String, () -> CastPart>()
        tracks[if (video) "heard" else "sound"] = { audio.part(sound.mime.substringBefore(';')) }
        val xml = if (video) {
            val bytes = generate("v.mp4", "testsrc2=size=320x180:rate=24", "-c:v", "libx264", "-profile:v", "baseline",
                "-level", "3.0", "-g", "48", "-bf", "0", "-movflags", flags)
            tracks["picture"] = { bytes.part("video/mp4") }
            val picture = bytes.track("video/mp4", "avc1.42c01e")
            dash(Film(picture, sound, 320, 180, 24, listOf(180)))
        } else dash(sound)
        tracks["play.mpd"] = { xml.toByteArray().part("application/dash+xml") }

        val local = InetAddress.getByName("127.0.0.1")
        val manifest = CastRelay(local, local).use { relay ->
            val url = relay.publish("play.mpd", tracks)
            val script = File(System.getProperty("castTestDir"), "play.mjs")
            runTool("node", script.absolutePath, url, if (video) "video" else "audio")
            URI(url)
        }
        assertDisconnected(manifest)
    }

    private fun ByteArray.part(mime: String) = CastPart(mime, size.toLong()) { start, length ->
        ByteArrayInputStream(this, start.toInt(), length.toInt())
    }

    // Read byte offsets from the generated fixture. FFmpeg versions can change the header sizes.
    private fun ByteArray.track(type: String, codec: String): Stream {
        val data = toString(Charsets.ISO_8859_1)
        val webm = type == "audio/webm"
        // WebM's SeekHead also names Cues. The actual Cues follow Tracks and precede the first Cluster.
        val index = if (webm) data.indexOf("\u001c\u0053\u00bb\u006b", data.indexOf("A_OPUS")) else data.indexOf("sidx") - 4
        val media = if (webm) data.indexOf("\u001f\u0043\u00b6\u0075", index) else data.indexOf("moof") - 4
        check(index > 0 && media > index) { "Missing segment index for $type" }
        return Stream("", "", "$type; codecs=\"$codec\"", size * 8L / 24, 24_000, 600,
            index - 1L, index.toLong(), media - 1L)
    }
}
