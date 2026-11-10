package com.linbytestudios.trivia.firebase

import android.content.Context
import android.database.sqlite.SQLiteDatabase
import android.util.Log

/** Durable local ledger for reward claims, stored beside the cached quiz tables. */
class RewardClaimStore(context: Context) {
    data class Claim(
        val accountId: String,
        val key: String,
        val kind: String,
        val itemId: String,
        val coins: Int,
        val gems: Int,
        val claimedAt: Long,
        val cycleStartAt: Long
    )

    private val db: SQLiteDatabase = SQLiteDatabase.openDatabase(
        context.filesDir.resolve("quiz_cache.sqlite").absolutePath,
        null,
        SQLiteDatabase.OPEN_READWRITE or SQLiteDatabase.CREATE_IF_NECESSARY
    )

    @Synchronized
    fun claims(accountId: String): List<Claim> {
        if (accountId.isBlank()) return emptyList()
        val result = mutableListOf<Claim>()
        db.rawQuery(
            "SELECT claim_key,kind,item_id,coins,gems,claimed_at_ms,cycle_start_at_ms FROM reward_claims WHERE account_id=?",
            arrayOf(accountId)
        ).use { cursor ->
            while (cursor.moveToNext()) result += Claim(
                accountId, cursor.getString(0), cursor.getString(1), cursor.getString(2),
                cursor.getInt(3), cursor.getInt(4), cursor.getLong(5), cursor.getLong(6)
            )
        }
        return result
    }

    @Synchronized
    fun contains(accountId: String, key: String): Boolean {
        if (accountId.isBlank()) return false
        db.rawQuery(
            "SELECT 1 FROM reward_claims WHERE account_id=? AND claim_key=? LIMIT 1",
            arrayOf(accountId, key)
        ).use { return it.moveToFirst() }
    }

    /** Returns true only when this call created the local claim record. */
    @Synchronized
    fun record(claim: Claim): Boolean {
        if (claim.accountId.isBlank() || claim.key.isBlank()) return false
        val statement = db.compileStatement("""INSERT OR IGNORE INTO reward_claims
            (account_id,claim_key,kind,item_id,coins,gems,claimed_at_ms,cycle_start_at_ms)
            VALUES(?,?,?,?,?,?,?,?)""".trimIndent())
        statement.bindString(1, claim.accountId)
        statement.bindString(2, claim.key)
        statement.bindString(3, claim.kind)
        statement.bindString(4, claim.itemId)
        statement.bindLong(5, claim.coins.toLong())
        statement.bindLong(6, claim.gems.toLong())
        statement.bindLong(7, claim.claimedAt)
        statement.bindLong(8, claim.cycleStartAt)
        return try { statement.executeInsert() != -1L }
        catch (error: Exception) {
            Log.e(TAG, "Could not store reward claim in SQLite", error)
            false
        } finally { statement.close() }
    }

    @Synchronized
    fun mergeCloudClaims(accountId: String, claims: Collection<Claim>) {
        claims.filter { it.accountId == accountId }.forEach(::record)
    }

    companion object {
        const val DAILY = "daily"
        const val ACHIEVEMENT = "achievement"
        private const val TAG = "RewardClaimStore"
    }
}
