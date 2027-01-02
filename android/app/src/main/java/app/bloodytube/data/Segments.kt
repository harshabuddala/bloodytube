package app.bloodytube.data

import app.bloodytube.engine.read
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONArray
import java.net.URLEncoder
import java.security.MessageDigest

/** What to do when a video reaches a marked part. The order is kept in the settings by [key]. */
enum class Deed(val key: String, val title: String, val note: String) {
    Always("always", "Skip always", "Also when you go back to it"),
    Once("once", "Skip once", "Go back to it and it plays"),
    Ask("ask", "Show a button", "Skips when you press it"),
    Mark("mark", "Only show on the bar", "Plays as usual"),
    Off("off", "Ignore", "Not shown and not skipped"),
}

/** The kinds of parts people mark. [key] is SponsorBlock's own name and [color] is the one it uses on the bar. */
enum class PartKind(val key: String, val title: String, val note: String, val color: Long, val usual: Deed) {
    Sponsor("sponsor", "Sponsor", "Paid advertising inside the video", 0xFF00D400, Deed.Once),
    SelfPromo("selfpromo", "Self-promotion", "Unpaid: merchandise, donations, other channels", 0xFFFFFF00, Deed.Ask),
    Interaction("interaction", "Like and subscribe reminder", "Asking for likes, comments or subscriptions", 0xFFCC00FF, Deed.Ask),
    Intro("intro", "Intro", "An opening without content", 0xFF00FFFF, Deed.Ask),
    Outro("outro", "End cards and credits", "An ending without content", 0xFF0202ED, Deed.Ask),
    Preview("preview", "Preview or recap", "Shows what comes or what has been", 0xFF008FD6, Deed.Ask),
    Hook("hook", "Hook or greeting", "Teasers, greetings and goodbyes", 0xFF395699, Deed.Mark),
    Filler("filler", "Tangents and jokes", "Not needed to follow the video", 0xFF7300FF, Deed.Off),
    NoMusic("music_offtopic", "No music in a music video", "Talk or silence in a music video", 0xFFFF9900, Deed.Ask),
}

data class Part(val kind: PartKind, val from: Long, val to: Long, val uuid: String)

/** Marked parts of videos, from SponsorBlock. Only the start of a hash of the video's id is sent, so it does not learn which video is watched, unless [used] tells it. */
object Segments {
    private const val PLACE = "https://sponsor.ajay.app/api"
    private val kinds = JSONArray(PartKind.entries.map { it.key }).toString()
    private val known = object : LinkedHashMap<String, List<Part>>(32, 0.75f, true) {
        override fun removeEldestEntry(eldest: Map.Entry<String, List<Part>>) = size > 40
    }

    /** Null when SponsorBlock cannot be reached; empty when nobody has marked anything. */
    suspend fun of(id: String): List<Part>? = synchronized(known) { known[id] } ?: withContext(Dispatchers.IO) {
        try {
            val got = Web.get("$PLACE/skipSegments/${hash(id).take(5)}?categories=${URLEncoder.encode(kinds, "UTF-8")}&actionTypes=${URLEncoder.encode("[\"skip\"]", "UTF-8")}")
            when (got.code) { 200 -> parts(got.text, id); 404 -> emptyList(); else -> null }?.also { synchronized(known) { known[id] = it } }
        } catch (stop: CancellationException) { throw stop } catch (_: Exception) { null }
    }

    /** Tells SponsorBlock that a part was skipped, which is how the people who mark them see that it helps. */
    suspend fun used(part: Part) = withContext(Dispatchers.IO) {
        try { Web.post("$PLACE/viewedVideoSponsorTime?UUID=${URLEncoder.encode(part.uuid, "UTF-8")}"); Unit } catch (stop: CancellationException) { throw stop } catch (_: Exception) {}
    }

    /** The answer holds every video whose hash starts the same. */
    internal fun parts(text: String, id: String): List<Part> {
        val mine = JSONArray(text).read { it }.firstOrNull { it.optString("videoID") == id } ?: return emptyList()
        return mine.optJSONArray("segments").read { it }.mapNotNull { s ->
            val kind = PartKind.entries.firstOrNull { it.key == s.optString("category") }
            val times = s.optJSONArray("segment")
            if (kind == null || s.optString("actionType", "skip") != "skip" || times == null || times.length() < 2) return@mapNotNull null
            Part(kind, (times.optDouble(0, 0.0) * 1000).toLong().coerceAtLeast(0), (times.optDouble(1, 0.0) * 1000).toLong(), s.optString("UUID")).takeIf { it.to > it.from }
        }.sortedBy { it.from }
    }

    internal fun hash(id: String) = MessageDigest.getInstance("SHA-256").digest(id.toByteArray()).joinToString("") { "%02x".format(it) }
}
