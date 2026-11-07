package com.linbytestudios.trivia.firebase

import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.LeaderboardsClient
import com.google.android.gms.games.leaderboard.LeaderboardScore
import com.linbytestudios.trivia.R
import java.util.concurrent.atomic.AtomicBoolean

/** Loads public leaderboard rows directly from Play Games Services. */
class LeaderboardRepository(private val activity: android.app.Activity) {
    companion object {
        private const val TAG = "LeaderboardRepo"
        private const val PAGE_SIZE = 25 // PGS score pages accept at most 25 entries.
        private const val MAX_ENTRIES = 50
        private const val TIME_SPAN_ALL_TIME = 2
        private const val COLLECTION_PUBLIC = 0

        init { System.loadLibrary("LinByte") }

        @JvmStatic external fun nativeAddLeaderboardEntry(
            rank: Int, uid: String, username: String,
            score: Int, level: Int, wins: Int, losses: Int, totalGames: Int,
            photoUrl: String
        )
        @JvmStatic external fun nativeLeaderboardLoadComplete()
        @JvmStatic external fun nativeLeaderboardLoadFailed(error: String)
        @JvmStatic external fun nativeClearLeaderboard()
    }

    private data class Row(
        val rank: Int, val playerId: String, val name: String, val score: Int,
        val level: Int, val wins: Int, val totalGames: Int, val photoUrl: String
    )

    private val fetchInFlight = AtomicBoolean(false)
    private val hasLoadedSuccessfully = AtomicBoolean(false)
    private val refreshRequested = AtomicBoolean(false)
    @Volatile private var currentPlayerId = ""

    fun prefetchLeaderboard() {
        if (!hasLoadedSuccessfully.get()) startFetchIfIdle()
    }

    fun fetchLeaderboard() {
        hasLoadedSuccessfully.set(false)
        startFetchIfIdle()
    }

    private fun startFetchIfIdle() {
        if (!fetchInFlight.compareAndSet(false, true)) {
            refreshRequested.set(true)
            return
        }
        PlayGames.getGamesSignInClient(activity).isAuthenticated.addOnSuccessListener { auth ->
            if (!auth.isAuthenticated) {
                fail(IllegalStateException("Sign in to Play Games to view Top Players"))
                return@addOnSuccessListener
            }
            val id = activity.getString(R.string.pgs_leaderboard_points)
            if (id.isBlank()) {
                fail(IllegalStateException("The Top Players leaderboard ID is missing"))
                return@addOnSuccessListener
            }
            PlayGames.getPlayersClient(activity).currentPlayer
                .addOnSuccessListener { player ->
                    currentPlayerId = player.playerId.orEmpty()
                    loadScores(id)
                }
                .addOnFailureListener { error ->
                    Log.w(TAG, "Could not resolve current PGS player before loading scores", error)
                    currentPlayerId = ""
                    loadScores(id)
                }
        }.addOnFailureListener { error -> fail(error) }
    }

    private fun loadScores(id: String) {
        val client = PlayGames.getLeaderboardsClient(activity)
            client.loadTopScores(id, TIME_SPAN_ALL_TIME, COLLECTION_PUBLIC, PAGE_SIZE, true)
                .addOnSuccessListener { top ->
                    val rows = readRows(top)
                    client.loadPlayerCenteredScores(
                        id, TIME_SPAN_ALL_TIME, COLLECTION_PUBLIC, PAGE_SIZE, true
                    ).addOnSuccessListener { aroundPlayer ->
                        rows += readRows(aroundPlayer)
                        publish(rows, currentPlayerId)
                    }.addOnFailureListener { error ->
                        // Keep the public top list if the player-centered request is unavailable.
                        Log.w(TAG, "Could not load the player-centered PGS scores", error)
                        publish(rows, currentPlayerId)
                    }
                }
                .addOnFailureListener { error -> fail(error) }
    }

    private fun readRows(annotated: com.google.android.gms.games.AnnotatedData<LeaderboardsClient.LeaderboardScores>): MutableList<Row> {
        val page = annotated.get() ?: return mutableListOf()
        val scores = page.scores
        val rows = mutableListOf<Row>()
        val tagPattern = Regex("^l(\\d+)_w(\\d+)_g(\\d+)$")
        try {
            for (i in 0 until scores.count) {
                val score = scores.get(i)
                val tag = tagPattern.matchEntire(score.scoreTag.orEmpty())
                rows += Row(
                    rank = score.rank.toInt(),
                    playerId = score.scoreHolder?.playerId.orEmpty(),
                    name = score.scoreHolderDisplayName ?: "Player",
                    score = score.rawScore.coerceIn(0L, Int.MAX_VALUE.toLong()).toInt(),
                    level = tag?.groupValues?.get(1)?.toIntOrNull() ?: 1,
                    wins = tag?.groupValues?.get(2)?.toIntOrNull() ?: 0,
                    totalGames = tag?.groupValues?.get(3)?.toIntOrNull() ?: 0,
                    photoUrl = score.scoreHolderIconImageUri?.toString().orEmpty()
                )
            }
        } finally {
            scores.release()
        }
        return rows
    }

    private fun publish(rows: List<Row>, playerId: String) {
        val rankedRows = rows
            .distinctBy { if (it.playerId.isNotBlank()) it.playerId else "rank:${it.rank}" }
            .sortedBy { it.rank }
        val topRows = rankedRows.take(MAX_ENTRIES)
        val playerRow = rankedRows.firstOrNull { playerId.isNotBlank() && it.playerId == playerId }
        val visibleRows = if (playerRow != null && topRows.none { it.playerId == playerId }) {
            (rankedRows.filterNot { it.playerId == playerId }.take(MAX_ENTRIES - 1) + playerRow)
                .sortedBy { it.rank }
        } else topRows
        nativeClearLeaderboard()
        visibleRows.forEach { row ->
            nativeAddLeaderboardEntry(
                row.rank, row.playerId, row.name, row.score, row.level,
                row.wins, (row.totalGames - row.wins).coerceAtLeast(0),
                row.totalGames, row.photoUrl
            )
        }
        nativeLeaderboardLoadComplete()
        hasLoadedSuccessfully.set(true)
        finishFetch()
    }

    private fun fail(error: Exception) {
        Log.e(TAG, "Play Games leaderboard load failed", error)
        nativeLeaderboardLoadFailed(error.localizedMessage ?: "Could not load Top Players")
        finishFetch()
    }

    private fun finishFetch() {
        fetchInFlight.set(false)
        if (refreshRequested.getAndSet(false)) startFetchIfIdle()
    }
}
