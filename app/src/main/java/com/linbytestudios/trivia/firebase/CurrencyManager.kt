package com.linbytestudios.trivia.firebase

import android.util.Log
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.FieldValue
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.ListenerRegistration
import com.google.firebase.firestore.Transaction
import android.os.Handler
import android.os.Looper
import kotlin.math.max
import kotlin.math.min
import com.linbytestudios.trivia.PlayGamesCloudSave

/**
 * PHASE 7 – Currency System
 *
 * Kotlin owns Firebase currency writes.  C++ calls JNI to request a spend;
 * Kotlin validates, writes to Firebase, then notifies C++ of the new balance.
 *
 * Data flow:
 *   C++ shop purchase → JNI nativeRequestSpend()
 *     → CurrencyManager validates against Firebase balance
 *     → On success: Firestore atomic decrement + nativeOnCurrencyUpdated()
 *     → On failure: nativeOnSpendFailed()
 *
 * Local balance:
 *   ProfileManager (C++) holds the last-known balance from Firebase auth.
 *   CurrencyManager keeps it in sync after each transaction.
 */
class CurrencyManager(
    private val onRewardReadyDelay: (Long) -> Unit = {},
    private val auth: FirebaseAuth = FirebaseAuth.getInstance(),
    private val onMatchProgressSaved: (PlayGamesCloudSave.PlayerData, Long) -> Unit = { _, _ -> },
    private val rewardClaimStore: RewardClaimStore? = null,
    private val categoryUnlockStore: CategoryUnlockStore? = null
) {

    companion object {
        private const val TAG = "CurrencyManager"
        private const val COLLECTION = "Players"
        private const val DAY_MS = 86_400_000L

        init { System.loadLibrary("LinByte") }

        /**
         * Called by C++ after a successful spend to update the native balance.
         * @param slot  0 = coins, 1 = gems
         * @param newBalance  new value after deduction
         */
        @JvmStatic external fun nativeOnCurrencyUpdated(slot: Int, newBalance: Int)

        /** Called by C++ when a spend fails (insufficient funds or network error). */
        @JvmStatic external fun nativeOnSpendFailed(slot: Int, reason: String)

        @JvmStatic external fun nativeOnDailyRewardsUpdated(
            eligibleThrough: Int,
            claimedMask: Int,
            secondsUntilNext: Long
        )

        @JvmStatic external fun nativeOnCategoryUnlocksUpdated(categoryCsv: String)

        /** Engagement blob from the cloud save. `authoritative` overrides unsaved local progress. */
        @JvmStatic external fun nativeOnEngagementLoaded(blob: String, authoritative: Boolean)

        /** Outcome of a requested unlock so the UI can confirm it or explain a failure. */
        @JvmStatic external fun nativeOnCategoryUnlockResult(categoryId: String, success: Boolean, reason: String)

        @JvmStatic external fun nativeOnPlayerProgressUpdated(
            level: Int, xp: Int, xpToNextLevel: Int, totalGames: Int,
            wins: Int, bestStreak: Int, rating: Int
        )

        @JvmStatic external fun nativeOnXpAwarded(
            xpAdded: Int, levelsGained: Int, level: Int, currentXp: Int, xpToNextLevel: Int
        )
    }

    private val db = FirebaseFirestore.getInstance()
    @Volatile private var cloudStore: PlayGamesCloudSave? = null
    @Volatile private var cloudData: PlayGamesCloudSave.PlayerData? = null
    private val cloudOnly = true

    private data class SaveWaiter(
        val revision: Long,
        val data: PlayGamesCloudSave.PlayerData,
        val callback: (PlayGamesCloudSave.PlayerData) -> Unit
    )
    private var cloudRevision = 0L
    private var savedRevision = 0L
    private var cloudSaveInFlight = false
    private var cloudSession = 0L
    @Volatile private var cloudAccountId = ""
    private val saveWaiters = mutableListOf<SaveWaiter>()
    private val saveRetryHandler = Handler(Looper.getMainLooper())

    @Synchronized
    fun useCloudSave(store: PlayGamesCloudSave, data: PlayGamesCloudSave.PlayerData, accountId: String) {
        cloudSession++
        cloudStore = store
        cloudAccountId = accountId
        cloudRevision = 0L
        savedRevision = 0L
        cloudSaveInFlight = false
        saveWaiters.clear()
        cloudData = data
        val merged = mergeRewardClaims(accountId, data)
        publishCloudData(merged)
        if (merged != data) updateCloud({ merged })
    }

    private fun mergeRewardClaims(
        accountId: String,
        data: PlayGamesCloudSave.PlayerData
    ): PlayGamesCloudSave.PlayerData {
        if (accountId.isBlank()) return data
        val localClaims = rewardClaimStore?.claims(accountId).orEmpty()
        val cloudClaims = data.rewardClaims.map { (key, claim) ->
            RewardClaimStore.Claim(accountId, key, claim.kind, claim.itemId,
                claim.coins, claim.gems, claim.claimedAt, claim.cycleStartAt)
        }.toMutableList()
        // Import legacy cloud claims into the ledger with an estimated historic
        // timestamp, preserving already-earned claims across this schema update.
        data.claimedDailyRewards.forEach { day ->
            val key = "daily:${data.dailyCycleStartAt}:$day"
            if (data.rewardClaims[key] == null) {
                val reward = rewardForDay(day)
                cloudClaims += RewardClaimStore.Claim(accountId, key, RewardClaimStore.DAILY,
                    day.toString(), reward.first, reward.second,
                    data.dailyCycleStartAt + (day - 1L) * DAY_MS, data.dailyCycleStartAt)
            }
        }
        data.claimedAchievementRewards.forEach { id ->
            val key = "achievement:$id"
            if (data.rewardClaims[key] == null) {
                cloudClaims += RewardClaimStore.Claim(accountId, key, RewardClaimStore.ACHIEVEMENT,
                    id, 10, 1, 0L, 0L)
            }
        }
        rewardClaimStore?.mergeCloudClaims(accountId, cloudClaims)
        val localByKey = localClaims.associateBy { it.key }
        val cloudByKey = cloudClaims.associateBy { it.key }
        val pendingLocalClaims = localByKey.values.filter { it.key !in cloudByKey }
        // A locally claimed reward may be the only record of the current cycle
        // when the last cloud save did not finish. Keep that cycle so the claim
        // is not made available again after the cloud snapshot is restored.
        val localDailyCycleStart = pendingLocalClaims
            .filter { it.kind == RewardClaimStore.DAILY }
            .maxOfOrNull { it.cycleStartAt }
            ?.takeIf { it > 0L } ?: 0L
        val dailyCycleStart = max(data.dailyCycleStartAt, localDailyCycleStart)
        val claimLedger = data.rewardClaims.toMutableMap()
        cloudClaims.forEach { claim ->
            claimLedger.putIfAbsent(claim.key, PlayGamesCloudSave.RewardClaim(
                claim.kind, claim.itemId, claim.coins, claim.gems,
                claim.claimedAt, claim.cycleStartAt))
        }
        pendingLocalClaims.forEach { claim ->
            claimLedger[claim.key] = PlayGamesCloudSave.RewardClaim(
                claim.kind, claim.itemId, claim.coins, claim.gems,
                claim.claimedAt, claim.cycleStartAt)
        }
        val baseDailyClaims = if (dailyCycleStart == data.dailyCycleStartAt) {
            data.claimedDailyRewards
        } else {
            emptySet()
        }
        val currentDailyClaims = (baseDailyClaims +
            (cloudClaims + pendingLocalClaims).filter {
                it.kind == RewardClaimStore.DAILY && it.cycleStartAt == dailyCycleStart
            }.mapNotNull { it.itemId.toIntOrNull() }).toSet()
        val allAchievementClaims = data.claimedAchievementRewards +
            (cloudClaims + pendingLocalClaims).filter { it.kind == RewardClaimStore.ACHIEVEMENT }
                .map { it.itemId }
        val merged = data.copy(
            coins = data.coins + pendingLocalClaims.sumOf { it.coins },
            gems = data.gems + pendingLocalClaims.sumOf { it.gems },
            dailyCycleStartAt = dailyCycleStart,
            claimedDailyRewards = currentDailyClaims,
            claimedAchievementRewards = allAchievementClaims,
            rewardClaims = claimLedger
        )
        return mergeLocalUnlocks(accountId, merged)
    }

    /**
     * Unlocks only ever grow: union the cloud copy with the local backup. Anything
     * missing from the cloud copy is healed back into it by the callers (they save
     * whenever the merged value differs from what was loaded).
     */
    private fun mergeLocalUnlocks(
        accountId: String,
        data: PlayGamesCloudSave.PlayerData
    ): PlayGamesCloudSave.PlayerData {
        val store = categoryUnlockStore ?: return data
        if (accountId.isBlank()) return data
        store.add(accountId, data.unlockedCategories)
        val union = data.unlockedCategories + store.get(accountId) + "technology"
        return if (union == data.unlockedCategories) data else data.copy(unlockedCategories = union)
    }

    val isCloudSaveReady: Boolean
        @Synchronized get() = cloudStore != null && cloudData != null

    @Synchronized
    fun clearCloudSave() {
        cloudSession++
        cloudData = null
        cloudStore = null
        cloudAccountId = ""
        cloudRevision = 0L
        savedRevision = 0L
        cloudSaveInFlight = false
        saveWaiters.clear()
        nativeOnCurrencyUpdated(0, 0)
        nativeOnCurrencyUpdated(1, 0)
        nativeOnCategoryUnlocksUpdated("technology")
        nativeOnPlayerProgressUpdated(1, 0, 1000, 0, 0, 0, 0)
        nativeOnDailyRewardsUpdated(0, 0, 0L)
        nativeOnEngagementLoaded("", true)
    }

    private fun publishCloudData(data: PlayGamesCloudSave.PlayerData) {
        nativeOnCurrencyUpdated(0, data.coins)
        nativeOnCurrencyUpdated(1, data.gems)
        nativeOnCategoryUnlocksUpdated((data.unlockedCategories + "technology").distinct().joinToString(","))
        nativeOnPlayerProgressUpdated(data.level, data.xp, data.xpToNextLevel,
            data.wins + data.losses, data.wins, data.bestStreak, data.rating)
        pushDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
        nativeOnEngagementLoaded(data.engagement, false)
    }

    /** Persist engagement progress (goal progress, chest progress, streak). */
    fun saveEngagement(blob: String) {
        if (blob.length > 2048) return
        updateCloud({ data -> data.copy(engagement = blob) },
            onSaved = { data -> nativeOnEngagementLoaded(data.engagement, false) })
    }

    /**
     * Pay out a goal or chest reward. Currency and the engagement blob change in ONE
     * commit, and [key] makes it idempotent, so a reward can never be granted twice.
     */
    fun claimEngagementReward(key: String, coins: Int, gems: Int, blob: String) {
        if (key.isBlank() || blob.length > 2048) return
        if (coins !in 0..5000 || gems !in 0..20) return      // sanity caps
        updateCloudFromLatest({ data ->
            if (key in data.engagementClaims) data
            else data.copy(
                coins = data.coins + coins,
                gems = data.gems + gems,
                engagement = blob,
                engagementClaims = (data.engagementClaims + key).sortedDescending().take(80).toSet()
            )
        }, onSaved = { data ->
            nativeOnCurrencyUpdated(0, data.coins)
            nativeOnCurrencyUpdated(1, data.gems)
            nativeOnEngagementLoaded(data.engagement, true)
        }, onFailure = {
            refreshCloudSave { latest -> latest?.let { nativeOnEngagementLoaded(it.engagement, true) } }
        })
    }

    /** Re-read the PGS snapshot after resume so UI reflects another device's saves. */
    fun refreshCloudSave(onLoaded: (PlayGamesCloudSave.PlayerData?) -> Unit = {}) {
        val store: PlayGamesCloudSave
        val session: Long
        val accountId: String
        synchronized(this) {
            store = cloudStore ?: run { onLoaded(null); return }
            if (cloudSaveInFlight || cloudRevision != savedRevision) {
                handler.postDelayed({ refreshCloudSave(onLoaded) }, 250L)
                return
            }
            session = cloudSession
            accountId = cloudAccountId
        }
        store.load { latest, error ->
            if (latest == null) {
                Log.w(TAG, "Could not refresh PGS player data: $error")
                onLoaded(cloudData)
                return@load
            }
            val applied = synchronized(this) {
                if (session != cloudSession || store !== cloudStore ||
                    cloudSaveInFlight || cloudRevision != savedRevision) false
                else {
                    val merged = mergeRewardClaims(accountId, latest)
                    cloudData = merged
                    if (merged != latest) updateCloud({ merged })
                    publishCloudData(merged)
                    true
                }
            }
            if (applied) {
                onLoaded(cloudData)
            } else {
                refreshCloudSave(onLoaded)
            }
        }
    }

    /** Refresh first, then apply claims/unlocks to the newest persisted state. */
    private fun updateCloudFromLatest(
        transform: (PlayGamesCloudSave.PlayerData) -> PlayGamesCloudSave.PlayerData,
        onSaved: (PlayGamesCloudSave.PlayerData) -> Unit = {},
        onFailure: () -> Unit = {}
    ) {
        val store: PlayGamesCloudSave
        val session: Long
        val accountId: String
        synchronized(this) {
            store = cloudStore ?: run { onFailure(); return }
            if (cloudData == null) { onFailure(); return }
            if (cloudSaveInFlight || cloudRevision != savedRevision) {
                handler.postDelayed({ updateCloudFromLatest(transform, onSaved, onFailure) }, 250L)
                return
            }
            session = cloudSession
            accountId = cloudAccountId
        }
        store.load { latest, error ->
            if (latest == null) {
                Log.e(TAG, "Cloud state refresh failed; rejecting player-data change: $error")
                onFailure()
                return@load
            }
            val retry = synchronized(this) {
                if (session != cloudSession || store !== cloudStore) return@load
                if (cloudSaveInFlight || cloudRevision != savedRevision) true
                else {
                    cloudData = mergeRewardClaims(accountId, latest)
                    false
                }
            }
            if (retry) {
                handler.postDelayed({ updateCloudFromLatest(transform, onSaved, onFailure) }, 250L)
                return@load
            }
            val merged = cloudData ?: latest
            publishCloudData(merged)
            updateCloud(transform, onSaved, onFailure)
        }
    }

    @Synchronized
    private fun updateCloud(
        transform: (PlayGamesCloudSave.PlayerData) -> PlayGamesCloudSave.PlayerData,
        onSaved: (PlayGamesCloudSave.PlayerData) -> Unit = {},
        onFailure: () -> Unit = {}
    ) {
        if (cloudStore == null || cloudData == null) {
            Log.w(TAG, "Ignoring player-data update before the PGS cloud save is ready")
            return
        }
        val current = cloudData!!
        val updated = try { transform(current) } catch (error: Exception) {
            Log.w(TAG, "Rejected cloud player-data update", error)
            onFailure()
            return
        }
        if (updated == current) {
            onSaved(current)
            return
        }
        cloudData = updated
        cloudRevision++
        saveWaiters += SaveWaiter(cloudRevision, updated, onSaved)
        if (!cloudSaveInFlight) {
            cloudSaveInFlight = true
            persistLatestCloudSnapshot()
        }
    }

    /** Serialize snapshot commits so quick successive rewards cannot overwrite each other. */
    private fun persistLatestCloudSnapshot() {
        val store: PlayGamesCloudSave
        val data: PlayGamesCloudSave.PlayerData
        val revision: Long
        val session: Long
        synchronized(this) {
            store = cloudStore ?: run { cloudSaveInFlight = false; return }
            data = cloudData ?: run { cloudSaveInFlight = false; return }
            revision = cloudRevision
            session = cloudSession
        }
        store.save(data) { success, error ->
            val callbacks = mutableListOf<SaveWaiter>()
            var saveAgain = false
            synchronized(this) {
                if (session != cloudSession || store !== cloudStore) return@save
                if (success) {
                    savedRevision = max(savedRevision, revision)
                    val ready = saveWaiters.filter { it.revision <= savedRevision }
                    callbacks += ready
                    saveWaiters.removeAll(ready.toSet())
                    saveAgain = cloudRevision > savedRevision
                    cloudSaveInFlight = saveAgain
                } else {
                    Log.e(TAG, "Play Games cloud save update failed: $error")
                    cloudSaveInFlight = false
                }
            }
            callbacks.forEach { waiter -> waiter.callback(waiter.data) }
            if (saveAgain) {
                persistLatestCloudSnapshot()
            } else if (!success) {
                saveRetryHandler.postDelayed({
                    val shouldRetry = synchronized(this) {
                        if (cloudStore != null && cloudData != null && !cloudSaveInFlight &&
                            savedRevision < cloudRevision) {
                            cloudSaveInFlight = true
                            true
                        } else false
                    }
                    if (shouldRetry) persistLatestCloudSnapshot()
                }, 3_000L)
            }
        }
    }
    private val handler = Handler(Looper.getMainLooper())
    private var dailyListener: ListenerRegistration? = null
    private var lastCycleStartAt = 0L
    private var lastClaimedDays: Set<Int> = emptySet()

    private val ticker = object : Runnable {
        override fun run() {
            pushDailyState(lastCycleStartAt, lastClaimedDays)
            handler.postDelayed(this, 1_000L)
        }
    }

    init {
        auth.addAuthStateListener { startDailyRewardSync() }
        handler.post(ticker)
        startDailyRewardSync()
    }

    /** Spend coins atomically in Firebase. Returns immediately; result via JNI callback. */
    fun spendCoins(amount: Int) = spend(0, "coins", amount)

    /** Spend gems atomically in Firebase. */
    fun spendGems(amount: Int)  = spend(1, "gems",  amount)

    /** Award coins (e.g. from correct answers). */
    fun awardCoins(amount: Int) = award(0, "coins", amount)

    /** Award gems. */
    fun awardGems(amount: Int)  = award(1, "gems",  amount)

    /** Applies a backend-verified Play purchase once, then commits the state to PGS cloud. */
    fun grantVerifiedPurchase(productId: String, purchaseToken: String) {
        if (purchaseToken.isBlank() || cloudStore == null) return
        val gemGrant = when (productId) {
            BillingManager.GEMS_TIER1 -> 100
            BillingManager.GEMS_TIER2 -> 350
            BillingManager.GEMS_TIER3 -> 700
            BillingManager.GEMS_TIER4 -> 1500
            BillingManager.STARTER -> 150
            else -> 0
        }
        if (gemGrant == 0) return
        updateCloudFromLatest(transform = { data ->
            if (purchaseToken in data.processedPurchaseTokens) data
            else if (productId == BillingManager.STARTER) {
                categoryUnlockStore?.add(cloudAccountId,
                    setOf("celebrities", "science", "geography", "music", "sports"))
                data.copy(
                coins = data.coins + 5000, gems = data.gems + 150,
                hints = data.hints + 20, starterPackOwned = true,
                unlockedCategories = data.unlockedCategories + setOf("celebrities", "science", "geography", "music", "sports"),
                processedPurchaseTokens = data.processedPurchaseTokens + purchaseToken)
            }
            else data.copy(gems = data.gems + gemGrant,
                processedPurchaseTokens = data.processedPurchaseTokens + purchaseToken)
        }, onSaved = { data ->
            nativeOnCurrencyUpdated(0, data.coins); nativeOnCurrencyUpdated(1, data.gems)
            nativeOnCategoryUnlocksUpdated((data.unlockedCategories + "technology").distinct().joinToString(","))
        })
    }

    fun awardQuizProgress(correct: Int, total: Int, won: Boolean, matchScore: Int = 0) {
        if (cloudOnly) {
            val safeTotal = total.coerceIn(1, 5)
            val safeCorrect = correct.coerceIn(0, safeTotal)
            val xpGain = safeTotal * 10 + safeCorrect * 20 + if (won) 75 else 0
            var previousLifetimePoints = 0L
            var previousLevel = 1
            updateCloudFromLatest(transform = { data ->
                previousLifetimePoints = data.lifetimePoints
                previousLevel = data.level
                var level = data.level.coerceAtLeast(1)
                var xp = data.xp + xpGain
                var xpToNext = data.xpToNextLevel.coerceAtLeast(100)
                while (xp >= xpToNext) { xp -= xpToNext; level++; xpToNext += 250 }
                val streak = if (won) data.currentStreak + 1 else 0
                data.copy(level = level, xp = xp, xpToNextLevel = xpToNext,
                    lifetimePoints = data.lifetimePoints + matchScore.coerceAtLeast(0),
                    wins = data.wins + if (won) 1 else 0,
                    losses = data.losses + if (won) 0 else 1,
                    correctAnswers = data.correctAnswers + safeCorrect,
                    wrongAnswers = data.wrongAnswers + safeTotal - safeCorrect,
                    currentStreak = streak, bestStreak = max(data.bestStreak, streak),
                    rating = data.rating + safeCorrect * 8 + if (won) 25 else 0)
            }, onSaved = { data ->
                nativeOnPlayerProgressUpdated(
                    data.level, data.xp, data.xpToNextLevel,
                    data.wins + data.losses, data.wins, data.bestStreak, data.rating
                )
                nativeOnXpAwarded(
                    xpGain, (data.level - previousLevel).coerceAtLeast(0),
                    data.level, data.xp, data.xpToNextLevel
                )
                if (matchScore > 0) onMatchProgressSaved(data, previousLifetimePoints)
            })
            return
        }
        val uid = auth.currentUser?.uid ?: return
        val safeTotal = total.coerceIn(1, 5)
        val safeCorrect = correct.coerceIn(0, safeTotal)
        val wrong = safeTotal - safeCorrect
        val accuracyBonus = safeCorrect * 20
        val participationXp = safeTotal * 10
        val winXp = if (won) 75 else 0
        val xpGain = participationXp + accuracyBonus + winXp
        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx ->
            val snap = tx.get(docRef)
            var level = (snap.getLong("level") ?: 1L).toInt().coerceAtLeast(1)
            var xp = (snap.getLong("xp") ?: 0L).toInt() + xpGain
            var xpToNext = (snap.getLong("xpToNextLevel") ?: 1000L).toInt().coerceAtLeast(100)
            while (xp >= xpToNext) {
                xp -= xpToNext
                level += 1
                xpToNext += 250
            }
            val currentStreak = (snap.getLong("stats.currentStreak") ?: 0L).toInt()
            val newStreak = if (won) currentStreak + 1 else 0
            val bestStreak = max((snap.getLong("stats.bestStreak") ?: 0L).toInt(), newStreak)
            tx.update(docRef, mapOf(
                "level" to level,
                "xp" to xp,
                "xpToNextLevel" to xpToNext,
                "stats.totalGames" to FieldValue.increment(1),
                "stats.wins" to FieldValue.increment(if (won) 1 else 0),
                "stats.losses" to FieldValue.increment(if (won) 0 else 1),
                "stats.correctAnswers" to FieldValue.increment(safeCorrect.toLong()),
                "stats.wrongAnswers" to FieldValue.increment(wrong.toLong()),
                "stats.currentStreak" to newStreak,
                "stats.bestStreak" to bestStreak,
                "ranking.rating" to FieldValue.increment((safeCorrect * 8 + if (won) 25 else 0).toLong())
            ))
        }.addOnFailureListener { Log.e(TAG, "Progress update failed: ${it.message}") }
    }

    fun claimDailyReward(day: Int) {
        if (day !in 1..7) return
        if (cloudOnly) {
            if (cloudData == null) return
            var newlyGranted = false
            updateCloudFromLatest(transform = { data ->
                val state = normalizedDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
                val cycleStart = state.cycleStartAt
                val key = "daily:$cycleStart:$day"
                if (day > state.eligibleThrough || day in state.claimedDays) return@updateCloudFromLatest data
                if (rewardClaimStore?.contains(cloudAccountId, key) == true) {
                    return@updateCloudFromLatest data.copy(
                        dailyCycleStartAt = cycleStart,
                        claimedDailyRewards = state.claimedDays + day
                    )
                }
                val reward = rewardForDay(day)
                val claim = RewardClaimStore.Claim(cloudAccountId, key,
                    RewardClaimStore.DAILY, day.toString(), reward.first, reward.second,
                    System.currentTimeMillis(), cycleStart)
                if (rewardClaimStore?.record(claim) == false) return@updateCloudFromLatest data
                newlyGranted = true
                data.copy(coins = data.coins + reward.first,
                    gems = data.gems + reward.second,
                    dailyCycleStartAt = cycleStart,
                    claimedDailyRewards = state.claimedDays + day,
                    rewardClaims = data.rewardClaims + (key to PlayGamesCloudSave.RewardClaim(
                        RewardClaimStore.DAILY, day.toString(), reward.first, reward.second,
                        claim.claimedAt, cycleStart)))
            }, onSaved = { data ->
                if (newlyGranted) {
                    nativeOnCurrencyUpdated(0, data.coins)
                    nativeOnCurrencyUpdated(1, data.gems)
                }
                pushDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
            }, onFailure = { applyOfflineDailyClaims(setOf(day)) })
            return
        }
        val uid = auth.currentUser?.uid ?: return
        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx ->
            val snap = tx.get(docRef)
            val state = normalizedDailyState(
                snap.getLong("dailyRewards.cycleStartAt") ?: 0L,
                (snap.get("dailyRewards.claimedDays") as? List<*>)?.mapNotNull { (it as? Number)?.toInt() }?.toSet() ?: emptySet()
            )
            if (day > state.eligibleThrough || state.claimedDays.contains(day)) return@runTransaction state
            val reward = rewardForDay(day)
            tx.update(docRef, mapOf(
                "coins" to FieldValue.increment(reward.first.toLong()),
                "gems" to FieldValue.increment(reward.second.toLong()),
                "dailyRewards.cycleStartAt" to state.cycleStartAt,
                "dailyRewards.lastClaimAt" to System.currentTimeMillis(),
                "dailyRewards.claimedDays" to (state.claimedDays + day).sorted()
            ))
            state.copy(claimedDays = state.claimedDays + day)
        }.addOnSuccessListener { pushDailyState(it.cycleStartAt, it.claimedDays) }
            .addOnFailureListener { Log.e(TAG, "Daily claim failed: ${it.message}") }
    }

    fun claimAllDailyRewards() {
        if (cloudOnly) {
            if (cloudData == null) return
            var newlyGranted = false
            updateCloudFromLatest(transform = { data ->
                val state = normalizedDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
                val cycleStart = state.cycleStartAt
                val claimable = (1..state.eligibleThrough).filter { day ->
                    day !in state.claimedDays &&
                        rewardClaimStore?.contains(cloudAccountId, "daily:$cycleStart:$day") != true
                }
                if (claimable.isEmpty()) return@updateCloudFromLatest data
                val coins = claimable.sumOf { rewardForDay(it).first }
                val gems = claimable.sumOf { rewardForDay(it).second }
                val now = System.currentTimeMillis()
                val newRecords = claimable.map { day ->
                    val reward = rewardForDay(day)
                    val key = "daily:$cycleStart:$day"
                    RewardClaimStore.Claim(cloudAccountId, key, RewardClaimStore.DAILY,
                        day.toString(), reward.first, reward.second, now, cycleStart)
                }
                val recorded = newRecords.map { rewardClaimStore?.record(it) ?: true }
                val acceptedRecords = newRecords.zip(recorded).filter { it.second }.map { it.first }
                if (acceptedRecords.isEmpty()) return@updateCloudFromLatest data
                newlyGranted = true
                val acceptedCoins = acceptedRecords.sumOf { it.coins }
                val acceptedGems = acceptedRecords.sumOf { it.gems }
                val acceptedDays = acceptedRecords.mapNotNull { it.itemId.toIntOrNull() }.toSet()
                data.copy(coins = data.coins + acceptedCoins, gems = data.gems + acceptedGems,
                    dailyCycleStartAt = cycleStart,
                    claimedDailyRewards = state.claimedDays + acceptedDays,
                    rewardClaims = data.rewardClaims + acceptedRecords.associate { claim ->
                        claim.key to PlayGamesCloudSave.RewardClaim(claim.kind, claim.itemId,
                            claim.coins, claim.gems, claim.claimedAt, claim.cycleStartAt)
                    })
            }, onSaved = { data ->
                if (newlyGranted) {
                    nativeOnCurrencyUpdated(0, data.coins)
                    nativeOnCurrencyUpdated(1, data.gems)
                }
                pushDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
            }, onFailure = { applyOfflineDailyClaims(null) })
            return
        }
        val uid = auth.currentUser?.uid ?: return
        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx ->
            val snap = tx.get(docRef)
            val state = normalizedDailyState(
                snap.getLong("dailyRewards.cycleStartAt") ?: 0L,
                (snap.get("dailyRewards.claimedDays") as? List<*>)?.mapNotNull { (it as? Number)?.toInt() }?.toSet() ?: emptySet()
            )
            val claimable = (1..state.eligibleThrough).filter { !state.claimedDays.contains(it) }
            if (claimable.isEmpty()) return@runTransaction state
            val coins = claimable.sumOf { rewardForDay(it).first }
            val gems = claimable.sumOf { rewardForDay(it).second }
            tx.update(docRef, mapOf(
                "coins" to FieldValue.increment(coins.toLong()),
                "gems" to FieldValue.increment(gems.toLong()),
                "dailyRewards.cycleStartAt" to state.cycleStartAt,
                "dailyRewards.lastClaimAt" to System.currentTimeMillis(),
                "dailyRewards.claimedDays" to (state.claimedDays + claimable).sorted()
            ))
            state.copy(claimedDays = state.claimedDays + claimable)
        }.addOnSuccessListener { pushDailyState(it.cycleStartAt, it.claimedDays) }
            .addOnFailureListener { Log.e(TAG, "Claim all failed: ${it.message}") }
    }

    fun loadAchievementRewardClaims(onLoaded: (Set<String>) -> Unit) {
        if (cloudOnly) {
            refreshCloudSave { latest ->
                val accountId = cloudAccountId
                val localClaims = rewardClaimStore?.claims(accountId).orEmpty()
                    .filter { it.kind == RewardClaimStore.ACHIEVEMENT }
                    .map { it.itemId }.toSet()
                onLoaded((latest?.claimedAchievementRewards
                    ?: cloudData?.claimedAchievementRewards
                    ?: emptySet()) + localClaims)
            }
            return
        }
        val uid = auth.currentUser?.uid ?: run {
            onLoaded(emptySet())
            return
        }
        db.collection(COLLECTION).document(uid).get()
            .addOnSuccessListener { snap ->
                onLoaded((snap.get("claimedAchievementRewards") as? List<*>)
                    ?.mapNotNull { it as? String }?.toSet() ?: emptySet())
            }
            .addOnFailureListener { error ->
                Log.e(TAG, "Could not load achievement reward claims", error)
                onLoaded(emptySet())
            }
    }

    fun loadLifetimePoints(onLoaded: (Long) -> Unit) {
        onLoaded(cloudData?.lifetimePoints ?: 0L)
    }

    fun claimAchievementReward(
        achievementId: String,
        requiredLifetimePoints: Long,
        onResult: (claimed: Boolean, newlyGranted: Boolean) -> Unit
    ) {
        if (cloudOnly) {
            if (cloudData == null) { onResult(false, false); return }
            if (achievementId.isBlank()) { onResult(false, false); return }
            var newlyGranted = false
            updateCloudFromLatest(transform = { data ->
                if (data.lifetimePoints < requiredLifetimePoints) {
                    throw IllegalStateException("achievement_not_reached")
                }
                if (achievementId in data.claimedAchievementRewards) return@updateCloudFromLatest data
                val claimKey = "achievement:$achievementId"
                if (rewardClaimStore?.contains(cloudAccountId, claimKey) == true) {
                    return@updateCloudFromLatest data.copy(
                        claimedAchievementRewards = data.claimedAchievementRewards + achievementId)
                }
                val claim = RewardClaimStore.Claim(cloudAccountId, claimKey,
                    RewardClaimStore.ACHIEVEMENT, achievementId, 10, 1,
                    System.currentTimeMillis(), 0L)
                if (rewardClaimStore?.record(claim) == false) return@updateCloudFromLatest data
                newlyGranted = true
                data.copy(coins = data.coins + 10, gems = data.gems + 1,
                    claimedAchievementRewards = data.claimedAchievementRewards + achievementId,
                    rewardClaims = data.rewardClaims + (claimKey to PlayGamesCloudSave.RewardClaim(
                        RewardClaimStore.ACHIEVEMENT, achievementId, 10, 1,
                        claim.claimedAt)))
            }, onSaved = { data ->
                if (newlyGranted) {
                    nativeOnCurrencyUpdated(0, data.coins)
                    nativeOnCurrencyUpdated(1, data.gems)
                }
                onResult(true, newlyGranted)
            }, onFailure = {
                val granted = applyOfflineAchievementClaim(achievementId, requiredLifetimePoints)
                onResult(granted, granted)
            })
            return
        }
        val uid = auth.currentUser?.uid ?: run {
            onResult(false, false)
            return
        }
        if (achievementId.isBlank()) {
            onResult(false, false)
            return
        }
        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx ->
            val snap = tx.get(docRef)
            val claimed = (snap.get("claimedAchievementRewards") as? List<*>)
                ?.mapNotNull { it as? String }?.toSet() ?: emptySet()
            if (achievementId in claimed) return@runTransaction false
            val coins = (snap.getLong("coins") ?: 0L).toInt() + 10
            val gems = (snap.getLong("gems") ?: 0L).toInt() + 1
            tx.update(docRef, mapOf(
                "coins" to coins,
                "gems" to gems,
                "claimedAchievementRewards" to FieldValue.arrayUnion(achievementId)
            ))
            true
        }.addOnSuccessListener { newlyGranted ->
            if (newlyGranted) {
                db.collection(COLLECTION).document(uid).get()
                    .addOnSuccessListener { snap ->
                        nativeOnCurrencyUpdated(0, (snap.getLong("coins") ?: 0L).toInt())
                        nativeOnCurrencyUpdated(1, (snap.getLong("gems") ?: 0L).toInt())
                        onResult(true, true)
                    }
                    .addOnFailureListener { error ->
                        Log.e(TAG, "Reward granted, but balances could not be refreshed", error)
                        onResult(true, true)
                    }
            } else {
                onResult(true, false)
            }
        }.addOnFailureListener { error ->
            Log.e(TAG, "Achievement reward claim failed", error)
            onResult(false, false)
        }
    }

    /** Persist reward claims locally when PGS cannot be reached; the save queue uploads them later. */
    private fun applyOfflineDailyClaims(requestedDays: Set<Int>?) {
        synchronized(this) {
            val accountId = cloudAccountId
            val current = cloudData ?: return
            if (accountId.isBlank()) return
            val state = normalizedDailyState(current.dailyCycleStartAt, current.claimedDailyRewards)
            val days = requestedDays ?: (1..state.eligibleThrough).toSet()
            val now = System.currentTimeMillis()
            val accepted = days.filter { day ->
                day in 1..state.eligibleThrough && day !in state.claimedDays &&
                    rewardClaimStore?.record(RewardClaimStore.Claim(
                        accountId, "daily:${state.cycleStartAt}:$day", RewardClaimStore.DAILY,
                        day.toString(), rewardForDay(day).first, rewardForDay(day).second,
                        now, state.cycleStartAt
                    )) != false
            }
            if (accepted.isEmpty()) return
            val newClaims = accepted.associate { day ->
                val reward = rewardForDay(day)
                val key = "daily:${state.cycleStartAt}:$day"
                key to PlayGamesCloudSave.RewardClaim(
                    RewardClaimStore.DAILY, day.toString(), reward.first, reward.second,
                    now, state.cycleStartAt)
            }
            val updated = current.copy(
                coins = current.coins + accepted.sumOf { rewardForDay(it).first },
                gems = current.gems + accepted.sumOf { rewardForDay(it).second },
                dailyCycleStartAt = state.cycleStartAt,
                claimedDailyRewards = state.claimedDays + accepted,
                rewardClaims = current.rewardClaims + newClaims
            )
            updateCloud({ updated })
            publishCloudData(updated)
        }
    }

    private fun applyOfflineAchievementClaim(achievementId: String, requiredPoints: Long): Boolean {
        synchronized(this) {
            val accountId = cloudAccountId
            val current = cloudData ?: return false
            if (accountId.isBlank() || current.lifetimePoints < requiredPoints) return false
            if (achievementId in current.claimedAchievementRewards) return true
            val key = "achievement:$achievementId"
            if (rewardClaimStore?.contains(accountId, key) == true) return true
            val now = System.currentTimeMillis()
            val claim = RewardClaimStore.Claim(accountId, key, RewardClaimStore.ACHIEVEMENT,
                achievementId, 10, 1, now, 0L)
            if (rewardClaimStore?.record(claim) == false) return false
            val updated = current.copy(
                coins = current.coins + 10,
                gems = current.gems + 1,
                claimedAchievementRewards = current.claimedAchievementRewards + achievementId,
                rewardClaims = current.rewardClaims + (key to PlayGamesCloudSave.RewardClaim(
                    RewardClaimStore.ACHIEVEMENT, achievementId, 10, 1, now))
            )
            updateCloud({ updated })
            publishCloudData(updated)
            return true
        }
    }

    private data class CategoryUnlockResult(
        val unlocked: Set<String>,
        val coinsBalance: Int,
        val gemsBalance: Int
    )

    /** Import category unlocks written to the legacy Firebase player document. */
    fun importLegacyCategoryUnlocks(firebaseUid: String, onComplete: (PlayGamesCloudSave.PlayerData) -> Unit) {
        val current = synchronized(this) { cloudData }
        if (firebaseUid.isBlank() || current == null) {
            onComplete(current ?: PlayGamesCloudSave.PlayerData())
            return
        }

        db.collection(COLLECTION).document(firebaseUid).get()
            .addOnSuccessListener { snapshot ->
                val legacyUnlocks = (snapshot.get("unlockedCategories") as? List<*>)
                    ?.mapNotNull { it as? String }
                    ?.filter { it.isNotBlank() }
                    ?.toSet()
                    .orEmpty()
                updateCloud(
                    transform = { data ->
                        val merged = data.unlockedCategories + legacyUnlocks + "technology"
                        if (merged == data.unlockedCategories) data
                        else data.copy(unlockedCategories = merged)
                    },
                    onSaved = { data ->
                        publishCloudData(data)
                        onComplete(data)
                    },
                    onFailure = { onComplete(cloudData ?: current) }
                )
            }
            .addOnFailureListener { error ->
                Log.w(TAG, "Could not import legacy category unlocks", error)
                onComplete(cloudData ?: current)
            }
    }

    fun unlockCategory(categoryId: String, coins: Int, gems: Int) {
        if (cloudOnly) {
            if (categoryId.isBlank()) return
            if (cloudData == null) {
                // Used to return silently, leaving the player with no feedback at all.
                nativeOnCategoryUnlockResult(categoryId, false, "cloud_save_unavailable")
                return
            }
            updateCloudFromLatest({ data ->
                if (categoryId in data.unlockedCategories || categoryId == "technology") data
                else if (data.coins < coins || data.gems < gems) {
                    // Throwing makes updateCloud report failure; returning `data` used to
                    // be reported as a successful unlock.
                    throw IllegalStateException("insufficient_currency")
                } else {
                    val unlocked = data.unlockedCategories + categoryId
                    // Back it up locally BEFORE the cloud commit, and show it right away;
                    // the Play Games commit can take a second or fail and be retried.
                    categoryUnlockStore?.add(cloudAccountId, setOf(categoryId))
                    nativeOnCategoryUnlocksUpdated((unlocked + "technology").distinct().joinToString(","))
                    data.copy(coins = data.coins - coins, gems = data.gems - gems,
                        unlockedCategories = unlocked)
                }
            }, onSaved = { data ->
                nativeOnCategoryUnlocksUpdated((data.unlockedCategories + "technology").distinct().joinToString(","))
                nativeOnCurrencyUpdated(0, data.coins); nativeOnCurrencyUpdated(1, data.gems)
                nativeOnCategoryUnlockResult(categoryId, categoryId in data.unlockedCategories, "")
            }, onFailure = {
                nativeOnCategoryUnlockResult(categoryId, false, "unlock_failed")
                refreshCloudSave()
            })
            return
        }
        val uid = auth.currentUser?.uid ?: return
        if (categoryId.isBlank()) return
        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx ->
            val snap = tx.get(docRef)
            val unlocked = (snap.get("unlockedCategories") as? List<*>)
                ?.mapNotNull { it as? String }
                ?.toSet()
                ?: emptySet()
            val currentCoins = (snap.getLong("coins") ?: 0L).toInt()
            val currentGems = (snap.getLong("gems") ?: 0L).toInt()
            if (categoryId in unlocked || categoryId == "technology") {
                return@runTransaction CategoryUnlockResult(unlocked + categoryId, currentCoins, currentGems)
            }
            if (currentCoins < coins || currentGems < gems) throw IllegalStateException("insufficient_currency")
            val update = mutableMapOf<String, Any>(
                "unlockedCategories" to FieldValue.arrayUnion(categoryId)
            )
            if (coins > 0) update["coins"] = FieldValue.increment(-coins.toLong())
            if (gems > 0) update["gems"] = FieldValue.increment(-gems.toLong())
            tx.update(docRef, update)
            CategoryUnlockResult(unlocked + categoryId, currentCoins - coins, currentGems - gems)
        }.addOnSuccessListener {
            nativeOnCategoryUnlocksUpdated((it.unlocked + "technology").distinct().joinToString(","))
            nativeOnCurrencyUpdated(0, it.coinsBalance)
            nativeOnCurrencyUpdated(1, it.gemsBalance)
        }
            .addOnFailureListener { Log.e(TAG, "Category unlock failed: ${it.message}") }
    }

    private fun spend(slot: Int, field: String, amount: Int) {
        if (cloudOnly) {
            if (amount <= 0) { nativeOnSpendFailed(slot, "invalid_amount"); return }
            if (cloudData == null) { nativeOnSpendFailed(slot, "cloud_save_unavailable"); return }
            updateCloudFromLatest(transform = { data ->
                val balance = if (slot == 0) data.coins else data.gems
                if (balance < amount) throw IllegalStateException("insufficient_$field")
                if (slot == 0) data.copy(coins = balance - amount) else data.copy(gems = balance - amount)
            }, onSaved = { data ->
                nativeOnCurrencyUpdated(slot, if (slot == 0) data.coins else data.gems)
            }, onFailure = {
                nativeOnSpendFailed(slot, "cloud_sync_failed")
            })
            return
        }
        val uid = auth.currentUser?.uid ?: run {
            Log.w(TAG, "spend() called while not logged in")
            nativeOnSpendFailed(slot, "not_logged_in")
            return
        }
        if (amount <= 0) {
            nativeOnSpendFailed(slot, "invalid_amount")
            return
        }

        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx: Transaction ->
            val snap = tx.get(docRef)
            val current = (snap.getLong(field) ?: 0L).toInt()
            if (current < amount) {
                throw IllegalStateException("insufficient_$field")
            }
            val newBalance = current - amount
            tx.update(docRef, field, newBalance)
            newBalance
        }.addOnSuccessListener { newBalance ->
            nativeOnCurrencyUpdated(slot, newBalance)
            Log.d(TAG, "Spent $amount $field; new balance: $newBalance")
        }.addOnFailureListener { e ->
            val reason = e.message ?: "firestore_error"
            Log.e(TAG, "Spend failed: $reason")
            nativeOnSpendFailed(slot, reason)
        }
    }

    private fun award(slot: Int, field: String, amount: Int) {
        if (cloudOnly) {
            if (amount <= 0) return
            updateCloudFromLatest(transform = { data -> if (slot == 0) data.copy(coins = data.coins + amount)
                else data.copy(gems = data.gems + amount) }, onSaved = { data ->
                nativeOnCurrencyUpdated(slot, if (slot == 0) data.coins else data.gems)
            })
            return
        }
        val uid = auth.currentUser?.uid ?: return
        if (amount <= 0) return

        val docRef = db.collection(COLLECTION).document(uid)
        db.runTransaction { tx ->
            val snap = tx.get(docRef)
            val current = (snap.getLong(field) ?: 0L).toInt()
            val newBalance = current + amount
            tx.update(docRef, field, newBalance)
            newBalance
        }.addOnSuccessListener { newBalance ->
            nativeOnCurrencyUpdated(slot, newBalance)
            Log.d(TAG, "Awarded $amount $field; new balance: $newBalance")
        }.addOnFailureListener { e ->
            Log.e(TAG, "Award failed: ${e.message}")
        }
    }

    private fun startDailyRewardSync() {
        if (cloudOnly) {
            val data = cloudData
            if (data == null) nativeOnDailyRewardsUpdated(0, 0, 0L)
            else pushDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
            return
        }
        dailyListener?.remove()
        val uid = auth.currentUser?.uid ?: run {
            lastCycleStartAt = 0L
            lastClaimedDays = emptySet()
            nativeOnDailyRewardsUpdated(0, 0, 0L)
            return
        }
        val docRef = db.collection(COLLECTION).document(uid)
        dailyListener = docRef.addSnapshotListener { snap, error ->
            if (error != null || snap == null || !snap.exists()) return@addSnapshotListener
            val cycleStart = snap.getLong("dailyRewards.cycleStartAt") ?: 0L
            val claimed = (snap.get("dailyRewards.claimedDays") as? List<*>)
                ?.mapNotNull { (it as? Number)?.toInt() }
                ?.filter { it in 1..7 }
                ?.toSet()
                ?: emptySet()
            val state = normalizedDailyState(cycleStart, claimed)
            lastCycleStartAt = state.cycleStartAt
            lastClaimedDays = state.claimedDays
            pushDailyState(state.cycleStartAt, state.claimedDays)
            val unlocked = (snap.get("unlockedCategories") as? List<*>)
                ?.mapNotNull { it as? String }
                ?: emptyList()
            nativeOnCategoryUnlocksUpdated((unlocked + "technology").distinct().joinToString(","))
            if (cycleStart == 0L || state.claimedDays.size == 7 && state.eligibleThrough == 1) {
                docRef.set(mapOf("dailyRewards" to mapOf(
                    "cycleStartAt" to state.cycleStartAt,
                    "claimedDays" to state.claimedDays.sorted(),
                    "lastClaimAt" to 0L
                )), com.google.firebase.firestore.SetOptions.merge())
            }
        }
    }

    private data class DailyState(
        val cycleStartAt: Long,
        val claimedDays: Set<Int>,
        val eligibleThrough: Int,
        val secondsUntilNext: Long
    )

    private fun normalizedDailyState(rawCycleStartAt: Long, rawClaimedDays: Set<Int>): DailyState {
        val now = System.currentTimeMillis()
        var cycleStart = if (rawCycleStartAt > 0L) rawCycleStartAt else now
        var claimed = rawClaimedDays.filter { it in 1..7 }.toSet()
        var elapsedDays = max(0L, (now - cycleStart) / DAY_MS).toInt()
        var eligible = min(7, elapsedDays + 1)
        if (claimed.size >= 7 && elapsedDays >= 7) {
            cycleStart = now
            claimed = emptySet()
            elapsedDays = 0
            eligible = 1
        }
        val nextAt = cycleStart + min(6, elapsedDays + 1) * DAY_MS
        val seconds = if (eligible >= 7) 0L else max(0L, (nextAt - now) / 1000L)
        return DailyState(cycleStart, claimed, eligible, seconds)
    }

    private fun pushDailyState(cycleStartAt: Long, claimedDays: Set<Int>) {
        val current = cloudData
        if (current == null) {
            nativeOnDailyRewardsUpdated(0, 0, 0L)
            return
        }

        // In PGS mode the cloud save is authoritative. The one-second ticker
        // must not feed the legacy Firestore-only in-memory fields back into
        // the UI, or a previously claimed reward appears claimable again.
        val effectiveCycleStart = if (cloudOnly) current.dailyCycleStartAt else cycleStartAt
        val effectiveClaimedDays = if (cloudOnly) current.claimedDailyRewards else claimedDays
        val state = normalizedDailyState(effectiveCycleStart, effectiveClaimedDays)
        var mask = 0
        state.claimedDays.forEach { mask = mask or (1 shl (it - 1)) }
        nativeOnDailyRewardsUpdated(state.eligibleThrough, mask, state.secondsUntilNext)
        if (state.secondsUntilNext > 0L) onRewardReadyDelay(state.secondsUntilNext * 1000L)

        if (cloudOnly) {
            lastCycleStartAt = state.cycleStartAt
            lastClaimedDays = state.claimedDays
            if (state.cycleStartAt != current.dailyCycleStartAt ||
                state.claimedDays != current.claimedDailyRewards) {
                updateCloud(transform = { data ->
                    // Recheck against the latest queued state before normalizing
                    // so a claim arriving in the same frame is never overwritten.
                    val latest = normalizedDailyState(data.dailyCycleStartAt, data.claimedDailyRewards)
                    if (latest.cycleStartAt == data.dailyCycleStartAt &&
                        latest.claimedDays == data.claimedDailyRewards) data
                    else data.copy(
                        dailyCycleStartAt = latest.cycleStartAt,
                        claimedDailyRewards = latest.claimedDays
                    )
                })
            }
        }
    }

    private fun rewardForDay(day: Int): Pair<Int, Int> {
        return when (day) {
            7 -> 700 to 2
            else -> day * 100 to 0
        }
    }

}
