package com.linbytestudios.trivia

import android.app.AlarmManager
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.media.AudioAttributes
import android.media.MediaPlayer
import android.media.SoundPool
import android.os.Build
import android.os.Bundle
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.google.android.gms.common.api.ApiException
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.PlayGamesSdk
import com.google.android.gms.tasks.Task
import com.linbytestudios.trivia.firebase.AuthJNI
import com.linbytestudios.trivia.firebase.BillingManager
import com.linbytestudios.trivia.firebase.CurrencyManager
import com.linbytestudios.trivia.firebase.FirebaseAuthManager
import com.linbytestudios.trivia.firebase.LeaderboardRepository
import com.linbytestudios.trivia.firebase.QuizRepository
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.FirebaseFirestoreSettings
import java.io.File

class MainActivity : AppCompatActivity() {

    private lateinit var soundPool: SoundPool
    private val soundIds   = HashMap<String, Int>()
    private val soundReady = HashMap<Int, Boolean>()
    private val soundPathsById = HashMap<Int, String>()
    private val pendingSoundPlays = HashSet<String>()
    private val mediaPlayers = HashMap<String, MediaPlayer>()
    private var currentMusic: MediaPlayer? = null
    private var currentMusicPath: String = ""
    @Volatile private var appInForeground = false
    private var pausedMusicPath = ""

    private lateinit var gameSurface: GameSurfaceView
    private lateinit var imguiView:   ImGuiGLSurfaceView

    private lateinit var authManager: FirebaseAuthManager
    private lateinit var authJNI: AuthJNI

    // PHASE 2 – settings persistence
    private lateinit var settingsManager: SettingsManager

    // PHASE 5 – leaderboard
    private lateinit var leaderboardRepo: LeaderboardRepository

    // PHASE 6 – quiz
    private lateinit var quizRepo: QuizRepository

    // PHASE 7 – currency
    private lateinit var currencyManager: CurrencyManager

    // PHASE 8 – billing (in-app purchases)
    private lateinit var billingManager: BillingManager

    // Connectivity check for the native splash gate
    private lateinit var networkMonitor: NetworkMonitor

    companion object {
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
        // PHASE 3+4 FIX: nativeRenderImGui now returns String (was void - broke all popup actions)
        @JvmStatic external fun nativeRenderImGui(dt: Float): String

        @JvmStatic external fun nativeSetCurrency(slot: Int, amount: Int)
        @JvmStatic external fun nativeOnRoomCode(code: String)

        // PHASE 7 – register CurrencyManager with C++ JNI
        @JvmStatic external fun nativeRegisterCurrencyManager(mgr: CurrencyManager)
        // PHASE 2: register SettingsManager so C++ can persist toggle changes
        @JvmStatic external fun nativeRegisterSettingsManager(mgr: SettingsManager)
        // PHASE 8: register BillingManager so C++ can launch purchases
        @JvmStatic external fun nativeRegisterBillingManager(mgr: BillingManager)
        // PHASE 5: register LeaderboardRepository so C++ refresh can re-fetch
        @JvmStatic external fun nativeRegisterLeaderboardRepo(repo: LeaderboardRepository)
        // PHASE 6: register QuizRepository so C++ can request a fresh per-match fetch
        @JvmStatic external fun nativeRegisterQuizRepo(repo: QuizRepository)
        // Connectivity: register NetworkMonitor so the native splash can gate on internet
        @JvmStatic external fun nativeRegisterNetworkMonitor(monitor: NetworkMonitor)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        supportActionBar?.hide()
        hideSystemUI()
        PlayGamesSdk.initialize(applicationContext)
        configureFirestore()
        setupSoundPool()
        createNotificationChannel()
        requestNotificationPermissionIfNeeded()

        // PHASE 2: init settings before native so settings are ready at startup
        settingsManager = SettingsManager(this)

        setupAuth()

        // PHASE 5 + 6: init repositories early (auth not required for quiz data)
        leaderboardRepo  = LeaderboardRepository()
        leaderboardRepo.prefetchLeaderboard()
        quizRepo         = QuizRepository()
        currencyManager  = CurrencyManager(onRewardReadyDelay = { delayMs -> scheduleRewardReadyNotification(delayMs) })
        billingManager   = BillingManager(this)
        billingManager.start()
        networkMonitor   = NetworkMonitor(this)

        gameSurface = GameSurfaceView(
            context     = this,
            assets      = assets,
            onPlayAudio = { path -> handleAudioAction(path) },
            onTouch     = { x, y -> nativeOnTouch(x, y) }
        )

        imguiView = ImGuiGLSurfaceView(this)
        // Route ImGui profile actions, sign-out, and sounds to the activity.
        imguiView.onAction = { result -> handleAudioAction(result) }

        val root = FrameLayout(this).apply {
            layoutParams = ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT)
        }
        root.addView(gameSurface, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
        root.addView(imguiView,   ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)

        setContentView(root)

        gameSurface.post {
            val w = gameSurface.width
            val h = gameSurface.height
            Thread({
                nativeInit(assets, w, h)
                runOnUiThread {
                    settingsManager.pushToNative()
                    nativeRegisterSettingsManager(settingsManager)
                    nativeRegisterCurrencyManager(currencyManager)
                    nativeRegisterBillingManager(billingManager)
                    nativeRegisterLeaderboardRepo(leaderboardRepo)
                    nativeRegisterQuizRepo(quizRepo)
                    nativeRegisterNetworkMonitor(networkMonitor)
                    restoreSignedInUser()
                    quizRepo.fetchAllCategories()
                }
            }, "NativeInit").start()
        }
    }

