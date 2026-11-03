package com.linbytestudios.trivia

import android.app.Activity
import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.achievement.Achievement

/** Reports completed match points to the configured Play Games leaderboard and achievements. */
class PlayGamesProgress(private val activity: Activity) {
    fun reportMatchScore(score: Int) {
        if (score <= 0) return

        PlayGames.getGamesSignInClient(activity).isAuthenticated
            .addOnSuccessListener { authResult ->
                if (!authResult.isAuthenticated) return@addOnSuccessListener

                val leaderboardId = activity.getString(R.string.pgs_leaderboard_points)
                if (leaderboardId.isNotBlank()) {
                    PlayGames.getLeaderboardsClient(activity)
                        .submitScore(leaderboardId, score.toLong())
                }

                PlayGames.getPlayersClient(activity).currentPlayer
                    .addOnSuccessListener { player ->
                        recordLifetimePoints(player.playerId, score)
                    }
                    .addOnFailureListener { error ->
                        Log.w(TAG, "Could not identify Play Games player for achievements", error)
                    }
            }
            .addOnFailureListener { error ->
                Log.w(TAG, "Could not check Play Games sign-in before reporting score", error)
            }
    }

    private fun recordLifetimePoints(playerId: String, score: Int) {
        if (playerId.isBlank()) return

        val preferences = activity.getSharedPreferences(PREFERENCES, Activity.MODE_PRIVATE)
        val totalPointsKey = "lifetime_points_$playerId"
        val achievementsClient = PlayGames.getAchievementsClient(activity)

        achievementsClient.load(false)
            .addOnSuccessListener { annotatedData ->
                val unlockedIds = HashSet<String>()
                val buffer = annotatedData.get()
                if (buffer != null) {
                    try {
                        for (index in 0 until buffer.count) {
                            val achievement = buffer.get(index)
                            if (achievement.state == Achievement.STATE_UNLOCKED) {
                                unlockedIds.add(achievement.achievementId)
                            }
                        }
                    } finally {
                        buffer.release()
                    }
                }

                val highestUnlockedMilestone = ACHIEVEMENT_RESOURCE_IDS.indices
                    .filter { unlockedIds.contains(activity.getString(ACHIEVEMENT_RESOURCE_IDS[it])) }
                    .maxOfOrNull { (it + 1) * POINTS_PER_ACHIEVEMENT } ?: 0
                val savedPoints = preferences.getLong(totalPointsKey, 0L)
                val updatedPoints = maxOf(savedPoints, highestUnlockedMilestone.toLong()) + score
                preferences.edit().putLong(totalPointsKey, updatedPoints).apply()
                unlockReachedAchievements(achievementsClient, updatedPoints, unlockedIds)
            }
            .addOnFailureListener { error ->
                // Keep local progress moving if Play Games cannot load achievement states now.
                val updatedPoints = preferences.getLong(totalPointsKey, 0L) + score
                preferences.edit().putLong(totalPointsKey, updatedPoints).apply()
                unlockReachedAchievements(achievementsClient, updatedPoints, emptySet())
                Log.w(TAG, "Could not load achievement state; using saved player progress", error)
            }
    }

    private fun unlockReachedAchievements(
        achievementsClient: com.google.android.gms.games.AchievementsClient,
        lifetimePoints: Long,
        alreadyUnlocked: Set<String>
    ) {
        ACHIEVEMENT_RESOURCE_IDS.forEachIndexed { index, resourceId ->
            val milestone = (index + 1L) * POINTS_PER_ACHIEVEMENT
            val achievementId = activity.getString(resourceId)
            if (achievementId.isNotBlank() &&
                lifetimePoints >= milestone &&
                !alreadyUnlocked.contains(achievementId)
            ) {
                achievementsClient.unlock(achievementId)
            }
        }
    }

    private companion object {
        const val TAG = "PlayGamesProgress"
        const val PREFERENCES = "play_games_progress"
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
