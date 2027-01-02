package app.bloodytube

import android.app.Application
import app.bloodytube.data.Account
import app.bloodytube.data.Dislikes
import app.bloodytube.data.Keep
import app.bloodytube.data.Settings

class App : Application() {
    override fun onCreate() {
        super.onCreate()
        Settings.open(this); Account.open(this)
        app.bloodytube.play.Reels.open(this); Keep.open(this); Dislikes.open(this)
        app.bloodytube.play.Saves.open(this)
        app.bloodytube.update.Updates.open(this)
    }
}
