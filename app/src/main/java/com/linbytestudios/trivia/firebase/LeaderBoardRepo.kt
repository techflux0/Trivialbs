package com.linbytestudios.trivia.firebase

import android.util.Log
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.Query
import java.util.concurrent.atomic.AtomicBoolean

/**
 * PHASE 5 – Leaderboard System
 *
 * Fetches real user data from the Firebase "Players" collection,
 * orders by a composite score, and pushes results to C++ via JNI.
 *
 * Data flow:
 *   Activity startup (or explicit refresh) → fetchLeaderboard()
 *     → Firebase query → build ranked list → nativeSetLeaderboard()
 *     → C++ LeaderboardManager stores entries → LeaderboardScene renders them
 */
class LeaderboardRepository {

    companion object {
        private const val TAG = "LeaderboardRepo"
        private const val COLLECTION = "Players"
        private const val MAX_ENTRIES = 50

        init { System.loadLibrary("LinByte") }

        /**
         * JNI: push one leaderboard entry into C++.
         * Called once per player in rank order.
         * @param rank       1-based rank position
         * @param uid        Firebase UID
         * @param username   display name
         * @param score      composite score (wins * 100 + correctAnswers)
         * @param level      player level
         * @param wins       total wins
         * @param losses     total losses
         * @param totalGames total games played
         */
        @JvmStatic
        external fun nativeAddLeaderboardEntry(
            rank: Int, uid: String, username: String,
            score: Int, level: Int, wins: Int, losses: Int, totalGames: Int,
            photoUrl: String
        )

        /** JNI: called after all entries have been pushed to trigger UI refresh. */
        @JvmStatic
        external fun nativeLeaderboardLoadComplete()

        /** JNI: called when fetch fails. */
        @JvmStatic
        external fun nativeLeaderboardLoadFailed(error: String)

        /** JNI: clear existing entries before a fresh fetch. */
        @JvmStatic
        external fun nativeClearLeaderboard()
    }

    private val db = FirebaseFirestore.getInstance()
    private val fetchInFlight = AtomicBoolean(false)
    private val hasLoadedSuccessfully = AtomicBoolean(false)

    /** Start loading during app startup; this is safe before native scene initialization. */
    fun prefetchLeaderboard() {
        if (hasLoadedSuccessfully.get()) return
        startFetchIfIdle()
    }

    /**
     * Fetch top [MAX_ENTRIES] players ordered by wins (descending), then correctAnswers.
     * Composite score = wins * 100 + correctAnswers (calculated client-side after fetch).
     */
    fun fetchLeaderboard() {
        startFetchIfIdle()
    }

    private fun startFetchIfIdle() {
        if (!fetchInFlight.compareAndSet(false, true)) {
            Log.d(TAG, "Leaderboard fetch already in progress; skipping duplicate request")
            return
        }

        Log.d(TAG, "Fetching leaderboard from Firebase…")

        db.collection(COLLECTION)
            .orderBy("stats.wins", Query.Direction.DESCENDING)
            .limit(MAX_ENTRIES.toLong())
            .get()
            .addOnSuccessListener { snapshot ->
                nativeClearLeaderboard()

                val entries = snapshot.documents.mapNotNull { doc ->
                    try {
                        val uid      = doc.id
                        val username = doc.getString("username")
                            ?: doc.getString("displayName")
                            ?: "Player"
                        val level    = (doc.getLong("level") ?: 1L).toInt()

                        val stats    = doc.get("stats") as? Map<*, *>
                        val wins     = (stats?.get("wins") as? Long ?: 0L).toInt()
                        val losses   = (stats?.get("losses") as? Long ?: 0L).toInt()
                        val correct  = (stats?.get("correctAnswers") as? Long ?: 0L).toInt()
                        val total    = (stats?.get("totalGames") as? Long ?: 0L).toInt()
                        val score    = wins * 100 + correct
                        val photoUrl = doc.getString("photoUrl") ?: ""

                        LeaderboardEntry(uid, username, score, level, wins, losses, total, photoUrl)
                    } catch (e: Exception) {
                        Log.w(TAG, "Skipping malformed player doc ${doc.id}: ${e.message}")
                        null
                    }
                }.sortedByDescending { it.score }

                entries.forEachIndexed { idx, entry ->
                    nativeAddLeaderboardEntry(
                        idx + 1,
                        entry.uid,
                        entry.username,
                        entry.score,
                        entry.level,
                        entry.wins,
                        entry.losses,
                        entry.totalGames,
                        entry.photoUrl
                    )
                }

                nativeLeaderboardLoadComplete()
                Log.d(TAG, "Leaderboard: pushed ${entries.size} entries to native")
                hasLoadedSuccessfully.set(true)
                fetchInFlight.set(false)
            }
            .addOnFailureListener { e ->
                Log.e(TAG, "Leaderboard fetch failed: ${e.message}")
                nativeLeaderboardLoadFailed(e.message ?: "Unknown error")
                fetchInFlight.set(false)
            }
    }

    private data class LeaderboardEntry(
        val uid: String,
        val username: String,
        val score: Int,
        val level: Int,
        val wins: Int,
        val losses: Int,
        val totalGames: Int,
        val photoUrl: String
    )
}
