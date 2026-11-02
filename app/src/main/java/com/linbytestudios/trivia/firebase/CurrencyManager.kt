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
    private val auth: FirebaseAuth = FirebaseAuth.getInstance()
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
    }

    private val db = FirebaseFirestore.getInstance()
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

    fun awardQuizProgress(correct: Int, total: Int, won: Boolean) {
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

    private data class CategoryUnlockResult(
        val unlocked: Set<String>,
        val coinsBalance: Int,
        val gemsBalance: Int
    )

    fun unlockCategory(categoryId: String, coins: Int, gems: Int) {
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
        if (auth.currentUser == null) {
            nativeOnDailyRewardsUpdated(0, 0, 0L)
            return
        }
        val state = normalizedDailyState(cycleStartAt, claimedDays)
        var mask = 0
        state.claimedDays.forEach { mask = mask or (1 shl (it - 1)) }
        nativeOnDailyRewardsUpdated(state.eligibleThrough, mask, state.secondsUntilNext)
        if (state.secondsUntilNext > 0L) onRewardReadyDelay(state.secondsUntilNext * 1000L)
    }

    private fun rewardForDay(day: Int): Pair<Int, Int> {
        return when (day) {
            7 -> 700 to 2
            else -> day * 100 to 0
        }
    }

}
