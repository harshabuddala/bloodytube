package app.bloodytube.play

import app.bloodytube.engine.Film
import app.bloodytube.engine.Stream

/** A static presentation. The receiver resolves each BaseURL relative to the private queue entry. */
internal fun dash(film: Film): String {
    require(film.live.isEmpty() && !film.ended)
    val dimensions = "width=\"${film.width}\" height=\"${film.height}\""
    return manifest(film.picture.durationMs, film.picture.representation("picture", "video", dimensions), film.sound.representation("heard", "audio"))
}

internal fun dash(song: Stream): String = manifest(song.durationMs, song.representation("sound", "audio"))

private fun manifest(ms: Long, vararg tracks: String): String {
    require(ms > 0)
    val duration = "PT${ms / 1000}.${(ms % 1000).toString().padStart(3, '0')}S"
    return """
        <MPD xmlns="urn:mpeg:dash:schema:mpd:2011" type="static" profiles="urn:mpeg:dash:profile:isoff-on-demand:2011" mediaPresentationDuration="$duration" minBufferTime="PT2S">
          <Period start="PT0S">
            ${tracks.joinToString("\n            ")}
          </Period>
        </MPD>
    """.trimIndent()
}

private fun Stream.representation(part: String, kind: String, dimensions: String = ""): String {
    val type = mime.substringBefore(';')
    val codec = mime.substringAfter("codecs=", "").trim(' ', '"')
    require(type in listOf("$kind/mp4", "$kind/webm") && codec.matches(Regex("[a-zA-Z0-9.]+")))
    require(initEnd > 0 && indexStart > initEnd && indexEnd >= indexStart)
    return """<AdaptationSet contentType="$kind" mimeType="$type">
              <Representation id="$part" codecs="$codec" bandwidth="${bitrate.coerceAtLeast(1)}" $dimensions>
                <BaseURL>$part</BaseURL>
                <SegmentBase indexRange="$indexStart-$indexEnd"><Initialization range="0-$initEnd"/></SegmentBase>
              </Representation>
            </AdaptationSet>"""
}
