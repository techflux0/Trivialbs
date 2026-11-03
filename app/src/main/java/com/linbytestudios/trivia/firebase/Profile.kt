package com.linbytestudios.trivia.firebase

import com.google.firebase.auth.FirebaseUser
import com.google.firebase.firestore.FirebaseFirestore

class PlayerProfileCreator(private val db: FirebaseFirestore) {

    fun createProfile(
        user: FirebaseUser,
        playerNameOverride: String = "",
        photoUrlOverride: String = "",
        provider: String = "play_games"
    ): HashMap<String, Any> {
        val fullName = playerNameOverride.ifBlank { user.displayName ?: "Player" }
        val username = fullName.split(" ").firstOrNull() ?: "Player"

        return hashMapOf(
            "uid" to user.uid,
            "email" to (user.email ?: ""),
            "username" to username,
            "fullName" to fullName,
            "photoUrl" to photoUrlOverride.ifBlank { user.photoUrl?.toString() ?: "" },
            "provider" to provider,
            "createdAt" to System.currentTimeMillis(),
            "lastLoginAt" to System.currentTimeMillis(),
            "isBanned" to false,
            "level" to 1,
            "xp" to 0,
            "xpToNextLevel" to 1000,
            "coins" to 500,
            "gems" to 10,
            "hints" to 3,
            "skips" to 2,
            "undos" to 2,
            "stats" to hashMapOf(
                "totalGames" to 0,
                "wins" to 0,
                "losses" to 0,
                "correctAnswers" to 0,
                "wrongAnswers" to 0,
                "bestStreak" to 0,
                "currentStreak" to 0
            ),
            "ranking" to hashMapOf(
                "globalRank" to 0,
                "rating" to 1000,
                "league" to "bronze"
            ),
            "inventory" to hashMapOf(
                "skins" to listOf<String>(),
                "badges" to listOf<String>(),
                "titles" to listOf<String>()
            ),
            "multiplayer" to hashMapOf(
                "currentRoomId" to null,
                "isInMatch" to false,
                "winsOnline" to 0,
                "lossesOnline" to 0
            ),
            "settings" to hashMapOf(
                "sound" to true,
                "music" to true,
                "vibration" to true,
                "language" to "en"
            ),
            "security" to hashMapOf(
                "lastCurrencySync" to 0,
                "deviceId" to ""
            )
        )
    }
}
