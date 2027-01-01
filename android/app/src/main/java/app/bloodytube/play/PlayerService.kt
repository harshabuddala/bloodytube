package app.bloodytube.play

import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.annotation.OptIn
import androidx.media3.common.AudioAttributes
import androidx.media3.common.C
import androidx.media3.common.MediaItem
import androidx.media3.common.MediaMetadata
import androidx.media3.common.MimeTypes
import androidx.media3.common.PlaybackException
import androidx.media3.common.Player
import androidx.media3.common.util.UnstableApi
import androidx.media3.datasource.DefaultHttpDataSource
import androidx.media3.datasource.FileDataSource
import androidx.media3.exoplayer.DefaultLoadControl
import androidx.media3.exoplayer.DefaultRenderersFactory
import androidx.media3.exoplayer.ExoPlayer
import androidx.media3.exoplayer.audio.AudioSink
import androidx.media3.exoplayer.drm.DrmSessionManagerProvider
import androidx.media3.exoplayer.hls.HlsMediaSource
import androidx.media3.exoplayer.mediacodec.MediaCodecSelector
import androidx.media3.exoplayer.source.MediaSource
import androidx.media3.exoplayer.source.MergingMediaSource
import androidx.media3.exoplayer.source.ProgressiveMediaSource
import androidx.media3.exoplayer.upstream.LoadErrorHandlingPolicy
import androidx.media3.session.LibraryResult
import androidx.media3.session.MediaLibraryService
import androidx.media3.session.MediaSession
import androidx.media3.session.SessionError
import app.bloodytube.MainActivity
import app.bloodytube.data.Keep
import app.bloodytube.data.Settings
import app.bloodytube.data.Side
import app.bloodytube.data.YouTube
import app.bloodytube.engine.*
import com.google.common.collect.ImmutableList
import com.google.common.util.concurrent.Futures
import com.google.common.util.concurrent.ListenableFuture
import com.google.common.util.concurrent.SettableFuture
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import java.util.concurrent.ConcurrentHashMap

/** Owns the player, so sound goes on with the app closed or the screen off. */
@OptIn(UnstableApi::class)
class PlayerService : MediaLibraryService() {
    private var session: MediaLibrarySession? = null
    private var rebuild: Rebuild? = null

    override fun onCreate() {
        super.onCreate()
        val renderers = object : DefaultRenderersFactory(this) {
            override fun buildAudioSink(context: Context, enableFloatOutput: Boolean, enableAudioOutputPlaybackParams: Boolean): AudioSink? =
                super.buildAudioSink(context, enableFloatOutput, enableAudioOutputPlaybackParams)?.let { ListeningSink(it) }
        }.setMediaCodecSelector { mime, secure, tunnel ->
            // The emulator's own decoder draws at a wrong scale once a live stream changes size. Phones do not have it.
            MediaCodecSelector.DEFAULT.getDecoderInfos(mime, secure, tunnel).let { all -> all.filter { "goldfish" !in it.name }.ifEmpty { all } }
        }
        val player = ExoPlayer.Builder(this, renderers, Sources())
            .setAudioAttributes(AudioAttributes.Builder().setUsage(C.USAGE_MEDIA).setContentType(C.AUDIO_CONTENT_TYPE_MUSIC).build(), true)
            .setHandleAudioBecomingNoisy(true)
            .setWakeMode(C.WAKE_MODE_NETWORK)
            .setLoadControl(DefaultLoadControl.Builder().setBufferDurationsMs(20_000, 45_000, 500, 1_800).setTargetBufferBytes(24 shl 20).build())
            .setSeekBackIncrementMs(10_000).setSeekForwardIncrementMs(10_000)
            .build()
        player.addListener(object : Player.Listener {
            override fun onIsPlayingChanged(isPlaying: Boolean) { Sound.playing = isPlaying }
            // Shorts play only while the app is seen, also when the notification or headphones ask for more.
            override fun onPlayWhenReadyChanged(playWhenReady: Boolean, reason: Int) { if (playWhenReady && !Play.inSight && player.currentMediaItem?.mediaMetadata?.extras?.getBoolean("short") == true) player.pause() }
            // Paused for longer than a live stream can be wound back: go on with what is on now.
            override fun onPlayerError(error: PlaybackException) { if (error.errorCode == PlaybackException.ERROR_CODE_BEHIND_LIVE_WINDOW) { player.seekToDefaultPosition(); player.prepare() } }
        })
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val rebuild = Rebuild(packageName).also { this.rebuild = it }
        session = MediaLibrarySession.Builder(this, player, rebuild).setSessionActivity(open).build()
    }

