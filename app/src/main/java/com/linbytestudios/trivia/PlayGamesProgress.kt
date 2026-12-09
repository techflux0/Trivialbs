package com.linbytestudios.trivia

import android.app.Activity
import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.achievement.Achievement
import com.linbytestudios.trivia.firebase.CurrencyManager

/** Reports completed match points to the configured Play Games leaderboard and achievements. */
class PlayGamesProgress(
    private val activity: Activity,
    private val onLeaderboardUpdated: () -> Unit = {},
    private val onAchievementUnlocked: (Int) -> Unit = {}
) {
    private data class AchievementProgress(
        val state: Int,
        val type: Int,
        val currentSteps: Int,
        val totalSteps: Int
    )

    fun loadAchievementScreen(currencyManager: CurrencyManager) {
        val unlocked = BooleanArray(ACHIEVEMENT_RESOURCE_IDS.size)
        PlayGames.getGamesSignInClient(activity).isAuthenticated
            .addOnSuccessListener { authResult ->
                if (!authResult.isAuthenticated) {
                    MainActivity.nativeOnAchievementsLoaded("0".repeat(100), "0".repeat(100), 0L, false)
                    return@addOnSuccessListener
                }
                val achievementsClient = PlayGames.getAchievementsClient(activity)
                achievementsClient.load(true)
                    .addOnSuccessListener { data ->
                        val progress = HashMap<String, AchievementProgress>()
                        val buffer = data.get()
                        if (buffer != null) {
                            try {
                                for (index in 0 until buffer.count) {
                                    val achievement = buffer.get(index)
                                    progress[achievement.achievementId] = AchievementProgress(
                                        achievement.state, achievement.type,
                                        if (achievement.type == Achievement.TYPE_INCREMENTAL) achievement.currentSteps else 0,
                                        if (achievement.type == Achievement.TYPE_INCREMENTAL) achievement.totalSteps else 0
                                    )
                                }
                            } finally {
                                buffer.release()
                            }
                        }
                        ACHIEVEMENT_RESOURCE_IDS.forEachIndexed { index, resourceId ->
                            unlocked[index] = progress[activity.getString(resourceId)]?.state == Achievement.STATE_UNLOCKED
                        }
                        val highestUnlockedMilestone = unlocked.indices
                            .filter { unlocked[it] }
                            .maxOfOrNull { (it + 1L) * POINTS_PER_ACHIEVEMENT } ?: 0L
                        val missingIds = ACHIEVEMENT_RESOURCE_IDS.count {
                            activity.getString(it) !in progress
                        }
                        if (missingIds > 0) {
                            Log.e(TAG, "PGS returned no player data for $missingIds configured achievement IDs")
                        }
                        publishAchievementScreen(
                            currencyManager, unlocked, highestUnlockedMilestone,
                            achievementsClient, progress
                        )
                    }
                    .addOnFailureListener { error ->
                        Log.w(TAG, "Could not load Play Games achievements", error)
                        MainActivity.nativeOnAchievementsLoaded("0".repeat(100), "0".repeat(100), 0L, false)
                    }
            }
            .addOnFailureListener { error ->
                Log.w(TAG, "Could not check Play Games sign-in", error)
                MainActivity.nativeOnAchievementsLoaded("0".repeat(100), "0".repeat(100), 0L, false)
            }
    }

    private fun publishAchievementScreen(
        currencyManager: CurrencyManager,
        unlocked: BooleanArray,
        minimumPoints: Long,
        achievementsClient: com.google.android.gms.games.AchievementsClient,
        progress: Map<String, AchievementProgress>
    ) {
        currencyManager.loadLifetimePoints { cloudPoints ->
            val lifetimePoints = maxOf(cloudPoints, minimumPoints)
            syncReachedAchievements(achievementsClient, lifetimePoints, progress, lifetimePoints)
            // Cloud points allow the in-game page to remain accurate while PGS
            // finishes syncing the corresponding achievement update.
            unlocked.indices.forEach { index ->
                if (lifetimePoints >= (index + 1L) * POINTS_PER_ACHIEVEMENT) unlocked[index] = true
            }
            currencyManager.loadAchievementRewardClaims { claimedIds ->
                val unlockedMask = unlocked.joinToString("") { if (it) "1" else "0" }
                val claimedMask = ACHIEVEMENT_RESOURCE_IDS.joinToString("") { id ->
                    if (activity.getString(id) in claimedIds) "1" else "0"
                }
                MainActivity.nativeOnAchievementsLoaded(
                    unlockedMask, claimedMask, lifetimePoints, true
                )
            }
        }
    }

    fun claimAchievementReward(index: Int, currencyManager: CurrencyManager) {
        if (index !in ACHIEVEMENT_RESOURCE_IDS.indices) {
            MainActivity.nativeOnAchievementClaimResult(index, false, false)
            return
        }
        val achievementId = activity.getString(ACHIEVEMENT_RESOURCE_IDS[index])
        val requiredPoints = (index + 1L) * POINTS_PER_ACHIEVEMENT
        currencyManager.claimAchievementReward(achievementId, requiredPoints) { claimed, newlyGranted ->
            if (claimed && newlyGranted) {
                // The cloud points are the reward authority. Push the matching
                // PGS achievement immediately as well; failures are logged and
                // retried on the next progress sync.
                PlayGames.getAchievementsClient(activity).load(true)
                    .addOnSuccessListener { data ->
                        val existing = data.get()?.let { buffer ->
                            try {
                                (0 until buffer.count).firstOrNull { buffer.get(it).achievementId == achievementId }
                                    ?.let { index -> buffer.get(index) }
                                    ?.let { achievement -> AchievementProgress(
                                        achievement.state, achievement.type,
                                        if (achievement.type == Achievement.TYPE_INCREMENTAL) achievement.currentSteps else 0,
                                        if (achievement.type == Achievement.TYPE_INCREMENTAL) achievement.totalSteps else 0
                                    ) }
                            } finally { buffer.release() }
                        }
                        syncOneAchievement(PlayGames.getAchievementsClient(activity), index,
                            achievementId, requiredPoints, requiredPoints, existing)
                    }
                    .addOnFailureListener { error -> Log.w(TAG, "Claim saved to cloud; PGS achievement refresh failed", error) }
            }
            MainActivity.nativeOnAchievementClaimResult(index, claimed, newlyGranted)
        }
    }

    fun reportMatchScore(
        lifetimePoints: Long,
        level: Int,
        wins: Int,
        totalGames: Int,
        previousLifetimePoints: Long
    ) {
        if (lifetimePoints <= 0L) return

        PlayGames.getGamesSignInClient(activity).isAuthenticated
            .addOnSuccessListener { authResult ->
                if (!authResult.isAuthenticated) return@addOnSuccessListener

                val leaderboardId = activity.getString(R.string.pgs_leaderboard_points)
                if (leaderboardId.isNotBlank()) {
                    PlayGames.getLeaderboardsClient(activity)
                        .submitScoreImmediate(
                            leaderboardId,
                            lifetimePoints,
                            "l${level.coerceAtLeast(1)}_w${wins.coerceAtLeast(0)}_g${totalGames.coerceAtLeast(0)}"
                        )
                    .addOnSuccessListener {
                        Log.i(TAG, "Submitted PGS leaderboard score=$lifetimePoints")
                        onLeaderboardUpdated()
                    }
                        .addOnFailureListener { error ->
                            Log.e(TAG, "Could not submit lifetime score=$lifetimePoints to PGS", error)
                        }
                }

                syncReachedAchievements(lifetimePoints, previousLifetimePoints)
            }
            .addOnFailureListener { error ->
                Log.w(TAG, "Could not check Play Games sign-in before reporting score", error)
            }
    }

    private fun syncReachedAchievements(
        lifetimePoints: Long,
        previousLifetimePoints: Long
    ) {
        val achievementsClient = PlayGames.getAchievementsClient(activity)

        achievementsClient.load(true)
            .addOnSuccessListener { annotatedData ->
                val progress = HashMap<String, AchievementProgress>()
                val buffer = annotatedData.get()
                if (buffer != null) {
                    try {
                        for (index in 0 until buffer.count) {
                            val achievement = buffer.get(index)
                            progress[achievement.achievementId] = AchievementProgress(
                                achievement.state, achievement.type,
                                if (achievement.type == Achievement.TYPE_INCREMENTAL) achievement.currentSteps else 0,
                                if (achievement.type == Achievement.TYPE_INCREMENTAL) achievement.totalSteps else 0
                            )
                        }
                    } finally {
                        buffer.release()
                    }
                }
                syncReachedAchievements(achievementsClient, lifetimePoints, progress, previousLifetimePoints)
            }
            .addOnFailureListener { error ->
                Log.e(TAG, "Could not load PGS achievements before sync; retry on next match", error)
            }
    }

    private fun syncReachedAchievements(
        achievementsClient: com.google.android.gms.games.AchievementsClient,
        lifetimePoints: Long,
        current: Map<String, AchievementProgress>,
        previousPoints: Long = lifetimePoints
    ) {
        ACHIEVEMENT_RESOURCE_IDS.forEachIndexed { index, resourceId ->
            val milestone = (index + 1L) * POINTS_PER_ACHIEVEMENT
            val achievementId = activity.getString(resourceId)
            if (achievementId.isBlank()) return@forEachIndexed
            syncOneAchievement(achievementsClient, index, achievementId, lifetimePoints,
                previousPoints, current[achievementId])
        }
    }

    private fun syncOneAchievement(
        client: com.google.android.gms.games.AchievementsClient,
        index: Int,
        achievementId: String,
        lifetimePoints: Long,
        previousPoints: Long,
        current: AchievementProgress?
    ) {
        val milestone = (index + 1L) * POINTS_PER_ACHIEVEMENT
        val isNewlyReached = previousPoints < milestone && lifetimePoints >= milestone
        when (current?.type) {
            Achievement.TYPE_INCREMENTAL -> {
                val totalSteps = current.totalSteps.coerceAtLeast(1)
                val pointsIntoThisMilestone = (lifetimePoints - index * POINTS_PER_ACHIEVEMENT)
                    .coerceIn(0L, POINTS_PER_ACHIEVEMENT)
                val stepsIntoThisMilestone = ((pointsIntoThisMilestone * totalSteps) /
                    POINTS_PER_ACHIEVEMENT).toInt()
                if (stepsIntoThisMilestone > current.currentSteps) {
                    client.setStepsImmediate(achievementId, stepsIntoThisMilestone)
                        .addOnSuccessListener { unlocked ->
                            Log.i(TAG, "Synced incremental achievement $achievementId steps=$stepsIntoThisMilestone/$totalSteps unlocked=$unlocked")
                            if (unlocked && isNewlyReached) announceAchievementUnlocked(index)
                        }
                        .addOnFailureListener { error ->
                            Log.e(TAG, "Could not sync incremental achievement $achievementId", error)
                        }
                }
            }
            else -> if (lifetimePoints >= milestone && current?.state != Achievement.STATE_UNLOCKED) {
                client.unlockImmediate(achievementId)
                    .addOnSuccessListener {
                        Log.i(TAG, "Unlocked PGS achievement $achievementId")
                        if (isNewlyReached) announceAchievementUnlocked(index)
                    }
                    .addOnFailureListener { error ->
                        Log.e(TAG, "Could not unlock PGS achievement $achievementId", error)
                    }
            }
        }
    }

    private fun announceAchievementUnlocked(index: Int) {
        MainActivity.nativeOnAchievementUnlocked(index)
        onAchievementUnlocked(index)
    }

    private companion object {
        const val TAG = "PlayGamesProgress"
        const val POINTS_PER_ACHIEVEMENT = 100L

        val ACHIEVEMENT_RESOURCE_IDS = intArrayOf(
            R.string.pgs_achievement_001, R.string.pgs_achievement_002,
            R.string.pgs_achievement_003, R.string.pgs_achievement_004,
            R.string.pgs_achievement_005, R.string.pgs_achievement_006,
            R.string.pgs_achievement_007, R.string.pgs_achievement_008,
            R.string.pgs_achievement_009, R.string.pgs_achievement_010,
            R.string.pgs_achievement_011, R.string.pgs_achievement_012,
            R.string.pgs_achievement_013, R.string.pgs_achievement_014,
            R.string.pgs_achievement_015, R.string.pgs_achievement_016,
            R.string.pgs_achievement_017, R.string.pgs_achievement_018,
            R.string.pgs_achievement_019, R.string.pgs_achievement_020,
            R.string.pgs_achievement_021, R.string.pgs_achievement_022,
            R.string.pgs_achievement_023, R.string.pgs_achievement_024,
            R.string.pgs_achievement_025, R.string.pgs_achievement_026,
            R.string.pgs_achievement_027, R.string.pgs_achievement_028,
            R.string.pgs_achievement_029, R.string.pgs_achievement_030,
            R.string.pgs_achievement_031, R.string.pgs_achievement_032,
            R.string.pgs_achievement_033, R.string.pgs_achievement_034,
            R.string.pgs_achievement_035, R.string.pgs_achievement_036,
            R.string.pgs_achievement_037, R.string.pgs_achievement_038,
            R.string.pgs_achievement_039, R.string.pgs_achievement_040,
            R.string.pgs_achievement_041, R.string.pgs_achievement_042,
            R.string.pgs_achievement_043, R.string.pgs_achievement_044,
            R.string.pgs_achievement_045, R.string.pgs_achievement_046,
            R.string.pgs_achievement_047, R.string.pgs_achievement_048,
            R.string.pgs_achievement_049, R.string.pgs_achievement_050,
            R.string.pgs_achievement_051, R.string.pgs_achievement_052,
            R.string.pgs_achievement_053, R.string.pgs_achievement_054,
            R.string.pgs_achievement_055, R.string.pgs_achievement_056,
            R.string.pgs_achievement_057, R.string.pgs_achievement_058,
            R.string.pgs_achievement_059, R.string.pgs_achievement_060,
            R.string.pgs_achievement_061, R.string.pgs_achievement_062,
            R.string.pgs_achievement_063, R.string.pgs_achievement_064,
            R.string.pgs_achievement_065, R.string.pgs_achievement_066,
            R.string.pgs_achievement_067, R.string.pgs_achievement_068,
            R.string.pgs_achievement_069, R.string.pgs_achievement_070,
            R.string.pgs_achievement_071, R.string.pgs_achievement_072,
            R.string.pgs_achievement_073, R.string.pgs_achievement_074,
            R.string.pgs_achievement_075, R.string.pgs_achievement_076,
            R.string.pgs_achievement_077, R.string.pgs_achievement_078,
            R.string.pgs_achievement_079, R.string.pgs_achievement_080,
            R.string.pgs_achievement_081, R.string.pgs_achievement_082,
            R.string.pgs_achievement_083, R.string.pgs_achievement_084,
            R.string.pgs_achievement_085, R.string.pgs_achievement_086,
            R.string.pgs_achievement_087, R.string.pgs_achievement_088,
            R.string.pgs_achievement_089, R.string.pgs_achievement_090,
            R.string.pgs_achievement_091, R.string.pgs_achievement_092,
            R.string.pgs_achievement_093, R.string.pgs_achievement_094,
            R.string.pgs_achievement_095, R.string.pgs_achievement_096,
            R.string.pgs_achievement_097, R.string.pgs_achievement_098,
            R.string.pgs_achievement_099, R.string.pgs_achievement_100
        )
    }
}