    override fun onResume() {
        super.onResume()
        appInForeground = true
        imguiView.onResume()
        resumeGameAudio()
    }

    override fun onPause() {
        appInForeground = false
        pauseGameAudio()
        super.onPause()
        imguiView.onPause()
    }

    override fun onDestroy() {
        super.onDestroy()
        if (::imguiView.isInitialized) imguiView.shutdown()
        if (::billingManager.isInitialized) billingManager.end()
        gameSurface.release()
        soundPool.release()
        stopMusic()
        mediaPlayers.values.forEach { it.release() }
        mediaPlayers.clear()
    }

    private fun setupAuth() {
        authJNI     = AuthJNI(this)
        authManager = FirebaseAuthManager()
        authManager.setCallback(object : FirebaseAuthManager.AuthCallback {
            override fun onSuccess(userJson: String) {
                runOnUiThread {
                    android.util.Log.d("MainActivity", "Auth success")
                    authJNI.notifyAuthSuccess(userJson)
                    if (::leaderboardRepo.isInitialized) leaderboardRepo.prefetchLeaderboard()
                }
            }
            override fun onFailure(errorMessage: String) {
                if (errorMessage == "No saved session") return
                runOnUiThread {
                    android.util.Log.e("MainActivity", "Auth failure: $errorMessage")
                    authJNI.notifyAuthFailure(errorMessage)
                    Toast.makeText(this@MainActivity, errorMessage, Toast.LENGTH_LONG).show()
                }
            }
        })
    }

    private fun restoreSignedInUser() {
        android.util.Log.d("MainActivity", "Restoring signed-in user if available")
        authManager.restoreCurrentUser()
    }

    fun triggerPlayGamesSignIn(linkCurrentFirebaseAccount: Boolean = false) {
        runOnUiThread {
            PlayGames.getGamesSignInClient(this)
                .signIn()
                .addOnCompleteListener { signInTask ->
                    if (!signInTask.isSuccessful) {
                        val error = signInTask.exception
                        val statusCode = (error as? ApiException)?.statusCode
                        val message = buildString {
                            append("Play Games sign-in failed")
                            if (statusCode != null) append(" (status $statusCode)")
                            error?.localizedMessage?.takeIf { it.isNotBlank() }?.let {
                                append(": ").append(it)
                            }
                        }
                        android.util.Log.e("MainActivity", message, error)
                        authJNI.notifyAuthFailure(message)
                        Toast.makeText(this, message, Toast.LENGTH_LONG).show()
                        return@addOnCompleteListener
                    }

                    if (!signInTask.result.isAuthenticated) {
                        val message = "Play Games did not authenticate this account. Check that the device is signed in to Play Games and that this account is enabled as a tester in Play Console."
                        android.util.Log.w("MainActivity", "Play Games sign-in completed with isAuthenticated=false")
                        authJNI.notifyAuthFailure(message)
                        Toast.makeText(this, message, Toast.LENGTH_LONG).show()
                        return@addOnCompleteListener
                    }

                    requestPlayGamesFirebaseCredential(linkCurrentFirebaseAccount)
                }
        }
    }

