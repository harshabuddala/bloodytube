package app.bloodytube

import android.app.Application
import androidx.annotation.OptIn
import androidx.media3.cast.Cast
import androidx.media3.common.util.UnstableApi
import app.bloodytube.data.Account
import app.bloodytube.data.Keep
import app.bloodytube.data.Settings

class App : Application() {
    @OptIn(UnstableApi::class)
    override fun onCreate() {
        super.onCreate()
        Cast.getSingletonInstance(this).initialize()
        Settings.open(this); Account.open(this)
        app.bloodytube.play.Reels.open(this); Keep.open(this)
        app.bloodytube.play.Saves.open(this)
        app.bloodytube.update.Updates.open(this)
    }
}
