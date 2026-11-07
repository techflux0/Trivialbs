package com.linbytestudios.trivia

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.drawable.Drawable
import android.net.Uri
import android.util.Log
import com.google.android.gms.common.images.ImageManager
import java.io.ByteArrayOutputStream
import android.os.Handler
import android.os.Looper
import android.util.Base64
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

object RemoteImageLoader {
    private const val TAG = "RemoteImageLoader"
    @Volatile private var appContext: Context? = null

    private fun logSource(source: String): String = when {
        source.startsWith("data:image/", true) -> "inline avatar image"
        source.startsWith("content://", true) -> "Play Games content URI"
        else -> source.substringBefore('?')
    }

    @JvmStatic
    fun initialize(context: Context) {
        appContext = context.applicationContext
    }

    @JvmStatic
    fun normalizeUrl(url: String): String {
        return url.trim()
            .replace("\\u003d", "=")
            .replace("u003d", "=")
            .replace("\\u0026", "&")
            .replace("u0026", "&")
    }

    /** Load the PGS avatar and package a small copy for other lobby clients. */
    @JvmStatic
    fun loadShareableAvatar(uri: String, onLoaded: (String?) -> Unit) {
        Thread({
            val dataUri = try {
                val bytes = loadBytes(uri)
                val bitmap = bytes?.let { BitmapFactory.decodeByteArray(it, 0, it.size) }
                if (bitmap == null) null else {
                    val scaled = Bitmap.createScaledBitmap(bitmap, 96, 96, true)
                    if (scaled !== bitmap) bitmap.recycle()
                    ByteArrayOutputStream().use { output ->
                        scaled.compress(Bitmap.CompressFormat.JPEG, 68, output)
                        scaled.recycle()
                        "data:image/jpeg;base64," + Base64.encodeToString(output.toByteArray(), Base64.NO_WRAP)
                    }
                }
            } catch (error: Exception) {
                Log.w(TAG, "Could not prepare the Play Games avatar for lobby sharing", error)
                null
            }
            Handler(Looper.getMainLooper()).post { onLoaded(dataUri) }
        }, "PlayGamesAvatar").start()
    }

    @JvmStatic
    fun loadBytes(url: String): ByteArray? {
        val normalized = normalizeUrl(url)
        if (normalized.isBlank()) return null
        return try {
            if (normalized.startsWith("data:image/", ignoreCase = true)) {
                val comma = normalized.indexOf(',')
                if (comma < 0) return null
                val payload = normalized.substring(comma + 1)
                val raw = if (normalized.substring(0, comma).contains(";base64", true)) {
                    Base64.decode(payload, Base64.DEFAULT)
                } else payload.toByteArray(Charsets.UTF_8)
                return normalizeForNative(raw)
            }
            val bitmap = if (normalized.startsWith("content://", ignoreCase = true)) {
                val context = appContext
                if (context == null) {
                    Log.w(TAG, "Cannot read Play Games image before loader initialization")
                    return null
                }
                loadPlayGamesImage(context, Uri.parse(normalized)) ?: return null
            } else {
                val conn = (URL(normalized).openConnection() as HttpURLConnection).apply {
                    connectTimeout = 12_000
                    readTimeout = 12_000
                    setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android 14) AppleWebKit/537.36")
                    setRequestProperty("Accept", "image/*")
                    instanceFollowRedirects = true
                }
                val downloaded = try {
                    if (conn.responseCode !in 200..299) {
                        Log.w(TAG, "Remote image returned HTTP ${conn.responseCode}: $normalized")
                        return null
                    }
                    conn.inputStream.use { it.readBytes() }
                } finally {
                    conn.disconnect()
                }
                BitmapFactory.decodeByteArray(downloaded, 0, downloaded.size)
                    ?: run {
                        Log.w(TAG, "Android could not decode the profile image bytes (${downloaded.size} bytes)")
                        return downloaded
                    }
            }

            // Play Games profile images may be served as WebP. The native
            // renderer decodes PNG/JPEG, so normalize to PNG.
            val png = encodePng(bitmap)
            if (normalized.startsWith("content://", ignoreCase = true)) {
                Log.d(TAG, "Loaded Play Games avatar through Google Play services ImageManager")
            }
            png
        } catch (e: Exception) {
            Log.w(TAG, "Image load failed for ${logSource(normalized)} (${e.message})")
            null
        }
    }

    private fun normalizeForNative(bytes: ByteArray): ByteArray? {
        val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size) ?: return null
        return encodePng(bitmap)
    }

    private fun encodePng(bitmap: Bitmap): ByteArray = ByteArrayOutputStream().use { output ->
        bitmap.compress(Bitmap.CompressFormat.PNG, 100, output)
        bitmap.recycle()
        output.toByteArray()
    }

    private fun loadPlayGamesImage(context: Context, uri: Uri): Bitmap? {
        val latch = CountDownLatch(1)
        var loaded: Bitmap? = null
        Handler(Looper.getMainLooper()).post {
            try {
                ImageManager.create(context).loadImage(
                    object : ImageManager.OnImageLoadedListener {
                        override fun onImageLoaded(uri: Uri, drawable: Drawable?, isRequestedDrawable: Boolean) {
                            if (isRequestedDrawable && drawable != null) {
                                val width = drawable.intrinsicWidth.coerceAtLeast(1)
                                val height = drawable.intrinsicHeight.coerceAtLeast(1)
                                loaded = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888).also { bitmap ->
                                    val canvas = Canvas(bitmap)
                                    drawable.setBounds(0, 0, canvas.width, canvas.height)
                                    drawable.draw(canvas)
                                }
                            }
                            latch.countDown()
                        }
                    },
                    uri
                )
            } catch (error: Exception) {
                Log.w(TAG, "Google Play services could not load the profile image", error)
                latch.countDown()
            }
        }
        if (!latch.await(15, TimeUnit.SECONDS)) {
            Log.w(TAG, "Timed out loading Play Games profile image")
            return null
        }
        return loaded
    }
}
