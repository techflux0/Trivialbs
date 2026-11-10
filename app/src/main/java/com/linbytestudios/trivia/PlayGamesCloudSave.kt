package com.linbytestudios.trivia

import android.app.Activity
import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.SnapshotsClient
import com.google.android.gms.games.snapshot.Snapshot
import com.google.android.gms.games.snapshot.SnapshotMetadataChange
import org.json.JSONObject

/** Cloud-backed player state. This class deliberately keeps no persistent local copy. */
class PlayGamesCloudSave(private val activity: Activity) {
    data class RewardClaim(
        val kind: String,
        val itemId: String,
        val coins: Int,
        val gems: Int,
        val claimedAt: Long,
        val cycleStartAt: Long = 0L
    )

    data class PlayerData(
        val coins: Int = 0,
        val gems: Int = 0,
        val hints: Int = 0,
        val level: Int = 1,
        val xp: Int = 0,
        val xpToNextLevel: Int = 1000,
        val wins: Int = 0,
        val losses: Int = 0,
        val correctAnswers: Int = 0,
        val wrongAnswers: Int = 0,
        val currentStreak: Int = 0,
        val bestStreak: Int = 0,
        val rating: Int = 0,
        val lifetimePoints: Long = 0L,
        val unlockedCategories: Set<String> = setOf("technology"),
        val claimedDailyRewards: Set<Int> = emptySet(),
        val dailyCycleStartAt: Long = 0L,
        val claimedAchievementRewards: Set<String> = emptySet(),
        val rewardClaims: Map<String, RewardClaim> = emptyMap(),
        val starterPackOwned: Boolean = false,
        val processedPurchaseTokens: Set<String> = emptySet()
    ) {
        fun toJson(): ByteArray = JSONObject().apply {
            put("version", 1)
            put("coins", coins.coerceAtLeast(0)); put("gems", gems.coerceAtLeast(0)); put("hints", hints.coerceAtLeast(0))
            put("level", level.coerceAtLeast(1)); put("xp", xp.coerceAtLeast(0))
            put("xpToNextLevel", xpToNextLevel.coerceAtLeast(100))
            put("wins", wins.coerceAtLeast(0)); put("losses", losses.coerceAtLeast(0))
            put("correctAnswers", correctAnswers.coerceAtLeast(0))
            put("wrongAnswers", wrongAnswers.coerceAtLeast(0))
            put("currentStreak", currentStreak.coerceAtLeast(0)); put("bestStreak", bestStreak.coerceAtLeast(0))
            put("rating", rating.coerceAtLeast(0))
            put("lifetimePoints", lifetimePoints.coerceAtLeast(0L))
            put("unlockedCategories", unlockedCategories.sorted())
            put("claimedDailyRewards", claimedDailyRewards.sorted())
            put("dailyCycleStartAt", dailyCycleStartAt.coerceAtLeast(0L))
            put("claimedAchievementRewards", claimedAchievementRewards.sorted())
            put("rewardClaims", JSONObject().apply {
                rewardClaims.toSortedMap().forEach { (key, claim) ->
                    put(key, JSONObject().apply {
                        put("kind", claim.kind); put("itemId", claim.itemId)
                        put("coins", claim.coins); put("gems", claim.gems)
                        put("claimedAt", claim.claimedAt); put("cycleStartAt", claim.cycleStartAt)
                    })
                }
            })
            put("starterPackOwned", starterPackOwned)
            put("processedPurchaseTokens", processedPurchaseTokens.sorted())
        }.toString().toByteArray(Charsets.UTF_8)

        companion object {
            fun fromJson(bytes: ByteArray): PlayerData {
                val json = JSONObject(String(bytes, Charsets.UTF_8))
                fun strings(key: String) = json.optJSONArray(key)?.let { array ->
                    (0 until array.length()).mapNotNull { array.optString(it).takeIf(String::isNotBlank) }.toSet()
                } ?: emptySet()
                fun ints(key: String) = json.optJSONArray(key)?.let { array ->
                    (0 until array.length()).map { array.optInt(it) }.toSet()
                } ?: emptySet()
                val rewardClaims = buildMap {
                    val claimsJson = json.optJSONObject("rewardClaims") ?: return@buildMap
                    val keys = claimsJson.keys()
                    while (keys.hasNext()) {
                        val key = keys.next()
                        val claim = claimsJson.optJSONObject(key) ?: continue
                        put(key, RewardClaim(
                            kind = claim.optString("kind"), itemId = claim.optString("itemId"),
                            coins = claim.optInt("coins").coerceAtLeast(0),
                            gems = claim.optInt("gems").coerceAtLeast(0),
                            claimedAt = claim.optLong("claimedAt").coerceAtLeast(0L),
                            cycleStartAt = claim.optLong("cycleStartAt").coerceAtLeast(0L)
                        ))
                    }
                }
                return PlayerData(
                    coins = json.optInt("coins"), gems = json.optInt("gems"), hints = json.optInt("hints"),
                    level = json.optInt("level", 1), xp = json.optInt("xp"),
                    xpToNextLevel = json.optInt("xpToNextLevel", 1000),
                    wins = json.optInt("wins"), losses = json.optInt("losses"),
                    correctAnswers = json.optInt("correctAnswers"), wrongAnswers = json.optInt("wrongAnswers"),
                    currentStreak = json.optInt("currentStreak"), bestStreak = json.optInt("bestStreak"),
                    rating = json.optInt("rating"),
                    lifetimePoints = json.optLong("lifetimePoints").coerceAtLeast(0L),
                    unlockedCategories = strings("unlockedCategories") + "technology",
                    claimedDailyRewards = ints("claimedDailyRewards"),
                    dailyCycleStartAt = json.optLong("dailyCycleStartAt"),
                    claimedAchievementRewards = strings("claimedAchievementRewards"),
                    rewardClaims = rewardClaims,
                    starterPackOwned = json.optBoolean("starterPackOwned"),
                    processedPurchaseTokens = strings("processedPurchaseTokens")
                )
            }
        }
    }

