package com.linbytestudios.trivia

import android.app.AlertDialog
import android.content.Intent
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.media.AudioAttributes
import android.media.MediaPlayer
import android.media.SoundPool
import android.os.Bundle
import android.text.InputFilter
import android.text.InputType
import android.view.Gravity
import android.view.ViewGroup
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.linbytestudios.trivia.firebase.AuthJNI
import com.linbytestudios.trivia.firebase.FirebaseAuthManager
import java.io.File

class MainActivity : AppCompatActivity() {

    private lateinit var soundPool: SoundPool
    private val soundIds  = HashMap<String, Int>()
    private val soundReady = HashMap<Int, Boolean>()
    private val mediaPlayers = HashMap<String, MediaPlayer>()

    private lateinit var gameSurface: GameSurfaceView
    private lateinit var imguiView:   ImGuiGLSurfaceView

    private var currentDialog: AlertDialog? = null

    private lateinit var authManager: FirebaseAuthManager
    private lateinit var authJNI: AuthJNI

    companion object {
        private const val RC_SIGN_IN = 9001

        init { System.loadLibrary("LinByte") }

        @JvmStatic external fun nativeInit(
            assetManager: android.content.res.AssetManager,
            screenW: Int, screenH: Int)

        @JvmStatic external fun nativeImGuiInit(screenW: Int, screenH: Int)
        @JvmStatic external fun nativeImGuiShutdown()
        @JvmStatic external fun nativeHasImGuiOverlay(): Boolean

        @JvmStatic external fun nativeOnTouchDown(x: Float, y: Float): String
        @JvmStatic external fun nativeOnTouchUp  (x: Float, y: Float): String
        @JvmStatic external fun nativeOnTouch    (x: Float, y: Float): String
        @JvmStatic external fun nativeOnTouchMoved(x: Float, y: Float)
        @JvmStatic external fun nativeOnScroll(dy: Float)

        @JvmStatic external fun nativeGetRenderCommands(): String
        @JvmStatic external fun nativeRenderImGui(dt: Float)

        @JvmStatic external fun nativeSetCurrency(slot: Int, amount: Int)
        @JvmStatic external fun nativeOnRoomCode(code: String)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        try {
            applicationContext.cacheDir.deleteRecursively()
            applicationContext.cacheDir.mkdirs()
        } catch (e: Exception) {
            android.util.Log.e("MainActivity", "Cache clear: ${e.message}")
        }

        supportActionBar?.hide()
        hideSystemUI()
        setupSoundPool()
        setupAuth()

        gameSurface = GameSurfaceView(
            context      = this,
            assets       = assets,
            onPlayAudio  = { path -> handleAudioAction(path) },
            onTouch      = { x, y -> nativeOnTouch(x, y) }
        )

        imguiView = ImGuiGLSurfaceView(this)

        val root = FrameLayout(this).apply {
            layoutParams = ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT)
        }
        root.addView(gameSurface, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
        root.addView(imguiView,   ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)

        setContentView(root)

        gameSurface.post {
            nativeInit(assets, gameSurface.width, gameSurface.height)
            restoreSignedInUser()
        }
    }

    override fun onResume() {
        super.onResume()
        imguiView.onResume()
    }

    override fun onPause() {
        super.onPause()
        imguiView.onPause()
    }

    override fun onDestroy() {
        super.onDestroy()
        imguiView.shutdown()
        currentDialog?.dismiss()
        gameSurface.release()
        soundPool.release()
        mediaPlayers.values.forEach { it.release() }
        mediaPlayers.clear()
    }

    private fun setupAuth() {
        authJNI    = AuthJNI(this)
        authManager = FirebaseAuthManager(this)
        authManager.setCallback(object : FirebaseAuthManager.AuthCallback {
            override fun onSuccess(userJson: String) {
                android.util.Log.d("MainActivity", "Auth success")
                authJNI.notifyAuthSuccess(userJson)
            }
            override fun onFailure(errorMessage: String) {
                android.util.Log.e("MainActivity", "Auth failure: $errorMessage")
                authJNI.notifyAuthFailure(errorMessage)
            }
        })
    }

    private fun restoreSignedInUser() {
        val currentUser = authManager.getCurrentUser()
        if (currentUser != null) {
            android.util.Log.d("MainActivity", "Restoring signed-in user")
            authJNI.notifyAuthSuccess(currentUser)
        }
    }

    fun triggerGoogleSignIn() {
        runOnUiThread {
            val intent = authManager.getSignInIntent()
            startActivityForResult(intent, RC_SIGN_IN)
        }
    }

