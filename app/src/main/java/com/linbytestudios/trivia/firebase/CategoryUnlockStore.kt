package com.linbytestudios.trivia.firebase

import android.content.Context

/**
 * Durable, per-account backup of unlocked categories.
 *
 * The Play Games cloud save is the source of truth, but a category the player has
 * paid for must never disappear because a snapshot was read back stale or a commit
 * is still in flight. Every unlock is written here first; whenever cloud data is
 * loaded it is unioned with this set (and the merged result is written back to the
 * cloud), so unlocks only ever grow.
 */
class CategoryUnlockStore(context: Context) {
    private val prefs = context.applicationContext
        .getSharedPreferences("category_unlocks", Context.MODE_PRIVATE)

    private fun key(accountId: String) = "unlocked_$accountId"

    @Synchronized
    fun get(accountId: String): Set<String> {
        if (accountId.isBlank()) return emptySet()
        // getStringSet's result must not be modified; always copy.
        return prefs.getStringSet(key(accountId), emptySet())?.toSet().orEmpty()
    }

    @Synchronized
    fun add(accountId: String, categories: Collection<String>) {
        if (accountId.isBlank() || categories.isEmpty()) return
        val current = get(accountId)
        val merged = current + categories.filter { it.isNotBlank() }
        if (merged != current) prefs.edit().putStringSet(key(accountId), merged).apply()
    }
}