    fun load(onResult: (PlayerData?, String?) -> Unit) {
        val snapshots = PlayGames.getSnapshotsClient(activity)
        snapshots.open(SAVE_NAME, true, SnapshotsClient.RESOLUTION_POLICY_MOST_RECENTLY_MODIFIED)
            .addOnSuccessListener { result ->
                if (result.isConflict) {
                    resolveConflict(snapshots, result.conflict!!) { snapshot, error ->
                        if (snapshot == null) onResult(null, error)
                        else readAndClose(snapshots, snapshot, onResult)
                    }
                } else {
                    val snapshot = result.data
                    if (snapshot == null) onResult(null, "Play Games returned an empty cloud save")
                    else readAndClose(snapshots, snapshot, onResult)
                }
            }
            .addOnFailureListener { error ->
                Log.e(TAG, "Could not open Play Games cloud save", error)
                onResult(null, error.localizedMessage)
            }
    }

    fun save(data: PlayerData, onResult: (Boolean, String?) -> Unit = { _, _ -> }) {
        val snapshots = PlayGames.getSnapshotsClient(activity)
        snapshots.open(SAVE_NAME, true, SnapshotsClient.RESOLUTION_POLICY_MOST_RECENTLY_MODIFIED)
            .addOnSuccessListener { result ->
                if (result.isConflict) {
                    resolveConflict(snapshots, result.conflict!!) { snapshot, error ->
                        if (snapshot == null) onResult(false, error)
                        else writeAndClose(snapshots, snapshot, data, onResult)
                    }
                } else {
                    val snapshot = result.data
                    if (snapshot == null) onResult(false, "Play Games returned an empty cloud save")
                    else writeAndClose(snapshots, snapshot, data, onResult)
                }
            }
            .addOnFailureListener { error ->
                Log.e(TAG, "Could not open Play Games cloud save for writing", error)
                onResult(false, error.localizedMessage)
            }
    }

    private fun readAndClose(
        snapshots: SnapshotsClient,
        snapshot: Snapshot,
        onResult: (PlayerData?, String?) -> Unit
    ) {
        try {
            val contents = snapshot.snapshotContents
            val bytes = contents.readFully()
            snapshots.discardAndClose(snapshot).addOnCompleteListener {
                onResult(if (bytes.isEmpty()) PlayerData() else PlayerData.fromJson(bytes), null)
            }
        } catch (error: Exception) {
            snapshots.discardAndClose(snapshot)
            Log.e(TAG, "Could not decode Play Games cloud save", error)
            onResult(null, error.localizedMessage)
        }
    }

    private fun writeAndClose(
        snapshots: SnapshotsClient,
        snapshot: Snapshot,
        data: PlayerData,
        onResult: (Boolean, String?) -> Unit
    ) {
        try {
            snapshot.snapshotContents.writeBytes(data.toJson())
            val metadata = SnapshotMetadataChange.Builder()
                .setDescription("Trivia Pro player progress")
                .setProgressValue(data.rating.toLong())
                .build()
            snapshots.commitAndClose(snapshot, metadata)
                .addOnSuccessListener { onResult(true, null) }
                .addOnFailureListener { error ->
                    Log.e(TAG, "Could not commit Play Games cloud save", error)
                    onResult(false, error.localizedMessage)
                }
        } catch (error: Exception) {
            snapshots.discardAndClose(snapshot)
            Log.e(TAG, "Could not encode Play Games cloud save", error)
            onResult(false, error.localizedMessage)
        }
    }

    private fun resolveConflict(
        snapshots: SnapshotsClient,
        conflict: SnapshotsClient.SnapshotConflict?,
        onResult: (Snapshot?, String?) -> Unit
    ) {
        if (conflict == null) {
            onResult(null, "Play Games returned an empty save conflict")
            return
        }
        snapshots.resolveConflict(conflict.conflictId, conflict.snapshot)
            .addOnSuccessListener { result ->
                if (result.isConflict) onResult(null, "Cloud save conflict could not be resolved")
                else onResult(result.data, null)
            }
            .addOnFailureListener { error ->
                Log.e(TAG, "Could not resolve Play Games cloud save conflict", error)
                onResult(null, error.localizedMessage)
            }
    }

    private companion object {
        const val TAG = "PlayGamesCloudSave"
        const val SAVE_NAME = "trivia_pro_player_data"
    }
}
