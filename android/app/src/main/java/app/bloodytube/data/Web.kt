package app.bloodytube.data

import app.bloodytube.BuildConfig
import java.net.HttpURLConnection
import java.net.URL

internal class Answer(val code: Int, val text: String)

/** Requests to the two open projects behind [Segments] and [Dislikes]. They carry no account and block, so call them from a worker. */
internal object Web {
    fun get(url: String): Answer = ask(url, "GET", null)
    fun post(url: String, json: String = ""): Answer = ask(url, "POST", json)

    private fun ask(url: String, how: String, json: String?): Answer {
        val line = URL(url).openConnection() as HttpURLConnection
        line.connectTimeout = 5000; line.readTimeout = 8000
        line.requestMethod = how
        line.setRequestProperty("User-Agent", "BloodyTube/${BuildConfig.VERSION_NAME}")
        line.setRequestProperty("Accept", "application/json")
        try {
            if (json != null) {
                line.doOutput = true
                line.setRequestProperty("Content-Type", "application/json")
                line.outputStream.use { it.write(json.toByteArray()) }
            }
            val code = line.responseCode
            return Answer(code, if (code in 200..299) line.inputStream.use { String(it.readBytes()) } else "")
        } finally { line.disconnect() }
    }
}