    override fun onGetSession(info: MediaSession.ControllerInfo): MediaLibrarySession? = session

    override fun onTaskRemoved(rootIntent: Intent?) {
        val p = session?.player
        if (p == null || !p.playWhenReady || p.mediaItemCount == 0) stopSelf()
    }

    override fun onDestroy() {
        rebuild?.stop()
        session?.run { player.release(); release() }
        session = null
        super.onDestroy()
    }

    /** Addresses do not travel between the app and the session, so they are made again from the id. For the car it also answers what is here: likes, history, downloads, subscriptions and search. */
    private class Rebuild(private val own: String) : MediaLibrarySession.Callback {
        /** What was shown already, by id, so asks that carry only an id get their words back. */
        private val seen = ConcurrentHashMap<String, MediaItem>()
        /** Search answers wait here until the car asks for them. */
        private val found = ConcurrentHashMap<String, List<MediaItem>>()
        private val net = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        private val shelves = listOf("liked" to "Liked", "history" to "History", "subscriptions" to "Subscriptions", "downloads" to "Downloads")

        /** Only this app and the car's hosts browse what is here; other controllers keep the keys they had, without the shelves. */
        override fun onConnectAsync(session: MediaSession, controller: MediaSession.ControllerInfo): ListenableFuture<MediaSession.ConnectionResult> {
            val whole = controller.packageName == own || session.isAutoCompanionController(controller) || session.isAutomotiveController(controller)
            val result = MediaSession.ConnectionResult.AcceptedResultBuilder(session, controller)
            if (!whole) result.setAvailableSessionCommands(
                if (controller.isTrusted) MediaSession.ConnectionResult.DEFAULT_SESSION_COMMANDS else MediaSession.ConnectionResult.DEFAULT_UNTRUSTED_SESSION_COMMANDS,
            )
            return Futures.immediateFuture(result.build())
        }

        /** Stops searches and radios still on their way when the service goes. */
        fun stop() { net.cancel() }

        override fun onGetLibraryRoot(
            session: MediaLibraryService.MediaLibrarySession, browser: MediaSession.ControllerInfo, params: MediaLibraryService.LibraryParams?,
        ): ListenableFuture<LibraryResult<MediaItem>> = Futures.immediateFuture(LibraryResult.ofItem(shelf("root", "BloodyTube"), params))

        override fun onGetItem(
            session: MediaLibraryService.MediaLibrarySession, browser: MediaSession.ControllerInfo, mediaId: String,
        ): ListenableFuture<LibraryResult<MediaItem>> =
            Futures.immediateFuture(known(mediaId)?.let { LibraryResult.ofItem(it, null) } ?: LibraryResult.ofError(SessionError.ERROR_BAD_VALUE))

        override fun onGetChildren(
            session: MediaLibraryService.MediaLibrarySession, browser: MediaSession.ControllerInfo, parentId: String, page: Int, pageSize: Int, params: MediaLibraryService.LibraryParams?,
        ): ListenableFuture<LibraryResult<ImmutableList<MediaItem>>> = when {
            parentId.startsWith("channel:") -> aside {
                fresh(parentId.substringAfter(':'))?.let { LibraryResult.ofItemList(paged(it, page, pageSize), params) }
                    ?: LibraryResult.ofError(SessionError.ERROR_IO)
            }
            else -> {
                val inside = held(parentId)
                Futures.immediateFuture(inside?.let { LibraryResult.ofItemList(paged(it, page, pageSize), params) } ?: LibraryResult.ofError(SessionError.ERROR_BAD_VALUE))
            }
        }

        override fun onSearch(
            session: MediaLibraryService.MediaLibrarySession, browser: MediaSession.ControllerInfo, query: String, params: MediaLibraryService.LibraryParams?,
        ): ListenableFuture<LibraryResult<Void>> = aside {
            val hits = answers(query) ?: return@aside LibraryResult.ofError(SessionError.ERROR_IO)
            if (found.size >= 64) found.clear()
            found[query] = hits
            session.notifySearchResultChanged(browser, query, hits.size, params)
            LibraryResult.ofVoid(params)
        }

        override fun onGetSearchResult(
            session: MediaLibraryService.MediaLibrarySession, browser: MediaSession.ControllerInfo, query: String, page: Int, pageSize: Int, params: MediaLibraryService.LibraryParams?,
        ): ListenableFuture<LibraryResult<ImmutableList<MediaItem>>> =
            Futures.immediateFuture(found[query]?.let { LibraryResult.ofItemList(paged(it, page, pageSize), params) } ?: LibraryResult.ofError(SessionError.ERROR_BAD_VALUE))

