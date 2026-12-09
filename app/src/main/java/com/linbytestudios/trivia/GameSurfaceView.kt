package com.linbytestudios.trivia

import android.content.Context
import android.content.res.AssetManager
import android.graphics.*
import android.os.Build
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.SurfaceView
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.util.Collections
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicInteger
import kotlin.math.abs

class GameSurfaceView(
    context: Context,
    private val assets: AssetManager,
    private val onPlayAudio: (String) -> Unit,
    private val onTouch: (Float, Float) -> String
) : SurfaceView(context), SurfaceHolder.Callback {

    private val bitmapCache = Collections.synchronizedMap(HashMap<String, Bitmap>())
    private val pendingUrlLoads = Collections.synchronizedSet(HashSet<String>())
    private val remoteRetryAt = Collections.synchronizedMap(HashMap<String, Long>())

    @Volatile private var running = false
    private var renderThread: Thread? = null
    private var lastTime = 0L

    private val imagePaint  = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val rectPaint   = Paint(Paint.ANTI_ALIAS_FLAG)
    private val textPaint   = Paint(Paint.ANTI_ALIAS_FLAG)
    private val shadowPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    // Rounded images are drawn through a BitmapShader: anti-aliased on both the
    // software and hardware canvas (clipPath edges are jagged on the hardware one).
    private val shaderPaint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val shaderCache = Collections.synchronizedMap(java.util.WeakHashMap<Bitmap, BitmapShader>())
    private val scratchRect = RectF()
    private val scratchMatrix = Matrix()

    // Bitmaps are decoded off the render thread; a decode used to stall a frame.
    private val decodeExecutor = Executors.newFixedThreadPool(2) { r ->
        Thread(r, "BitmapDecode").apply { isDaemon = true }
    }
    private val pendingLocalLoads = Collections.synchronizedSet(HashSet<String>())
    private val localRetryAt = Collections.synchronizedMap(HashMap<String, Long>())
    // Bumped whenever a bitmap becomes available so an otherwise-identical frame is redrawn.
    private val contentGeneration = AtomicInteger(0)

    // Frame skipping: when the command list is identical to the last drawn one
    // there is nothing new to show, so skip the draw (saves CPU/battery/heat).
    private var lastJson: String? = null
    private var lastGeneration = -1
    @Volatile private var forceRedraw = true
    private var useHardwareCanvas = Build.VERSION.SDK_INT >= Build.VERSION_CODES.O

    private var lastTouchY  = 0f
    private var lastTouchX  = 0f
    private var isScrolling = false
    private val scrollSlop  = 10f

    init {
        holder.addCallback(this)
        isFocusable = true
    }

    override fun surfaceCreated(h: SurfaceHolder) {
        forceRedraw = true
        running = true
        lastTime = System.currentTimeMillis()
        renderThread = Thread { renderLoop() }.apply { start() }
    }

    override fun surfaceChanged(h: SurfaceHolder, format: Int, w: Int, h2: Int) { forceRedraw = true }

    override fun surfaceDestroyed(h: SurfaceHolder) {
        running = false
        renderThread?.join(2000)
        renderThread = null
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {

            MotionEvent.ACTION_DOWN -> {
                lastTouchX  = event.x
                lastTouchY  = event.y
                isScrolling = false
                val result = MainActivity.nativeOnTouchDown(event.x, event.y)
                if (result.isNotEmpty()) onPlayAudio(result)
            }

            MotionEvent.ACTION_MOVE -> {
                val dy = lastTouchY - event.y
                val dx = event.x  - lastTouchX

                if (!isScrolling && abs(dy) > scrollSlop && abs(dy) > abs(dx))
                    isScrolling = true

                if (isScrolling && abs(dy) > 0f)
                    MainActivity.nativeOnScroll(dy)
                else
                    MainActivity.nativeOnTouchMoved(event.x, event.y)

                lastTouchY = event.y
                lastTouchX = event.x
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                if (!isScrolling) {
                    val result = MainActivity.nativeOnTouch(event.x, event.y)
                    if (result.isNotEmpty()) onPlayAudio(result)
                }
                val result = MainActivity.nativeOnTouchUp(event.x, event.y)
                if (result.isNotEmpty()) onPlayAudio(result)
                isScrolling = false
            }
        }
        return true
    }

    private fun renderLoop() {
        val frameNs = 16_666_667L
        while (running) {
            val start = System.nanoTime()

            // This call also advances the native game state, so it runs every
            // iteration even when the frame itself ends up being skipped.
            val json = try { MainActivity.nativeGetRenderCommands() } catch (e: Exception) { "[]" }
            val generation = contentGeneration.get()

            if (!forceRedraw && generation == lastGeneration && json == lastJson) {
                sleepNs(frameNs - (System.nanoTime() - start))
                continue
            }
            forceRedraw = false

            val canvas = lockCanvasSafely()
            if (canvas != null) {
                try {
                    drawFrame(canvas, json)
                    lastJson = json
                    lastGeneration = generation
                } catch (e: Exception) {
                    canvas.drawColor(Color.BLACK)
                    lastJson = null
                    android.util.Log.e("GameSurfaceView", "Render error: ${e.message}", e)
                } finally {
                    try { holder.unlockCanvasAndPost(canvas) } catch (_: IllegalStateException) {}
                }
            }

            // unlockCanvasAndPost on a hardware canvas blocks on the display, which
            // paces us to vsync. Only sleep when it returned early (software path).
            val elapsed = System.nanoTime() - start
            if (elapsed < frameNs - 2_000_000L) sleepNs(frameNs - elapsed)
        }
    }

    private fun lockCanvasSafely(): Canvas? {
        if (useHardwareCanvas && Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            try {
                return holder.lockHardwareCanvas()
            } catch (e: Exception) {
                android.util.Log.w("GameSurfaceView", "Hardware canvas unavailable, using software", e)
                useHardwareCanvas = false
            }
        }
        return holder.lockCanvas()
    }

    private fun sleepNs(ns: Long) {
        if (ns <= 0L) return
        try { Thread.sleep(ns / 1_000_000L, (ns % 1_000_000L).toInt()) } catch (_: InterruptedException) {}
    }

    private fun drawFrame(canvas: Canvas, json: String) {
        canvas.drawColor(Color.BLACK)
        val arr: JSONArray = try { JSONArray(json) } catch (e: Exception) { return }
        for (i in 0 until arr.length()) {
            val cmd = arr.getJSONObject(i)
            when (cmd.getString("t")) {
                "img" -> drawImage(canvas, cmd)
                "rct" -> drawRect(canvas, cmd)
                "txt" -> drawText(canvas, cmd)
            }
        }
    }

    private fun drawImage(canvas: Canvas, cmd: JSONObject) {
        val name = cmd.getString("n")
        val x    = cmd.getDouble("x").toFloat()
        val y    = cmd.getDouble("y").toFloat()
        val w    = cmd.getDouble("w").toFloat()
        val h    = cmd.getDouble("h").toFloat()
        val path = cmd.optString("p", "")
        val radius = cmd.optInt("r", 0).toFloat()
        val bmp  = loadBitmap(name, path)
        val rect = scratchRect.apply { set(x, y, x + w, y + h) }
        if (bmp != null) {
            if (radius > 0f && bmp.width > 0 && bmp.height > 0) {
                val shader = shaderCache.getOrPut(bmp) { BitmapShader(bmp, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP) }
                scratchMatrix.setScale(w / bmp.width, h / bmp.height)
                scratchMatrix.postTranslate(x, y)
                shader.setLocalMatrix(scratchMatrix)
                shaderPaint.shader = shader
                canvas.drawRoundRect(rect, radius, radius, shaderPaint)
                shaderPaint.shader = null
            } else {
                canvas.drawBitmap(bmp, null, rect, imagePaint)
            }
        } else {
            rectPaint.color = Color.argb(120, 30, 30, 50)
            if (radius > 0f) canvas.drawRoundRect(rect, radius, radius, rectPaint)
            else canvas.drawRect(rect, rectPaint)
        }
    }

    private fun drawRect(canvas: Canvas, cmd: JSONObject) {
        val x         = cmd.getDouble("x").toFloat()
        val y         = cmd.getDouble("y").toFloat()
        val w         = cmd.getDouble("w").toFloat()
        val h         = cmd.getDouble("h").toFloat()
        val color     = parseColor(cmd.getString("c"))
        val radius    = cmd.optInt("r", 0).toFloat()
        val hasShadow = cmd.optInt("sh", 0) == 1

        if (hasShadow) {
            val sdx = cmd.optDouble("sdx", 0.0).toFloat()
            val sdy = cmd.optDouble("sdy", 6.0).toFloat()
            val sbl = cmd.optDouble("sbl", 18.0).toFloat()
            val sc  = parseColor(cmd.optString("sc", "#66000000"))
            for (i in 3 downTo 1) {
                val frac   = i.toFloat() / 3f
                val spread = sbl * frac * 0.5f
                val alpha  = (Color.alpha(sc) * (1f - frac * 0.5f)).toInt()
                shadowPaint.color = Color.argb(alpha, Color.red(sc), Color.green(sc), Color.blue(sc))
                val sr = RectF(x - spread + sdx * frac, y - spread + sdy * frac,
                    x + w + spread + sdx * frac, y + h + spread + sdy * frac)
                if (radius > 0f) canvas.drawRoundRect(sr, radius + spread, radius + spread, shadowPaint)
                else canvas.drawRect(sr, shadowPaint)
            }
        }

        rectPaint.color = color
        val rf = RectF(x, y, x + w, y + h)
        if (radius > 0f) canvas.drawRoundRect(rf, radius, radius, rectPaint)
        else canvas.drawRect(rf, rectPaint)
    }

    private fun drawText(canvas: Canvas, cmd: JSONObject) {
        val text  = cmd.getString("s")
        val x     = cmd.getDouble("x").toFloat()
        val y     = cmd.getDouble("y").toFloat()
        val w     = cmd.getDouble("w").toFloat()
        val h     = cmd.getDouble("h").toFloat()
        val size  = cmd.optInt("sz", 16)
        val color = parseColor(cmd.getString("c"))
        val bold  = cmd.optInt("b", 0) == 1
        val align = cmd.optString("a", "L")

        textPaint.color     = color
        textPaint.textSize  = size.toFloat()
        textPaint.typeface  = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        textPaint.textAlign = when (align) {
            "C"  -> Paint.Align.CENTER
            "R"  -> Paint.Align.RIGHT
            else -> Paint.Align.LEFT
        }
        val fm       = textPaint.fontMetrics
        val baseline = y + h / 2f - fm.ascent - (fm.descent - fm.ascent) / 2f
        val drawX    = when (align) { "C" -> x + w / 2f; "R" -> x + w; else -> x }
        canvas.drawText(text, drawX, baseline, textPaint)
    }

    private fun loadBitmap(assetName: String, filePath: String): Bitmap? {
        val normalizedPath = filePath.trim().replace('\\', '/').removePrefix("assets/")
        val normalizedName = assetName.trim().replace('\\', '/').removePrefix("assets/")
        fun isImageUri(value: String) = value.startsWith("http://", true) ||
                value.startsWith("https://", true) || value.startsWith("content://", true) ||
                value.startsWith("data:image/", true)
        val remoteUrl = when {
            isImageUri(normalizedPath) ->
                RemoteImageLoader.normalizeUrl(normalizedPath)
            isImageUri(normalizedName) ->
                RemoteImageLoader.normalizeUrl(normalizedName)
            else -> ""
        }
        val cacheKey = when {
            remoteUrl.isNotEmpty() -> remoteUrl
            normalizedPath.isNotEmpty() -> normalizedPath
            else -> normalizedName
        }
        bitmapCache[cacheKey]?.let { return it }

        if (remoteUrl.isNotEmpty()) {
            loadRemoteBitmapAsync(remoteUrl)
            return null
        }

        if (normalizedPath.startsWith("/") || LOCAL_WINDOWS_PATH.matches(normalizedPath)) {
            loadLocalBitmapAsync(cacheKey, normalizedPath)
        }

        return null
    }

    private fun loadLocalBitmapAsync(cacheKey: String, path: String) {
        if ((localRetryAt[cacheKey] ?: 0L) > System.currentTimeMillis() ||
            !pendingLocalLoads.add(cacheKey)) return
        decodeExecutor.execute {
            try {
                val bmp = decodeBitmap(path)
                if (bmp != null) {
                    bitmapCache[cacheKey] = bmp
                    localRetryAt.remove(cacheKey)
                    contentGeneration.incrementAndGet()
                } else {
                    // File may not be extracted yet; retry shortly instead of every frame.
                    localRetryAt[cacheKey] = System.currentTimeMillis() + 300L
                }
            } finally {
                pendingLocalLoads.remove(cacheKey)
            }
        }
    }

    private fun decodeBitmap(path: String): Bitmap? {
        if (path.isEmpty()) return null
        if (path.startsWith("/") || path.matches(LOCAL_WINDOWS_PATH)) {
            return try {
                val file = File(path)
                if (!file.exists()) null else BitmapFactory.decodeFile(path)
            } catch (e: Exception) {
                android.util.Log.w("GameSurface", "File image failed: $path ${e.message}")
                null
            }
        }
        return null
    }

    private fun loadRemoteBitmapAsync(url: String) {
        val normalized = RemoteImageLoader.normalizeUrl(url)
        if (bitmapCache.containsKey(normalized) ||
            (remoteRetryAt[normalized] ?: 0L) > System.currentTimeMillis() ||
            !pendingUrlLoads.add(normalized)) return
        Thread({
            try {
                val bytes = RemoteImageLoader.loadBytes(normalized)
                if (bytes != null) {
                    val bmp = android.graphics.BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
                    if (bmp != null) {
                        bitmapCache[normalized] = bmp
                        remoteRetryAt.remove(normalized)
                        contentGeneration.incrementAndGet()
                    } else {
                        remoteRetryAt[normalized] = System.currentTimeMillis() + 30_000L
                    }
                } else {
                    remoteRetryAt[normalized] = System.currentTimeMillis() + 30_000L
                }
            } catch (e: Exception) {
                val label = if (normalized.startsWith("data:image/", true)) "inline avatar image" else normalized
                android.util.Log.w("GameSurface", "Remote image failed: $label ${e.message}")
                remoteRetryAt[normalized] = System.currentTimeMillis() + 30_000L
            } finally {
                pendingUrlLoads.remove(normalized)
            }
        }, "RemoteImageLoader").start()
    }

    private fun parseColor(hex: String): Int =
        try { Color.parseColor(hex) } catch (e: Exception) { Color.WHITE }

    fun release() {
        decodeExecutor.shutdownNow()
        shaderCache.clear()
        bitmapCache.values.toSet().forEach { it.recycle() }
        bitmapCache.clear()
    }

    private companion object {
        // Compiled once; this used to be rebuilt on every image lookup.
        val LOCAL_WINDOWS_PATH = Regex("^[A-Za-z]:/.*")
    }
}