    private fun requestPlayGamesFirebaseCredential(linkCurrentFirebaseAccount: Boolean) {
        val serverAccessTask: Task<String> = PlayGames.getGamesSignInClient(this)
            .requestServerSideAccess(getString(R.string.games_server_client_id), false)
        serverAccessTask.addOnSuccessListener { serverAuthCode ->
                if (serverAuthCode.isNullOrBlank()) {
                    val message = "Play Games did not return a server authentication code"
                    authJNI.notifyAuthFailure(message)
                    Toast.makeText(this, message, Toast.LENGTH_LONG).show()
                    return@addOnSuccessListener
                }

                PlayGames.getPlayersClient(this).currentPlayer
                    .addOnSuccessListener { player ->
                        authManager.authenticateWithPlayGames(
                            serverAuthCode,
                            player.displayName.orEmpty(),
                            player.iconImageUri?.toString().orEmpty(),
                            linkCurrentFirebaseAccount
                        )
                    }
                    .addOnFailureListener { error ->
                        android.util.Log.w("MainActivity", "Could not load Play Games profile", error)
                        authManager.authenticateWithPlayGames(
                            serverAuthCode,
                            "",
                            "",
                            linkCurrentFirebaseAccount
                        )
                    }
        }
        serverAccessTask.addOnFailureListener { error ->
                val message = "Could not connect Play Games to Trivia: ${error.message ?: "unknown error"}"
                android.util.Log.e("MainActivity", message, error)
                authJNI.notifyAuthFailure(message)
                Toast.makeText(this, message, Toast.LENGTH_LONG).show()
        }
    }

    fun triggerSignOut() {
        authManager.signOut()
    }

    fun triggerDeleteAccount() {
        authManager.deleteAccount()
    }

    private fun handleAudioAction(result: String) {
        if (::settingsManager.isInitialized && !settingsManager.isMusicEnabled()) stopMusic()
        if (result.contains("|")) {
            result.split("|").forEach { handleAudioAction(it) }
            return
        }
        when {
            result == "action:sign_in"          -> triggerPlayGamesSignIn()
            result == "action:link_play_games"  -> triggerPlayGamesSignIn(linkCurrentFirebaseAccount = true)
            result == "action:sign_out"         -> triggerSignOut()
            result == "action:delete_account"   -> triggerDeleteAccount()
            result.startsWith("action:pgs_match_score:") -> {
                result.removePrefix("action:pgs_match_score:").toIntOrNull()
                    ?.let { PlayGamesProgress(this).reportMatchScore(it) }
            }
            result.startsWith("clipboard:")     -> copyRoomCodeToClipboard(result.removePrefix("clipboard:"))
            result.startsWith("music:")         -> playMusic(result.removePrefix("music:"))
            result == "action:vibrate_wrong"    -> vibrateWrongAnswer()
            result.isNotEmpty()                 -> playSound(result)
        }
    }

    private fun copyRoomCodeToClipboard(roomCode: String) {
        if (roomCode.isEmpty()) return
        val clipboard = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
        clipboard.setPrimaryClip(ClipData.newPlainText("Room code", roomCode))
        Toast.makeText(this, "Room code copied", Toast.LENGTH_SHORT).show()
    }

    private fun setupSoundPool() {
        val attrs = AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
            .build()
        soundPool = SoundPool.Builder().setMaxStreams(6).setAudioAttributes(attrs).build()
        soundPool.setOnLoadCompleteListener { _, sampleId, status ->
            val shouldPlay = synchronized(this) {
                if (status == 0) {
                    soundReady[sampleId] = true
                    val path = soundPathsById[sampleId]
                    path != null && pendingSoundPlays.remove(path)
                } else {
                    soundReady[sampleId] = false
                    soundPathsById[sampleId]?.let { pendingSoundPlays.remove(it) }
                    android.util.Log.w("MainActivity", "Sound load failed sampleId=$sampleId status=$status")
                    false
                }
            }
            if (shouldPlay && appInForeground && ::settingsManager.isInitialized && settingsManager.isSoundEnabled()) {
                soundPool.play(sampleId, 1f, 1f, 1, 0, 1f)
            }
        }
    }