        override fun onAddMediaItems(
            session: MediaSession, controller: MediaSession.ControllerInfo, items: MutableList<MediaItem>,
        ): ListenableFuture<MutableList<MediaItem>> = aside {
            val words = items.firstNotNullOfOrNull { it.requestMetadata.searchQuery }?.takeIf { it.isNotBlank() }
            val whole = if (words != null) {
                // The car's voice asks in words: what fits best plays, then songs like it.
                val hit = answers(words)?.firstOrNull() ?: throw Trouble("Nothing found for \"$words\"")
                listOf(hit) + if (Settings.autoplay.value) like(hit, controller) else emptyList()
            } else {
                // Asks from outside carry only ids, so what was seen before stands in. The app's own items stay whole: they bring notes the screens read back.
                val held = if (controller.packageName == own) items else items.map { if (it.mediaId.startsWith("song:") || it.mediaId.startsWith("video:")) known(it.mediaId) ?: it else it }
                held + if (held.size == 1 && Settings.autoplay.value) like(held[0], controller) else emptyList()
            }
            whole.map {
                if (!it.mediaId.startsWith("song:") && !it.mediaId.startsWith("video:")) throw Trouble("Cannot play " + it.mediaId)
                it.buildUpon().setUri(Uri.parse("bt://" + it.mediaId.replace(':', '/'))).build()
            }.toMutableList()
        }

        /** Work that asks the network runs aside; the future says when it is done. */
        private fun <T> aside(work: suspend () -> T): ListenableFuture<T> {
            val waiting = SettableFuture.create<T>()
            net.launch { runCatching { waiting.set(work()) }.onFailure { waiting.setException(it) } }
            return waiting
        }

        /** An item by id, for subscriptions and for asks that name only an id. */
        private fun known(mediaId: String): MediaItem? = when {
            mediaId == "root" -> shelf(mediaId, "BloodyTube")
            shelves.any { it.first == mediaId } -> shelf(mediaId, shelves.first { it.first == mediaId }.second)
            mediaId.startsWith("channel:") -> Keep.follows.value.firstOrNull { "channel:" + it.id == mediaId }?.let { shelf(mediaId, it.title, it.face) }
            else -> seen[mediaId] ?: forId(mediaId)
        }

        /** What stays on this phone for the car: likes, history and downloads. */
        private fun held(parentId: String): List<MediaItem>? = when (parentId) {
            "liked" -> Keep.likedSongs.value.map { song(it) } + Keep.likedVideos.value.filter { it.kind == VideoKind.Video }.map { video(it) }
            "history" -> Keep.heard.value.map { song(it) } + Keep.watched.value.filter { it.kind == VideoKind.Video }.map { video(it) }
            "subscriptions" -> Keep.follows.value.map { shelf("channel:" + it.id, it.title, it.face) }
            "downloads" -> Saves.all.value.filter { it.step == Step.Done }.map { if (it.side == Side.Music) song(it.track) else video(it.video) }
            "root" -> shelves.map { shelf(it.first, it.second) }
            else -> null
        }

        /** The videos of a channel, fresh from YouTube; null when the network gives nothing. */
        private suspend fun fresh(channel: String): List<MediaItem>? =
            runCatching { YouTube.page(channel).second.items.filter { it.kind == VideoKind.Video }.map { video(it) } }.getOrNull()

        /** Songs of the words first, then videos; shorts never. Null when both asks fail. */
        private suspend fun answers(words: String): List<MediaItem>? {
            val tones = runCatching { YouTube.songs(words).map { song(it) } }
            val films = runCatching { YouTube.videos(words, YouTube.ONLY_VIDEOS).items.filter { it.kind == VideoKind.Video }.map { video(it) } }
            if (tones.isFailure && films.isFailure) return null
            return tones.getOrDefault(emptyList()) + films.getOrDefault(emptyList())
        }

        /** Songs like a song keep the queue going, as the screens do with autoplay. */
        private suspend fun like(item: MediaItem, controller: MediaSession.ControllerInfo): List<MediaItem> {
            if (!item.mediaId.startsWith("song:") || controller.packageName == own) return emptyList()
            return runCatching { YouTube.radio(item.mediaId.substringAfter(':')).map { song(it) } }.getOrDefault(emptyList())
        }

        /** One page of a list, as the ask numbered it. */
        private fun paged(all: List<MediaItem>, page: Int, pageSize: Int): List<MediaItem> =
            if (pageSize <= 0) all else all.drop(page.coerceAtLeast(0) * pageSize).take(pageSize)

