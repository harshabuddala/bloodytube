package app.bloodytube.play

import androidx.media3.common.C
import androidx.media3.common.MediaItem
import androidx.media3.common.Player
import app.bloodytube.data.Deed
import app.bloodytube.data.Part
import app.bloodytube.data.Segments
import app.bloodytube.data.Settings
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.merge
import kotlinx.coroutines.launch

/** The marked parts of the video [id]: all that show on the bar, the one a button is offered for, and the one just skipped. */
data class Marks(val id: String = "", val parts: List<Part> = emptyList(), val ask: Part? = null, val skipped: Part? = null)

/** What to do at one moment: jump over [jump], or offer [ask] and look again at [next]. */
internal data class Turn(val jump: Part? = null, val ask: Part? = null, val next: Long? = null)

/** A seek to the end lands just before it, where nothing is left to skip. */
private const val END_MS = 250L

/** [spared] are parts that were skipped once or brought back, and now play. A part that is the whole video is never skipped by itself. */
internal fun turnAt(at: Long, lengthMs: Long, parts: List<Part>, spared: Set<String>, playing: Boolean, deed: (Part) -> Deed): Turn {
    val here = parts.filter { at >= it.from && at < minOf(it.to, lengthMs - END_MS) && deed(it) != Deed.Mark }
    val jump = if (!playing) null else here.filter { (deed(it) == Deed.Always || deed(it) == Deed.Once) && it.uuid !in spared && !(it.from < 1000 && it.to >= lengthMs - 1000) }.maxByOrNull { it.to }
    return Turn(jump, here.minByOrNull { it.to }, parts.flatMap { listOf(it.from, it.to) }.filter { it > at }.minOrNull())
}

/** Skips marked parts of videos. It lives with the player in the service, so it also works in the small window and with the screen off. Main thread only. */
object Skips {
    private const val SAID_MS = 5000L
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private val marksNow = MutableStateFlow(Marks())
    val marks: StateFlow<Marks> = marksNow
    private var player: Player? = null
    private var found = Marks()
    private val spared = HashSet<String>()
    private var choices: Job? = null
    private var finding: Job? = null
    private var watching: Job? = null
    private var saying: Job? = null

    private val ear = object : Player.Listener {
        override fun onMediaItemTransition(item: MediaItem?, reason: Int) {
            if (reason == Player.MEDIA_ITEM_TRANSITION_REASON_REPEAT || idOf(item) != found.id) spared.clear()
            find()
        }
        override fun onEvents(player: Player, events: Player.Events) {
            if (events.containsAny(Player.EVENT_IS_PLAYING_CHANGED, Player.EVENT_POSITION_DISCONTINUITY, Player.EVENT_PLAYBACK_PARAMETERS_CHANGED, Player.EVENT_TIMELINE_CHANGED)) watch()
        }
    }

    fun attach(to: Player) {
        detach()
        player = to
        to.addListener(ear)
        choices = scope.launch { merge(Settings.skips.flow, *Settings.deeds.values.map { it.flow }.toTypedArray()).collect { find() } }
    }

    fun detach() {
        choices?.cancel(); finding?.cancel(); watching?.cancel(); saying?.cancel()
        player?.removeListener(ear); player = null
        spared.clear(); found = Marks(); marksNow.value = Marks()
    }

    private fun deed(p: Part) = Settings.deeds.getValue(p.kind).value

    /** Empty for songs and Shorts, which are left alone. */
    private fun idOf(item: MediaItem?) = item?.takeIf { it.mediaId.startsWith("video:") && it.mediaMetadata.extras?.getBoolean("short") != true }?.mediaId?.substringAfter(':').orEmpty()

    private fun find() {
        finding?.cancel()
        val id = if (Settings.skips.value) idOf(player?.currentMediaItem) else ""
        if (id != found.id) { saying?.cancel(); found = Marks(id); marksNow.value = found; watching?.cancel() }
        if (id.isEmpty()) return
        finding = scope.launch {
            val all = Segments.of(id) ?: return@launch
            found = Marks(id, all)
            marksNow.value = marksNow.value.copy(id = id, parts = all.filter { deed(it) != Deed.Off }, ask = null)
            watch()
        }
    }

    /** Sleeps from one edge of a part to the next, so nothing runs while there is nothing to skip. */
    private fun watch() {
        watching?.cancel()
        watching = scope.launch { while (true) delay(look() ?: break) }
    }

    private fun look(): Long? {
        val p = player ?: return null
        val parts = marksNow.value.parts
        if (parts.isEmpty()) return null
        if (p.duration == C.TIME_UNSET || p.isCurrentMediaItemLive) { ask(null); return null }
        val at = p.currentPosition
        val turn = turnAt(at, p.duration, parts, spared, p.isPlaying, ::deed)
        if (turn.jump != null) { jump(turn.jump); return null }
        ask(turn.ask)
        return if (p.isPlaying && turn.next != null) ((turn.next - at) / p.playbackParameters.speed).toLong().coerceAtLeast(10) else null
    }

    private fun ask(part: Part?) { if (marksNow.value.ask != part) marksNow.value = marksNow.value.copy(ask = part) }

    private fun jump(part: Part) {
        val p = player ?: return
        if (deed(part) != Deed.Always) spared += part.uuid
        marksNow.value = marksNow.value.copy(ask = null, skipped = part)
        saying?.cancel()
        saying = scope.launch { delay(SAID_MS); marksNow.value = marksNow.value.copy(skipped = null) }
        if (Settings.countSkips.value) scope.launch { Segments.used(part) }
        p.seekTo(minOf(part.to, p.duration))
    }

    /** The button was pressed. */
    fun skip() { marksNow.value.ask?.let(::jump) }

    /** Goes back to what was just skipped and lets it play. */
    fun undo() {
        val part = marksNow.value.skipped ?: return
        saying?.cancel()
        spared += part.uuid
        marksNow.value = marksNow.value.copy(skipped = null)
        player?.seekTo(part.from)
    }
}