    private fun configureFirestore() {
        try {
            @Suppress("DEPRECATION")
            FirebaseFirestore.getInstance().firestoreSettings =
                FirebaseFirestoreSettings.Builder()
                    .setPersistenceEnabled(true)
                    .build()
        } catch (e: IllegalStateException) {
            android.util.Log.w("MainActivity", "Firestore settings already locked: ${e.message}")
        }
    }

    private fun loadSound(assetPath: String) {
        if (soundIds.containsKey(assetPath)) return
        try {
            val cleanPath = assetPath.trim().replace('\\', '/').removePrefix("assets/")
            val afd = assets.openFd(cleanPath)
            val id = soundPool.load(afd, 1)
            soundIds[assetPath] = id
            soundIds[cleanPath] = id
            soundReady[id] = false
            soundPathsById[id] = cleanPath
        } catch (e: Exception) {
            android.util.Log.w("MainActivity", "Sound asset not found: $assetPath ${e.message}")
        }
    }

    private fun playSound(audioPath: String) {
        if (!appInForeground) return
        val cleanPath = audioPath.trim().replace('\\', '/').removePrefix("assets/")
        if (cleanPath.isEmpty()) return
        if (!settingsManager.isSoundEnabled()) {
            android.util.Log.d("MainActivity", "Sound skipped because SFX are disabled: $cleanPath")
            return
        }
        android.util.Log.d("MainActivity", "playSound requested: $cleanPath")
        if (cleanPath.startsWith("/data/data/")) {
            playFromCacheFile(cleanPath)
            return
        }
        if (!soundIds.containsKey(cleanPath)) loadSound(cleanPath)
        val id = synchronized(this) { soundIds[cleanPath] }
        val isReady = synchronized(this) { id != null && soundReady[id] == true }
        if (id != null && isReady) {
            android.util.Log.d("MainActivity", "SoundPool play id=$id path=$cleanPath")
            soundPool.play(id, 1f, 1f, 1, 0, 1f)
        } else if (id != null) {
            android.util.Log.d("MainActivity", "SoundPool pending id=$id path=$cleanPath")
            synchronized(this) { pendingSoundPlays.add(cleanPath) }
        } else {
            android.util.Log.w("MainActivity", "Sound was not loaded: $cleanPath")
        }
    }

    private fun playMusic(assetPath: String) {
        if (assetPath == "stop" || assetPath.isEmpty() || !settingsManager.isMusicEnabled()) {
            pausedMusicPath = ""
            stopMusic()
            return
        }
        if (!appInForeground) {
            pausedMusicPath = assetPath
            stopMusic()
            return
        }
        if (assetPath == currentMusicPath && currentMusic?.isPlaying == true) return
        stopMusic()
        try {
            currentMusic = MediaPlayer().apply {
                if (assetPath.startsWith("/data/data/")) {
                    setDataSource(assetPath)
                } else {
                    val afd = assets.openFd(assetPath)
                    setDataSource(afd.fileDescriptor, afd.startOffset, afd.length)
                }
                isLooping = true
                setVolume(0.45f, 0.45f)
                prepare()
                start()
            }
            currentMusicPath = assetPath
        } catch (e: Exception) {
            android.util.Log.w("MainActivity", "Music asset not available: $assetPath ${e.message}")
        }
    }

    private fun stopMusic() {
        currentMusic?.let {
            try { it.stop() } catch (_: Exception) {}
            it.release()
        }
        currentMusic = null
        currentMusicPath = ""
    }