        private fun shelf(id: String, title: String, face: String? = null): MediaItem {
            val words = MediaMetadata.Builder().setTitle(title).setMediaType(MediaMetadata.MEDIA_TYPE_FOLDER_MIXED).setIsBrowsable(true).setIsPlayable(false)
            if (!face.isNullOrEmpty()) words.setArtworkUri(Uri.parse(face))
            return MediaItem.Builder().setMediaId(id).setMediaMetadata(words.build()).build().also { remember(it) }
        }

        private fun song(t: Track): MediaItem {
            val words = MediaMetadata.Builder().setTitle(t.title).setArtist(t.artist).setAlbumTitle(t.album).setMediaType(MediaMetadata.MEDIA_TYPE_MUSIC).setIsBrowsable(false).setIsPlayable(true)
            t.coverAt(720).takeIf { it.isNotEmpty() }?.let { words.setArtworkUri(Uri.parse(it)) }
            return MediaItem.Builder().setMediaId("song:" + t.id).setMediaMetadata(words.build()).build().also { remember(it) }
        }

        private fun video(v: Video): MediaItem {
            val words = MediaMetadata.Builder().setTitle(v.title).setArtist(v.by).setMediaType(MediaMetadata.MEDIA_TYPE_VIDEO).setIsBrowsable(false).setIsPlayable(true)
            words.setArtworkUri(Uri.parse(v.still))
            return MediaItem.Builder().setMediaId("video:" + v.id).setMediaMetadata(words.build()).build().also { remember(it) }
        }

        /** Keeps what was shown for asks that carry only ids, and forgets it all once it grows long. */
        private fun remember(item: MediaItem) {
            if (seen.size >= 600) seen.clear()
            seen[item.mediaId] = item
        }

        /** An id from before this talk: what the phone kept says what it was. */
        private fun forId(mediaId: String): MediaItem? {
            val id = mediaId.substringAfter(':')
            if (mediaId.startsWith("song:")) return Saves.find(Side.Music, id)?.takeIf { it.step == Step.Done }?.track?.let { song(it) }
                ?: (Keep.likedSongs.value + Keep.heard.value).firstOrNull { it.id == id }?.let { song(it) }
            if (mediaId.startsWith("video:")) return Saves.find(Side.Tube, id)?.takeIf { it.step == Step.Done }?.video?.let { video(it) }
                ?: (Keep.likedVideos.value + Keep.watched.value).firstOrNull { it.id == id }?.let { video(it) }
            return null
        }
    }

    private class Sources : MediaSource.Factory {
        private val inner = ProgressiveMediaSource.Factory(Pipe.Factory())
        private val files = ProgressiveMediaSource.Factory(FileDataSource.Factory())
        override fun getSupportedTypes(): IntArray = inner.supportedTypes
        override fun setDrmSessionManagerProvider(provider: DrmSessionManagerProvider): MediaSource.Factory = this
        override fun setLoadErrorHandlingPolicy(policy: LoadErrorHandlingPolicy): MediaSource.Factory { inner.setLoadErrorHandlingPolicy(policy); return this }
        override fun createMediaSource(item: MediaItem): MediaSource {
            val id = item.mediaId.substringAfter(':')
            fun of(kind: String) = inner.createMediaSource(item.buildUpon().setUri(Uri.parse("bt://$kind/$id")).build())
            val side = if (item.mediaId.startsWith("video:")) Side.Tube else Side.Music
            // Downloads play from the phone, also without a connection.
            Saves.ready(side, id)?.let { s ->
                fun kept(part: String) = files.createMediaSource(item.buildUpon().setUri(Uri.fromFile(Saves.file(s, part))).build())
                return if (side == Side.Tube) MergingMediaSource(kept("picture"), kept("heard")) else kept("sound")
            }
            if (side == Side.Music) return of("sound")
            return EitherSource(item, id) { film ->
                if (film?.ended == true) HlsMediaSource.Factory(Pieces.Factory(id, film)).createMediaSource(item.buildUpon().setUri(Pieces.start(id)).setMimeType(MimeTypes.APPLICATION_M3U8).build())
                else if (film == null || film.live.isEmpty()) MergingMediaSource(of("picture"), of("heard"))
                else HlsMediaSource.Factory(DefaultHttpDataSource.Factory().setUserAgent(film.picture.userAgent)).createMediaSource(item.buildUpon().setUri(film.live).setMimeType(MimeTypes.APPLICATION_M3U8).build())
            }
        }
    }
}
