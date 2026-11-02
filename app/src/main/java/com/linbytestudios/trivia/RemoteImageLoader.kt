package com.linbytestudios.trivia

import android.util.Log
import java.net.HttpURLConnection
import java.net.URL

object RemoteImageLoader {
    private const val TAG = "RemoteImageLoader"

    @JvmStatic
    fun normalizeUrl(url: String): String {
        return url.trim()
            .replace("\\u003d", "=")
            .replace("u003d", "=")
            .replace("\\u0026", "&")
            .replace("u0026", "&")
    }

    @JvmStatic
    fun loadBytes(url: String): ByteArray? {
        val normalized = normalizeUrl(url)
        if (normalized.isBlank()) return null
        return try {
            val conn = (URL(normalized).openConnection() as HttpURLConnection).apply {
                connectTimeout = 12_000
                readTimeout = 12_000
                setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android 14) AppleWebKit/537.36")
                instanceFollowRedirects = true
            }
            conn.inputStream.use { it.readBytes() }
        } catch (e: Exception) {
            Log.w(TAG, "Remote image failed: $normalized (${e.message})")
            null
        }
    }
}
