package com.linbytestudios.trivia

import android.app.AlarmManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.net.Uri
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
import com.linbytestudios.trivia.firebase.AuthJNI
import com.linbytestudios.trivia.firebase.BillingManager
import com.linbytestudios.trivia.firebase.CategoryUnlockStore
import com.linbytestudios.trivia.firebase.CurrencyManager
import com.linbytestudios.trivia.firebase.FirebaseAuthManager
import com.linbytestudios.trivia.firebase.LeaderboardRepository
import com.linbytestudios.trivia.firebase.QuizRepository
import com.linbytestudios.trivia.firebase.RewardClaimStore
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.FirebaseFirestoreSettings
import com.google.firebase.auth.FirebaseAuth
import java.io.File
import org.json.JSONObject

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
    private lateinit var playerCloudSave: PlayGamesCloudSave
    @Volatile private var playerSyncInFlight = false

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
        @JvmStatic external fun nativeSetAppInfo(gameName: String, versionName: String)
        @JvmStatic external fun nativeOnRoomCode(code: String)
        @JvmStatic external fun nativeOnAchievementsLoaded(
            unlockedMask: String, claimedMask: String, lifetimePoints: Long, success: Boolean)
        @JvmStatic external fun nativeOnAchievementClaimResult(
            index: Int, success: Boolean, newlyGranted: Boolean)
        @JvmStatic external fun nativeOnAchievementUnlocked(index: Int)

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

        RemoteImageLoader.initialize(applicationContext)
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
        FirebaseAuth.getInstance().signInAnonymously()

        // PHASE 5 + 6: init repositories early (auth not required for quiz data)
        leaderboardRepo  = LeaderboardRepository(this) { id, title, message ->
            showGameNotification(id, title, message)
        }
        quizRepo         = QuizRepository(this)
        currencyManager  = CurrencyManager(
            onRewardReadyDelay = { delayMs -> scheduleRewardReadyNotification(delayMs) },
            onMatchProgressSaved = { data, previousPoints ->
                PlayGamesProgress(
                    this,
                    onLeaderboardUpdated = { leaderboardRepo.fetchLeaderboard() },
                    onAchievementUnlocked = { index ->
                        showGameNotification(
                            4300 + index,
                            "Achievement unlocked",
                            "You reached ${(index + 1) * 100} Trivia points."
                        )
                    }
                )
                    .reportMatchScore(
                        data.lifetimePoints, data.level, data.wins,
                        data.wins + data.losses, previousPoints
                    )
            },
            rewardClaimStore = RewardClaimStore(this),
            categoryUnlockStore = CategoryUnlockStore(this)
        )
        playerCloudSave = PlayGamesCloudSave(this)
        billingManager   = BillingManager(this, onVerifiedPurchase = { productId, token ->
            currencyManager.grantVerifiedPurchase(productId, token)
            showGameNotification(
                4204,
                "Purchase confirmed",
                if (productId == BillingManager.STARTER) {
                    "Your Starter Pack rewards are ready."
                } else {
                    "Your gem purchase has been confirmed."
                }
            )
        })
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
                nativeSetAppInfo(BuildConfig.GAME_NAME, BuildConfig.VERSION_NAME)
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
        if (::currencyManager.isInitialized) currencyManager.refreshCloudSave()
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
                    if (!::playerCloudSave.isInitialized) {
                        authJNI.notifyAuthSuccess(userJson)
                    } else {
                        playerCloudSave.load { cloud, error ->
                            if (cloud == null) {
                                android.util.Log.e("MainActivity", "Player cloud save load failed: $error")
                                authJNI.notifyAuthFailure("Could not sync player data from Google Play Games")
                                return@load
                            }
                            val profileData = JSONObject(userJson)
                            currencyManager.useCloudSave(playerCloudSave, cloud,
                                profileData.optString("pgsPlayerId", profileData.optString("uid")))
                            if (::billingManager.isInitialized) billingManager.onPlayerCloudReady()
                            currencyManager.importLegacyCategoryUnlocks(
                                profileData.optString("uid")
                            ) { syncedCloud ->
                                val profile = JSONObject(userJson)
                                    .put("level", syncedCloud.level).put("xp", syncedCloud.xp)
                                    .put("xpToNextLevel", syncedCloud.xpToNextLevel)
                                    .put("coins", syncedCloud.coins).put("gems", syncedCloud.gems)
                                    .put("totalGames", syncedCloud.wins + syncedCloud.losses)
                                    .put("wins", syncedCloud.wins).put("losses", syncedCloud.losses)
                                    .put("correctAnswers", syncedCloud.correctAnswers)
                                    .put("wrongAnswers", syncedCloud.wrongAnswers)
                                    .put("currentStreak", syncedCloud.currentStreak)
                                    .put("bestStreak", syncedCloud.bestStreak)
                                    .put("rating", syncedCloud.rating)
                                authJNI.notifyAuthSuccess(profile.toString())
                                CurrencyManager.nativeOnCurrencyUpdated(0, syncedCloud.coins)
                                CurrencyManager.nativeOnCurrencyUpdated(1, syncedCloud.gems)
                                CurrencyManager.nativeOnCategoryUnlocksUpdated(
                                    (syncedCloud.unlockedCategories + "technology").distinct().joinToString(",")
                                )
                            }
                        }
                    }
                    if (::leaderboardRepo.isInitialized) leaderboardRepo.fetchLeaderboard()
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
        android.util.Log.d("MainActivity", "Checking automatic Play Games sign-in")
        PlayGames.getGamesSignInClient(this).isAuthenticated
            .addOnSuccessListener { result -> if (result.isAuthenticated) syncPlayGamesPlayer() }
            .addOnFailureListener { error -> android.util.Log.w("MainActivity", "Play Games automatic sign-in unavailable", error) }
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

                    syncPlayGamesPlayer()
                }
        }
    }

    private fun syncPlayGamesPlayer(retrySignIn: Boolean = true) {
        if (playerSyncInFlight) {
            android.util.Log.d("MainActivity", "Skipping duplicate PGS player sync")
            return
        }
        playerSyncInFlight = true
        val signInClient = PlayGames.getGamesSignInClient(this)
        signInClient.isAuthenticated
            .addOnSuccessListener { authResult ->
                android.util.Log.i("MainActivity", "PGS isAuthenticated=${authResult.isAuthenticated}")
                if (authResult.isAuthenticated) {
                    loadPlayGamesPlayer(retrySignIn)
                } else if (retrySignIn) {
                    signInClient.signIn()
                        .addOnSuccessListener { result ->
                            if (result.isAuthenticated) loadPlayGamesPlayer(retrySignIn = false)
                            else {
                                playerSyncInFlight = false
                                showPlayGamesSignInRequired()
                            }
                        }
                        .addOnFailureListener { error ->
                            playerSyncInFlight = false
                            android.util.Log.e("MainActivity", "Explicit PGS sign-in failed", error)
                            showPlayGamesSignInRequired()
                        }
                } else {
                    playerSyncInFlight = false
                    showPlayGamesSignInRequired()
                }
            }
            .addOnFailureListener { error ->
                playerSyncInFlight = false
                android.util.Log.e("MainActivity", "Could not check PGS authentication", error)
                showPlayGamesSignInRequired()
            }
    }

    private fun loadPlayGamesPlayer(retrySignIn: Boolean) {
        PlayGames.getPlayersClient(this).currentPlayer
            .addOnSuccessListener { player ->
                android.util.Log.i("MainActivity", "PGS currentPlayer loaded: ${player.playerId}")
                playerCloudSave.load { cloud, error ->
                    if (cloud == null) {
                        playerSyncInFlight = false
                        val message = if (error?.contains("SIGN_IN_REQUIRED", ignoreCase = true) == true) {
                            "Google Play Games signed you in, but Saved Games is not active for Trivia yet. Clear Google Play services data or wait up to 24 hours after enabling Saved Games, then reopen the game."
                        } else {
                            "Could not load your Google Play Games cloud save: ${error ?: "unknown error"}"
                        }
                        android.util.Log.e("MainActivity", message)
                        authJNI.notifyAuthFailure(message)
                        return@load
                    }
                    val legacyPrefs = getSharedPreferences("play_games_progress", MODE_PRIVATE)
                    val legacyPointsKey = "lifetime_points_${player.playerId}"
                    val migratedPoints = legacyPrefs.getLong(legacyPointsKey, 0L)
                    if (migratedPoints > cloud.lifetimePoints) {
                        val migrated = cloud.copy(lifetimePoints = migratedPoints)
                        playerCloudSave.save(migrated) { saved, saveError ->
                            if (saved) {
                                legacyPrefs.edit().remove(legacyPointsKey).apply()
                                finishPlayGamesPlayerLoad(player, migrated)
                            } else {
                                android.util.Log.w("MainActivity", "Could not migrate legacy PGS score: $saveError")
                                finishPlayGamesPlayerLoad(player, cloud)
                            }
                        }
                    } else {
                        legacyPrefs.edit().remove(legacyPointsKey).apply()
                        finishPlayGamesPlayerLoad(player, cloud)
                    }
                }
            }
            .addOnFailureListener { error ->
                playerSyncInFlight = false
                val apiException = error as? ApiException
                if (retrySignIn && apiException?.statusCode == 4) {
                    android.util.Log.w("MainActivity", "currentPlayer returned SIGN_IN_REQUIRED; refreshing PGS session")
                    PlayGames.getGamesSignInClient(this).signIn()
                        .addOnSuccessListener { result ->
                            if (result.isAuthenticated) loadPlayGamesPlayer(retrySignIn = false)
                            else showPlayGamesSignInRequired()
                        }
                        .addOnFailureListener { signInError ->
                            android.util.Log.e("MainActivity", "PGS reauthentication failed", signInError)
                            showPlayGamesSignInRequired()
                        }
                    return@addOnFailureListener
                }
                val message = "Could not load your Google Play Games profile: ${error.localizedMessage ?: "unknown error"}"
                android.util.Log.e("MainActivity", message, error)
                authJNI.notifyAuthFailure(message)
            }
    }

    private fun finishPlayGamesPlayerLoad(
        player: com.google.android.gms.games.Player,
        cloud: PlayGamesCloudSave.PlayerData
    ) {
        playerSyncInFlight = false
        currencyManager.useCloudSave(playerCloudSave, cloud, player.playerId.orEmpty())
        if (::billingManager.isInitialized) billingManager.onPlayerCloudReady()
        if (::leaderboardRepo.isInitialized) leaderboardRepo.fetchLeaderboard()
        val photoUri = player.hiResImageUri?.toString()
            ?.takeIf { it.isNotBlank() }
            ?: player.iconImageUri?.toString().orEmpty()
        val profile = JSONObject()
            .put("uid", player.playerId)
            .put("pgsPlayerId", player.playerId)
            .put("username", player.displayName ?: "Player")
            .put("displayName", player.displayName ?: "Player")
            .put("level", cloud.level).put("xp", cloud.xp)
            .put("xpToNextLevel", cloud.xpToNextLevel)
            .put("coins", cloud.coins).put("gems", cloud.gems)
            .put("totalGames", cloud.wins + cloud.losses)
            .put("wins", cloud.wins).put("losses", cloud.losses)
            .put("correctAnswers", cloud.correctAnswers)
            .put("wrongAnswers", cloud.wrongAnswers)
            .put("currentStreak", cloud.currentStreak)
            .put("bestStreak", cloud.bestStreak).put("rating", cloud.rating)
        RemoteImageLoader.loadShareableAvatar(photoUri) { sharedAvatar ->
            // PGS returns a GMS-owned content URI. It is suitable for
            // ImageManager on this device, but another Quiz War client cannot
            // read it, so publish a compact JPEG data URI to native/profile
            // state and the lobby's Photon player properties.
            profile.put("photoUrl", sharedAvatar ?: photoUri)
            authJNI.notifyAuthSuccess(profile.toString())
        }
    }

    private fun showPlayGamesSignInRequired() {
        runOnUiThread {
            val message = "Play Games couldn't sign in to sync your save. Open the Play Games app, confirm this game is signed in, then try again."
            authJNI.notifyAuthFailure(message)
            Toast.makeText(this, message, Toast.LENGTH_LONG).show()
        }
    }

    fun triggerSignOut() {
        currencyManager.clearCloudSave()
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
            result == "action:load_achievements" -> {
                if (::currencyManager.isInitialized) {
                    PlayGamesProgress(this).loadAchievementScreen(currencyManager)
                }
            }
            result.startsWith("action:achievement_claim:") -> {
                val index = result.removePrefix("action:achievement_claim:").toIntOrNull()
                if (index != null && ::currencyManager.isInitialized) {
                    PlayGamesProgress(this).claimAchievementReward(index, currencyManager)
                }
            }
            result.startsWith("action:open_store:") -> {
                openPlayStoreListing(result.removePrefix("action:open_store:"))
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

    private fun openPlayStoreListing(packageId: String) {
        val storeUrl = when (packageId) {
            "com.linbytestudios.tictactoe" ->
                "https://play.google.com/store/apps/details?id=com.linbytestudios.tictactoe"
            "com.linbytestudios.quiz" ->
                "https://play.google.com/store/apps/details?id=com.linbytestudios.quiz"
            else -> return
        }
        val marketIntent = Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=$packageId"))
            .setPackage("com.android.vending")
        try {
            startActivity(marketIntent)
        } catch (_: android.content.ActivityNotFoundException) {
            try {
                startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(storeUrl)))
            } catch (error: Exception) {
                android.util.Log.w("MainActivity", "Could not open Play Store listing", error)
                Toast.makeText(this, "Could not open Google Play", Toast.LENGTH_SHORT).show()
            }
        }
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

    fun showGameNotification(id: Int, title: String, message: String) {
        TriviaNotifications.post(this, id, title, message)
    }

    private fun createNotificationChannel() {
        TriviaNotifications.createChannel(this)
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
        TriviaNotifications.post(
            context,
            4019,
            "Daily reward ready",
            "Open Trivia to claim your next reward."
        )
    }
}