    private fun pauseGameAudio() {
        pausedMusicPath = try {
            if (::settingsManager.isInitialized && settingsManager.isMusicEnabled() && currentMusic?.isPlaying == true)
                currentMusicPath
            else ""
        } catch (_: Exception) {
            ""
        }

        try {
            currentMusic?.takeIf { it.isPlaying }?.pause()
        } catch (e: Exception) {
            android.util.Log.w("MainActivity", "Could not pause background music: ${e.message}")
        }

        if (::soundPool.isInitialized) {
            try { soundPool.autoPause() } catch (_: Exception) {}
        }
        synchronized(this) { pendingSoundPlays.clear() }

        mediaPlayers.values.forEach { player ->
            try { player.stop() } catch (_: Exception) {}
            try { player.release() } catch (_: Exception) {}
        }
        mediaPlayers.clear()
    }

    private fun resumeGameAudio() {
        if (::soundPool.isInitialized && ::settingsManager.isInitialized && settingsManager.isSoundEnabled()) {
            try { soundPool.autoResume() } catch (_: Exception) {}
        }

        if (!::settingsManager.isInitialized || !settingsManager.isMusicEnabled()) {
            pausedMusicPath = ""
            stopMusic()
            return
        }

        try {
            val player = currentMusic
            if (player != null) {
                if (!player.isPlaying) player.start()
                pausedMusicPath = ""
            } else if (pausedMusicPath.isNotEmpty()) {
                val path = pausedMusicPath
                pausedMusicPath = ""
                playMusic(path)
            }
        } catch (e: Exception) {
            android.util.Log.w("MainActivity", "Could not resume game audio: ${e.message}")
        }
    }

    private fun vibrateWrongAnswer() {
        if (!settingsManager.isVibrationEnabled()) return
        try {
            val vibrator = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                (getSystemService(VIBRATOR_MANAGER_SERVICE) as VibratorManager).defaultVibrator
            } else {
                @Suppress("DEPRECATION")
                getSystemService(VIBRATOR_SERVICE) as Vibrator
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                vibrator.vibrate(VibrationEffect.createOneShot(70, VibrationEffect.DEFAULT_AMPLITUDE))
            } else {
                @Suppress("DEPRECATION")
                vibrator.vibrate(70)
            }
        } catch (e: Exception) {
            android.util.Log.w("MainActivity", "Vibration failed: ${e.message}")
        }
    }

    fun scheduleRewardReadyNotification(delayMs: Long) {
        if (!settingsManager.isNotificationsEnabled() || delayMs <= 0L) return
        val pending = PendingIntent.getBroadcast(
            this,
            4017,
            Intent(this, RewardReadyReceiver::class.java),
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )
        (getSystemService(ALARM_SERVICE) as AlarmManager).setAndAllowWhileIdle(
            AlarmManager.RTC_WAKEUP,
            System.currentTimeMillis() + delayMs,
            pending
        )
    }

    private fun createNotificationChannel() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) return
        val channel = NotificationChannel(
            "daily_rewards",
            "Daily Rewards",
            NotificationManager.IMPORTANCE_DEFAULT
        )
        getSystemService(NotificationManager::class.java).createNotificationChannel(channel)
    }

    private fun requestNotificationPermissionIfNeeded() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            requestPermissions(arrayOf(android.Manifest.permission.POST_NOTIFICATIONS), 4016)
        }
    }

    private fun playFromCacheFile(filePath: String) {
        if (!appInForeground) return
        try {
            val file = File(filePath)
            if (!file.exists()) return
            mediaPlayers[filePath]?.let { it.stop(); it.release() }
            val mp = MediaPlayer().apply {
                setDataSource(filePath)
                prepare()
                start()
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
        ctrl.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemUI()
    }
}

class RewardReadyReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent?) {
        val launch = context.packageManager.getLaunchIntentForPackage(context.packageName)
        val pending = PendingIntent.getActivity(
            context,
            4018,
            launch,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )
        val builder = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            android.app.Notification.Builder(context, "daily_rewards")
        } else {
            @Suppress("DEPRECATION")
            android.app.Notification.Builder(context)
        }
        val notification = builder
            .setSmallIcon(android.R.drawable.star_big_on)
            .setContentTitle("Daily reward ready")
            .setContentText("Open Trivia to claim your next reward.")
            .setContentIntent(pending)
            .setAutoCancel(true)
            .build()
        (context.getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager)
            .notify(4019, notification)
    }
}
