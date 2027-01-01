package app.bloodytube.play

import android.content.Context
import android.net.ConnectivityManager
import android.net.Uri
import android.os.Handler
import android.os.Looper
import android.widget.Toast
import androidx.annotation.OptIn
import androidx.media3.cast.Cast
import androidx.media3.cast.CastPlayer
import androidx.media3.cast.DefaultMediaItemConverter
import androidx.media3.cast.MediaItemConverter
import androidx.media3.cast.RemoteCastPlayer
import androidx.media3.common.MediaItem
import androidx.media3.common.MimeTypes
import androidx.media3.common.Player
import androidx.media3.common.util.UnstableApi
import androidx.media3.datasource.DataSourceInputStream
import androidx.media3.datasource.DataSpec
import com.google.android.gms.cast.MediaError
import com.google.android.gms.cast.MediaQueueItem
import com.google.android.gms.cast.framework.media.RemoteMediaClient
import java.io.ByteArrayInputStream
import java.net.Inet4Address

/** Keep the local bt:// items in Media3. Resolve the queue lazily, only as the receiver asks for it. */
@OptIn(UnstableApi::class)
internal class Casting(private val context: Context) : MediaItemConverter {
    private val cast = Cast.getSingletonInstance(context)
    private val converter = DefaultMediaItemConverter()
    private var relay: CastRelay? = null
    private var client: RemoteMediaClient? = null
    private var ending = false
    private val errors = object : RemoteMediaClient.Callback() {
        override fun onMediaError(error: MediaError) = end("This item could not play on the Cast device")
    }

    // Media3 needs to finish the player transfer before the session is ended.
    private fun end(message: String) {
        if (ending) return
        ending = true
        val session = cast.currentCastSession
        Handler(Looper.getMainLooper()).post {
            if (ending && session != null && session === cast.currentCastSession) {
                Toast.makeText(context, message, Toast.LENGTH_LONG).show()
                cast.endCurrentSession(true)
            }
        }
    }

    fun player(local: Player): Player {
        val remote = RemoteCastPlayer.Builder(context).setMediaItemConverter(this).build()
        return CastPlayer.Builder(context).setLocalPlayer(local).setRemotePlayer(remote)
            .setTransferCallback { from, to ->
                if (to === local) close()
                CastPlayer.TransferCallback.DEFAULT.transferState(from, to)
            }.build()
    }

    fun close() {
        ending = false
        client?.unregisterCallback(errors)
        client = null
        relay?.close()
        relay = null
    }

    private fun start(): CastRelay {
        val receiver = requireNotNull(cast.currentCastSession?.castDevice?.inetAddress as? Inet4Address)
        val networks = context.getSystemService(ConnectivityManager::class.java)
        val links = requireNotNull(networks.getLinkProperties(networks.activeNetwork))
        val subnet = links.routes.first { !it.isDefaultRoute && it.destination.contains(receiver) }.destination
        val local = links.linkAddresses.first { subnet.contains(it.address) }.address
        val server = CastRelay(local, receiver)
        relay = server
        client = cast.currentCastSession?.remoteMediaClient
        client?.registerCallback(errors)
        return server
    }

    override fun toMediaQueueItem(mediaItem: MediaItem): MediaQueueItem {
        val video = mediaItem.mediaId.startsWith("video:")
        val id = mediaItem.mediaId.substringAfter(':')
        val type = MimeTypes.APPLICATION_MPD
        val url = if (ending) "about:blank" else try {
            val server = relay ?: start()
            val tracks = mutableMapOf<String, () -> CastPart>()
            tracks["play.mpd"] = {
                val bytes = (if (video) dash(Reels.film(id)) else dash(Reels.sound(id))).toByteArray()
                CastPart(type, bytes.size.toLong()) { at, length -> ByteArrayInputStream(bytes, at.toInt(), length.toInt()) }
            }
            val kinds = if (video) listOf("picture", "heard") else listOf("sound")
            for (kind in kinds) tracks[kind] = { track(kind, id) }
            server.publish("play.mpd", tracks)
        } catch (_: Exception) {
            end("Connect both devices to the same Wi-Fi to cast")
            "about:blank"
        }
        return converter.toMediaQueueItem(mediaItem.buildUpon().setUri(url).setMimeType(type).build())
    }

    override fun toMediaItem(mediaQueueItem: MediaQueueItem): MediaItem = converter.toMediaItem(mediaQueueItem)

    private fun track(kind: String, id: String): CastPart {
        val stream = when (kind) {
            "picture" -> Reels.film(id).picture
            "heard" -> Reels.film(id).sound
            else -> Reels.sound(id)
        }
        val size = requireNotNull(Uri.parse(stream.url).getQueryParameter("clen")?.toLongOrNull())
        val type = stream.mime.substringBefore(';')
        require(size > 0 && type in listOf("video/mp4", "audio/mp4", "video/webm", "audio/webm"))
        return CastPart(type, size) { at, length ->
            val spec = DataSpec.Builder().setUri("bt://$kind/$id").setPosition(at).setLength(length).build()
            DataSourceInputStream(Pipe.Factory().createDataSource(), spec)
        }
    }
}
