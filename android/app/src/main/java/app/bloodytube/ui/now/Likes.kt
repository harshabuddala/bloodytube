package app.bloodytube.ui.now

import android.content.Context
import android.content.Intent
import android.os.SystemClock
import android.widget.Toast
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import app.bloodytube.data.Account
import app.bloodytube.data.Keep
import app.bloodytube.data.Who
import app.bloodytube.data.YouTube
import app.bloodytube.engine.Track
import app.bloodytube.engine.Trouble
import app.bloodytube.ui.music.Held
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch

/** A guest's likes stay on the phone; a member's are the ones of the channel in use. Saving one outlives the page that asked. */
internal object Likes {
    private const val MOST = 5000
    private const val FRESH_MS = 10 * 60_000L
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var owner by mutableStateOf("")
    private var listed by mutableStateOf(emptySet<String>())
    /** What was pressed here, which counts over what the list said. */
    private val pressed = mutableStateMapOf<String, Boolean>()
    private var readAt: Long? = null
    private var reading: Job? = null

    @Composable
    fun has(id: String): Boolean {
        val who by Account.who.collectAsState()
        val channel by Account.channel.collectAsState()
        val kept by Keep.likedSongs.collectAsState()
        if (who !is Who.Member) return kept.any { it.id == id }
        LaunchedEffect(channel, id) { read() }
        return owner == Account.session && (pressed[id] ?: (id in listed))
    }

    private fun own() {
        if (owner == Account.session) return
        reading?.cancel()
        owner = Account.session
        listed = emptySet(); pressed.clear(); readAt = null
    }

    private fun read() {
        own()
        if (reading?.isActive == true || readAt?.let { SystemClock.elapsedRealtime() - it < FRESH_MS } == true) return
        val asked = owner
        reading = scope.launch {
            val all = HashSet<String>()
            var next = ""
            do {
                val page = try { YouTube.likes(next) } catch (e: CancellationException) { throw e } catch (e: Exception) { return@launch }
                if (asked != Account.session) return@launch
                page.tracks.forEach { all += it.id }
                listed = listed + all
                next = page.next
            } while (next.isNotEmpty() && all.size < MOST)
            listed = all
            readAt = SystemClock.elapsedRealtime()
        }
    }

    fun set(context: Context, track: Track, on: Boolean) {
        if (!Account.signedIn) return Keep.likeSong(track, on)
        own()
        mark(track, on)
        val asked = owner
        val app = context.applicationContext
        scope.launch {
            try { YouTube.rate(track.id, on) } catch (e: CancellationException) { throw e } catch (e: Exception) {
                if (asked == Account.session && pressed[track.id] == on) mark(track, !on)
                Toast.makeText(app, (e as? Trouble)?.message ?: "YouTube did not save this like", Toast.LENGTH_LONG).show()
            }
        }
    }

    private fun mark(track: Track, on: Boolean) {
        pressed[track.id] = on
        Held.likes?.takeIf { it.loaded }?.edit { all -> all.filter { it.id != track.id }.let { if (on) listOf(track) + it else it } }
    }
}

internal fun share(context: Context, id: String) {
    val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, "https://music.youtube.com/watch?v=$id")
    context.startActivity(Intent.createChooser(send, null))
}