    fun triggerSignOut() {
        authManager.signOut()
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == RC_SIGN_IN) authManager.handleGoogleSignInResult(data)
    }

    private fun handleAudioAction(result: String) {
        when {
            result == "action:show_join_dialog" -> showJoinRoomDialog()
            result == "action:sign_in"          -> triggerGoogleSignIn()
            result == "action:sign_out"         -> triggerSignOut()
            result.isNotEmpty()                 -> playSound(result)
        }
    }

    private fun showJoinRoomDialog() {
        runOnUiThread {
            currentDialog?.dismiss()

            val container = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                setPadding(40, 32, 40, 32)
                background = GradientDrawable().apply {
                    setColor(Color.parseColor("#1A1A2E"))
                    cornerRadius = 20f
                }
                layoutParams = ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT)
            }

            val title = TextView(this).apply {
                text = "JOIN ROOM"
                textSize = 18f
                setTextColor(Color.parseColor("#FFD700"))
                gravity = Gravity.CENTER
                setTypeface(typeface, android.graphics.Typeface.BOLD)
                setPadding(0, 0, 0, 20)
            }
            container.addView(title)

            val input = EditText(this).apply {
                hint = "CODE"
                setHintTextColor(Color.parseColor("#666666"))
                inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS
                filters = arrayOf(InputFilter.LengthFilter(6))
                textSize = 10f
                gravity = Gravity.CENTER
                setTextColor(Color.WHITE)
                background = GradientDrawable().apply {
                    setColor(Color.parseColor("#2A2A4A"))
                    cornerRadius = 12f
                }
                setPadding(20, 16, 20, 16)
                layoutParams = LinearLayout.LayoutParams(200, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                    gravity = Gravity.CENTER_HORIZONTAL
                    bottomMargin = 24
                }
            }
            container.addView(input)

            val buttonRow = LinearLayout(this).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER
            }

            val joinBtn = TextView(this).apply {
                text = "JOIN"
                textSize = 10f
                setTextColor(Color.WHITE)
                gravity = Gravity.CENTER
                setTypeface(typeface, android.graphics.Typeface.BOLD)
                background = GradientDrawable().apply {
                    setColor(Color.parseColor("#27AE60"))
                    cornerRadius = 20f
                }
                layoutParams = LinearLayout.LayoutParams(150, 100).apply { setMargins(0, 0, 12, 0) }
                setOnClickListener {
                    val code = input.text.toString().trim().uppercase()
                    if (code.length == 6) {
                        nativeOnRoomCode(code)
                        currentDialog?.dismiss()
                        currentDialog = null
                    } else {
                        android.widget.Toast.makeText(
                            this@MainActivity, "Need 6 chars", android.widget.Toast.LENGTH_SHORT).show()
                    }
                }
            }
            buttonRow.addView(joinBtn)

            val cancelBtn = TextView(this).apply {
                text = "CANCEL"
                textSize = 10f
                setTextColor(Color.WHITE)
                gravity = Gravity.CENTER
                setTypeface(typeface, android.graphics.Typeface.BOLD)
                background = GradientDrawable().apply {
                    setColor(Color.parseColor("#E74C3C"))
                    cornerRadius = 20f
                }
                layoutParams = LinearLayout.LayoutParams(150, 100)
                setOnClickListener { currentDialog?.dismiss(); currentDialog = null }
            }
            buttonRow.addView(cancelBtn)
            container.addView(buttonRow)

            val dialog = AlertDialog.Builder(this)
                .setView(container)
                .setCancelable(true)
                .create()
            dialog.window?.setBackgroundDrawableResource(android.R.color.transparent)
            dialog.show()
            val dialogWidth = (290 * resources.displayMetrics.density).toInt()
            dialog.window?.setLayout(dialogWidth, ViewGroup.LayoutParams.WRAP_CONTENT)
            dialog.setOnCancelListener { currentDialog = null }
            currentDialog = dialog
        }
    }

    private fun setupSoundPool() {
        val attrs = AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
            .build()
        soundPool = SoundPool.Builder().setMaxStreams(6).setAudioAttributes(attrs).build()
        soundPool.setOnLoadCompleteListener { _, sampleId, status ->
            if (status == 0) soundReady[sampleId] = true
        }
        try {
            assets.list("audios")?.forEach { fileName -> loadSound("audios/$fileName") }
        } catch (e: Exception) { }
    }

    private fun loadSound(assetPath: String) {
        if (soundIds.containsKey(assetPath)) return
        try {
            val afd = assets.openFd(assetPath)
            val id  = soundPool.load(afd, 1)
            soundIds[assetPath] = id
            soundReady[id] = false
        } catch (e: Exception) { }
    }

    private fun playSound(audioPath: String) {
        if (audioPath.isEmpty()) return
        if (audioPath.startsWith("/data/data/")) { playFromCacheFile(audioPath); return }
        if (!soundIds.containsKey(audioPath)) loadSound(audioPath)
        val id = soundIds[audioPath]
        if (id != null && soundReady[id] == true) soundPool.play(id, 1f, 1f, 1, 0, 1f)
    }

    private fun playFromCacheFile(filePath: String) {
        try {
            val file = File(filePath)
            if (!file.exists()) return
            mediaPlayers[filePath]?.let { it.stop(); it.release() }
            val mp = MediaPlayer().apply {
                setDataSource(filePath)
                prepare(); start()
                setOnCompletionListener { it.release(); mediaPlayers.remove(filePath) }
            }
            mediaPlayers[filePath] = mp
        } catch (e: Exception) {
            android.util.Log.e("MainActivity", "playFromCacheFile: ${e.message}")
        }
    }

    private fun hideSystemUI() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val ctrl = WindowInsetsControllerCompat(window, window.decorView)
        ctrl.hide(WindowInsetsCompat.Type.systemBars())
        ctrl.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemUI()
    }
}