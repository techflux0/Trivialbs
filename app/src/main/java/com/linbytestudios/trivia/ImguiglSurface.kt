package com.linbytestudios.trivia

import android.content.Context
import android.graphics.PixelFormat
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

/**
 * Transparent GLSurfaceView overlay that owns the OpenGL ES 3 context
 * ImGui needs.  Sits on top of GameSurfaceView in a FrameLayout.
 *
 * Rendering:  clears to alpha=0 each frame so the Canvas game view
 *             shows through; only ImGui-drawn pixels are opaque.
 *
 * Touch:      when the ImGui popup is visible this view consumes all
 *             touch events (returns true) and forwards them to the
 *             C++ ImGuiManager.  When no popup is open it returns
 *             false so the touch falls through to GameSurfaceView.
 *
 * PHASE 3+4 FIX: nativeRenderImGui now returns a String.
 *   The GL thread receives action tokens ("action:sign_in", "action:sign_out")
 *   and audio paths, then posts them to the main thread so MainActivity can
 *   call triggerGoogleSignIn() / triggerSignOut() / playSound() safely.
 */
class ImGuiGLSurfaceView(context: Context) : GLSurfaceView(context) {

    private var lastFrameMs = 0L

    // Set by MainActivity so the GL thread can post actions back to it.
    var onAction: ((String) -> Unit)? = null

    init {
        holder.setFormat(PixelFormat.TRANSLUCENT)
        setZOrderMediaOverlay(true)
        setEGLContextClientVersion(3)
        preserveEGLContextOnPause = true
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        setRenderer(ImGuiRenderer())
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    fun shutdown() {
        queueEvent { MainActivity.nativeImGuiShutdown() }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val overlayActive = MainActivity.nativeHasImGuiOverlay()

        if (overlayActive) {
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN ->
                    MainActivity.nativeOnTouchDown(event.x, event.y)
                MotionEvent.ACTION_MOVE ->
                    MainActivity.nativeOnTouchMoved(event.x, event.y)
                MotionEvent.ACTION_UP,
                MotionEvent.ACTION_CANCEL ->
                    MainActivity.nativeOnTouchUp(event.x, event.y)
            }
            return true
        }

        return false
    }

    private inner class ImGuiRenderer : GLSurfaceView.Renderer {

        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            MainActivity.nativeImGuiInit(width, height)
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            GLES30.glViewport(0, 0, width, height)
        }

        override fun onDrawFrame(gl: GL10?) {
            val now = System.currentTimeMillis()
            val dt  = if (lastFrameMs == 0L) 0.016f
            else ((now - lastFrameMs) / 1000f).coerceIn(0.001f, 0.1f)
            lastFrameMs = now

            GLES30.glEnable(GLES30.GL_BLEND)
            GLES30.glBlendFunc(GLES30.GL_SRC_ALPHA, GLES30.GL_ONE_MINUS_SRC_ALPHA)
            GLES30.glClearColor(0f, 0f, 0f, 0f)
            GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)

            // PHASE 3+4 FIX: capture the returned action/audio string.
            val result = MainActivity.nativeRenderImGui(dt)
            if (!result.isNullOrEmpty()) {
                // Must route back to the main thread; GL thread cannot call
                // startActivityForResult or play Android audio directly.
                post {
                    onAction?.invoke(result)
                }
            }
        }
    }
}
