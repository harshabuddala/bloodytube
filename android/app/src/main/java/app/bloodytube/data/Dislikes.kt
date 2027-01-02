package app.bloodytube.data

import android.content.Context
import android.content.SharedPreferences
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.IOException
import java.net.URLEncoder
import java.security.MessageDigest
import java.security.SecureRandom
import java.util.Base64

/** What the owner thinks of a video, as Return YouTube Dislike counts it. */
enum class Verdict(val value: Int) { Liked(1), None(0), Disliked(-1) }

/** [count] as it was when asked; [mine] says whether the owner's own dislike was already given then. */
data class Disliked(val count: Long, val mine: Boolean) {
    fun shown(now: Boolean): Long = (count + (if (now) 1 else 0) - (if (mine) 1 else 0)).coerceAtLeast(0)
}

/** Dislikes of videos from Return YouTube Dislike, and the owner's own votes sent there under a random name. */
object Dislikes {
    private const val PLACE = "https://returnyoutubedislikeapi.com"
    private const val LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
    private const val TRIES = 4
    private const val REST_MS = 5 * 60_000L
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    private val oneByOne = Mutex()
    private lateinit var prefs: SharedPreferences
    @Volatile private var restUntil = 0L
    private val known = object : LinkedHashMap<String, Disliked>(32, 0.75f, true) {
        override fun removeEldestEntry(eldest: Map.Entry<String, Disliked>) = size > 60
    }

    fun open(context: Context) { prefs = context.applicationContext.getSharedPreferences("votes", Context.MODE_PRIVATE) }

    /** Null when it is switched off or not known. */
    suspend fun of(id: String): Disliked? {
        if (!Settings.dislikes.value) return null
        synchronized(known) { known[id] }?.let { return it }
        if (System.currentTimeMillis() < restUntil) return null
        val mine = id in Keep.disliked.value
        return withContext(Dispatchers.IO) {
            try {
                val got = Web.get("$PLACE/votes?videoId=${URLEncoder.encode(id, "UTF-8")}")
                if (got.code == 429) restUntil = System.currentTimeMillis() + REST_MS
                if (got.code == 200) count(got.text)?.let { Disliked(it, mine) }?.also { synchronized(known) { known[id] = it } } else null
            } catch (stop: CancellationException) { throw stop } catch (_: Exception) { null }
        }
    }

    internal fun count(text: String): Long? = JSONObject(text).run { if (optBoolean("deleted") || !has("dislikes")) null else getLong("dislikes").coerceAtLeast(0) }

    /** Keeps the verdict on this phone and sends it on. A vote that does not arrive is let go: it is one of many. */
    fun judge(id: String, verdict: Verdict) {
        Keep.dislike(id, verdict == Verdict.Disliked)
        if (!Settings.dislikes.value) return
        scope.launch { try { oneByOne.withLock { vote(id, verdict) } } catch (stop: CancellationException) { throw stop } catch (_: Exception) {} }
    }

    private suspend fun vote(id: String, verdict: Verdict, again: Boolean = true) {
        val who = prefs.getString("name", null) ?: register()
        val solution = try {
            solved { send("/interact/vote", JSONObject().put("userId", who).put("videoId", id).put("value", verdict.value)) }
        } catch (e: Unknown) {
            if (!again) throw e
            prefs.edit().remove("name").apply()
            return vote(id, verdict, false)
        }
        confirm(send("/interact/confirmVote", JSONObject().put("userId", who).put("videoId", id).put("solution", solution)))
    }

    private suspend fun register(): String = newName().also { join(it); prefs.edit().putString("name", it).apply() }

    internal suspend fun join(name: String) {
        val path = "/puzzle/registration?userId=$name"
        confirm(send(path, JSONObject().put("solution", solved { withContext(Dispatchers.IO) { Web.get(PLACE + path) } })))
    }

    internal fun newName(): String { val dice = SecureRandom(); return String(CharArray(36) { LETTERS[dice.nextInt(LETTERS.length)] }) }

    /** The random name is not known there any more. */
    private class Unknown : IOException("unknown name")

    private suspend fun send(path: String, what: JSONObject) = withContext(Dispatchers.IO) { Web.post(PLACE + path, what.toString()) }
    private fun confirm(a: Answer) { if (a.code != 200 || a.text.trim() != "true") throw IOException("answer ${a.code}") }

    /** About one puzzle in twenty has no solution within reach, so another is asked for. */
    private suspend fun solved(ask: suspend () -> Answer): String {
        repeat(TRIES) {
            val a = ask()
            if (a.code == 401) throw Unknown()
            if (a.code != 200) throw IOException("answer ${a.code}")
            val puzzle = JSONObject(a.text)
            solve(puzzle.getString("challenge"), puzzle.getInt("difficulty"))?.let { return it }
        }
        throw IOException("no solution")
    }

    /** A little work that keeps robots from voting: a number which, put before the challenge, gives a hash with enough zero bits in front. */
    internal suspend fun solve(challenge: String, difficulty: Int): String? = withContext(Dispatchers.Default) {
        val given = Base64.getDecoder().decode(challenge)
        if (given.size != 16 || difficulty !in 0..24) return@withContext null
        val room = ByteArray(20).also { given.copyInto(it, 4) }
        val sha = MessageDigest.getInstance("SHA-512")
        for (n in 0 until (3 shl difficulty)) {
            if (n and 0xFFF == 0) ensureActive()
            for (i in 0..3) room[i] = (n ushr (8 * i)).toByte()
            if (zeroBits(sha.digest(room)) >= difficulty) return@withContext Base64.getEncoder().encodeToString(room.copyOf(4))
        }
        null
    }

    internal fun zeroBits(hash: ByteArray): Int {
        val at = hash.indexOfFirst { it.toInt() != 0 }
        return if (at < 0) hash.size * 8 else at * 8 + Integer.numberOfLeadingZeros(hash[at].toInt() and 0xFF) - 24
    }
}

/** 1234 as 1.2K, the way YouTube writes likes. */
fun shortCount(n: Long): String {
    val (size, sign) = when { n < 1000 -> return n.toString(); n < 1_000_000 -> 1000L to "K"; n < 1_000_000_000 -> 1_000_000L to "M"; else -> 1_000_000_000L to "B" }
    val tenths = n * 10 / size
    return if (tenths < 100 && tenths % 10 != 0L) "${tenths / 10}.${tenths % 10}$sign" else "${tenths / 10}$sign"
}
