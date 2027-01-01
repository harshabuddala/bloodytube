package app.bloodytube.play

import android.content.ComponentName
import android.content.Context
import android.os.Handler
import android.os.HandlerThread
import android.support.v4.media.MediaBrowserCompat
import androidx.media3.common.MediaItem
import androidx.media3.common.util.UnstableApi
import androidx.media3.session.LibraryResult
import androidx.media3.session.MediaBrowser
import androidx.media3.session.SessionToken
import androidx.test.core.app.ApplicationProvider
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import app.bloodytube.data.Keep
import com.google.common.util.concurrent.SettableFuture
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference

/** What the car sees of the service, tried against the real Android framework. */
@RunWith(AndroidJUnit4::class)
@OptIn(UnstableApi::class)
class PlayerServiceTest {
    private val context: Context = ApplicationProvider.getApplicationContext()
    private val shelves = listOf("liked", "history", "subscriptions", "downloads")
    private val titles = listOf("Liked", "History", "Subscriptions", "Downloads")

    @Before
    fun seed() {
        val keep = JSONObject()
            .put("heard", JSONArray().put(track("h1", "Heard Song")))
            .put("liked_songs", JSONArray().put(track("s1", "Liked Song")))
            .put("watched", JSONArray().put(video("w1", "Video", "Watched Video")).put(video("ws", "Short", "Watched Short")))
            .put("liked_videos", JSONArray().put(video("v1", "Video", "Liked Video")).put(video("vs", "Short", "Liked Short")))
            .put("follows", JSONArray().put(video("UC1", "Channel", "Channel One")))
        File(context.filesDir, "keep.json").writeText(keep.toString())
        val saved = JSONArray()
            .put(saved("Tube", "d2", "Done Video", "Done"))
            .put(saved("Music", "d1", "Done Song", "Done"))
            .put(saved("Music", "w9", "Waiting Song", "Waiting"))
        File(context.filesDir, "saved.json").writeText(saved.toString())
        Keep.open(context)
        Saves.open(context)
    }

    @Test
    fun legacyBrowserSeesTheShelves() {
        val up = CountDownLatch(1)
        lateinit var browser: MediaBrowserCompat
        onMain {
            browser = MediaBrowserCompat(context, ComponentName(context, PlayerService::class.java), object : MediaBrowserCompat.ConnectionCallback() {
                override fun onConnected() { up.countDown() }
                override fun onConnectionFailed() { up.countDown() }
            }, null)
            browser.connect()
        }
        try {
            assertTrue("The legacy media browser did not connect", up.await(20, TimeUnit.SECONDS))
            assertTrue(browser.isConnected)
            assertEquals("root", browser.root)
            val top = legacyChildren(browser, "root")
            assertEquals(shelves, top.map { it.mediaId })
            assertEquals(titles, top.map { it.description.title.toString() })
            assertEquals(listOf("song:s1", "video:v1"), legacyChildren(browser, "liked").map { it.mediaId })
            assertEquals(listOf("song:h1", "video:w1"), legacyChildren(browser, "history").map { it.mediaId })
            assertEquals(listOf("channel:UC1"), legacyChildren(browser, "subscriptions").map { it.mediaId })
            assertEquals(listOf("video:d2", "song:d1"), legacyChildren(browser, "downloads").map { it.mediaId })
        } finally {
            onMain { browser.disconnect() }
        }
    }

    @Test
    fun mediaBrowserSeesTheShelves() {
        val thread = HandlerThread("library").apply { start() }
        val handler = Handler(thread.looper)
        val token = SessionToken(context, ComponentName(context, PlayerService::class.java))
        val browser = MediaBrowser.Builder(context, token).setApplicationLooper(thread.looper).buildAsync().get(20, TimeUnit.SECONDS)
        try {
            val root = on(handler) { browser.getLibraryRoot(null) }.get(20, TimeUnit.SECONDS)
            assertEquals(LibraryResult.RESULT_SUCCESS, root.resultCode)
            assertEquals("root", root.value?.mediaId)
            val top = mediaChildren(browser, handler, "root")
            assertEquals(shelves, top.map { it.mediaId })
            assertEquals(titles, top.map { it.mediaMetadata.title.toString() })
            val liked = mediaChildren(browser, handler, "liked")
            assertEquals(listOf("song:s1", "video:v1"), liked.map { it.mediaId })
            assertEquals("Liked Song", liked[0].mediaMetadata.title.toString())
            assertEquals("Artist", liked[0].mediaMetadata.artist.toString())
            val heard = on(handler) { browser.getItem("song:h1") }.get(20, TimeUnit.SECONDS)
            assertEquals(LibraryResult.RESULT_SUCCESS, heard.resultCode)
            assertEquals("Heard Song", heard.value?.mediaMetadata?.title.toString())
            assertEquals(listOf("song:h1", "video:w1"), mediaChildren(browser, handler, "history").map { it.mediaId })
            assertEquals(listOf("video:d2", "song:d1"), mediaChildren(browser, handler, "downloads").map { it.mediaId })
            assertEquals(listOf("channel:UC1"), mediaChildren(browser, handler, "subscriptions").map { it.mediaId })
        } finally {
            on(handler) { browser.release() }
            thread.quitSafely()
        }
    }

    private fun legacyChildren(browser: MediaBrowserCompat, id: String): List<MediaBrowserCompat.MediaItem> {
        val done = CountDownLatch(1)
        val got = AtomicReference<List<MediaBrowserCompat.MediaItem>>()
        val back = object : MediaBrowserCompat.SubscriptionCallback() {
            override fun onChildrenLoaded(parentId: String, children: List<MediaBrowserCompat.MediaItem>) { got.set(children); done.countDown() }
            override fun onError(parentId: String) { done.countDown() }
        }
        onMain { browser.subscribe(id, back) }
        assertTrue("No children for $id", done.await(20, TimeUnit.SECONDS))
        return got.get() ?: throw AssertionError("No children for $id")
    }

    private fun mediaChildren(browser: MediaBrowser, handler: Handler, id: String): List<MediaItem> {
        val result = on(handler) { browser.getChildren(id, 0, 100, null) }.get(20, TimeUnit.SECONDS)
        assertEquals(LibraryResult.RESULT_SUCCESS, result.resultCode)
        return result.value ?: throw AssertionError("No children for $id")
    }

    private fun onMain(work: () -> Unit) = InstrumentationRegistry.getInstrumentation().runOnMainSync(work)

    private fun <T> on(handler: Handler, work: () -> T): T {
        val done = SettableFuture.create<T>()
        handler.post { runCatching(work).onSuccess { done.set(it) }.onFailure { done.setException(it) } }
        return done.get(20, TimeUnit.SECONDS)
    }

    private fun track(id: String, title: String) = JSONObject().put("id", id).put("title", title).put("artist", "Artist").put("album", "Album").put("duration_ms", 123000)

    private fun video(id: String, kind: String, title: String) =
        JSONObject().put("id", id).put("kind", kind).put("title", title).put("by", "Maker").put("art", "https://i.ytimg.com/vi/$id/hq720.jpg")

    private fun saved(side: String, id: String, title: String, step: String) =
        JSONObject().put("side", side).put("id", id).put("title", title).put("by", "Maker").put("step", step).put("ms", 61000)
}
