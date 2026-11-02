package com.linbytestudios.trivia.firebase

import android.app.Activity
import android.util.Log
import com.android.billingclient.api.AcknowledgePurchaseParams
import com.android.billingclient.api.BillingClient
import com.android.billingclient.api.BillingClientStateListener
import com.android.billingclient.api.BillingFlowParams
import com.android.billingclient.api.BillingResult
import com.android.billingclient.api.ConsumeParams
import com.android.billingclient.api.PendingPurchasesParams
import com.android.billingclient.api.ProductDetails
import com.android.billingclient.api.Purchase
import com.android.billingclient.api.QueryProductDetailsParams
import com.android.billingclient.api.QueryPurchasesParams
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.FieldValue
import com.google.firebase.firestore.FirebaseFirestore
import java.util.UUID

/**
 * Google Play Billing wrapper.
 *
 *  • Real in-app purchases for gem packs (consumable) and the starter pack (one-time).
 *  • EVERY purchase attempt is cached in Firestore under Players/{uid}/purchases.
 *  • Rewards are granted ONLY after Play confirms the purchase (state == PURCHASED),
 *    inside a Firestore transaction that is idempotent on the purchase token, so a
 *    reward can never be granted twice.
 *
 *  C++ calls launchPurchase(productId) via JNI; results & localized prices flow back
 *  to C++ through the native* callbacks below.
 *
 *  NOTE: For production you should additionally verify the purchase signature on a
 *  trusted server before granting. This implementation trusts the on-device Play
 *  result, which is the common client-only baseline.
 *
 *  Targets Google Play Billing Library 9.1.0.
 */
class BillingManager(
    private val activity: Activity,
    private val auth: FirebaseAuth = FirebaseAuth.getInstance()
) {

    companion object {
        private const val TAG = "BillingManager"

        // ── Product IDs (create these in Google Play Console) ──────────────────
        const val GEMS_TIER1  = "gems_tier1"   // $0.99  -> 100 gems
        const val GEMS_TIER2  = "gems_tier2"   // $2.99  -> 350 gems
        const val GEMS_TIER3  = "gems_tier3"   // $4.99  -> 700 gems
        const val GEMS_TIER4  = "gems_tier4"   // $9.99  -> 1500 gems
        const val STARTER     = "starter_pack" // $9.99  -> bundle (one-time)

        val CONSUMABLES = listOf(GEMS_TIER1, GEMS_TIER2, GEMS_TIER3, GEMS_TIER4)
        val ONE_TIME    = listOf(STARTER)
        val ALL_PRODUCTS = CONSUMABLES + ONE_TIME

        // gems granted per consumable product
        private val GEM_REWARD = mapOf(
            GEMS_TIER1 to 100,
            GEMS_TIER2 to 350,
            GEMS_TIER3 to 700,
            GEMS_TIER4 to 1500
        )

        // Starter pack contents
        private const val STARTER_GEMS = 150
        private const val STARTER_COINS = 5000
        private const val STARTER_HINTS = 20
        private val STARTER_CATEGORIES = listOf("celebrities", "science", "geography", "music", "sports")

        init { System.loadLibrary("LinByte") }

        /** Push a localized price string ("$0.99") for a product to C++. */
        @JvmStatic external fun nativeOnBillingPrice(productId: String, price: String)

        /** Tell C++ whether the one-time starter pack is already owned (hide its button). */
        @JvmStatic external fun nativeOnStarterOwned(owned: Boolean)

        /** Ask C++ to play the coin/gem fly-in animation after a successful grant. */
        @JvmStatic external fun nativeOnPurchaseRewardFx(coins: Int, gems: Int)
    }

    private val db = FirebaseFirestore.getInstance()
    private val productDetails = HashMap<String, ProductDetails>()
    private val pendingAttempts = HashMap<String, String>()   // productId -> attemptId

    private val client: BillingClient = BillingClient.newBuilder(activity)
        .setListener { result, purchases -> onPurchasesUpdated(result, purchases) }
        .enablePendingPurchases(
            PendingPurchasesParams.newBuilder().enableOneTimeProducts().build()
        )
        // PBL 9.1.0: let the library re-establish the service connection itself
        // whenever an API call is made while disconnected, instead of us manually
        // calling startConnection() from onBillingServiceDisconnected().
        .enableAutoServiceReconnection()
        .build()

    fun start() {
        client.startConnection(object : BillingClientStateListener {
            override fun onBillingSetupFinished(result: BillingResult) {
                if (result.responseCode == BillingClient.BillingResponseCode.OK) {
                    Log.d(TAG, "Billing connected")
                    queryProducts()
                    queryOwnedPurchases()
                } else {
                    Log.e(TAG, "Billing setup failed: ${result.debugMessage}")
                }
            }
            override fun onBillingServiceDisconnected() {
                // No-op: enableAutoServiceReconnection() handles reconnecting for us.
                // Kept for state-awareness/logging only.
                Log.w(TAG, "Billing disconnected; auto-reconnect will handle it")
            }
        })
    }

    fun end() {
        try { client.endConnection() } catch (_: Exception) {}
    }

    private fun ensureConnected(then: () -> Unit) {
        if (client.isReady) { then(); return }
        client.startConnection(object : BillingClientStateListener {
            override fun onBillingSetupFinished(result: BillingResult) {
                if (result.responseCode == BillingClient.BillingResponseCode.OK) then()
                else Log.e(TAG, "Reconnect failed: ${result.debugMessage}")
            }
            override fun onBillingServiceDisconnected() {}
        })
    }

    // ── Product details / prices ──────────────────────────────────────────────
    private fun queryProducts() {
        val products = ALL_PRODUCTS.map { id ->
            QueryProductDetailsParams.Product.newBuilder()
                .setProductId(id)
                .setProductType(BillingClient.ProductType.INAPP)
                .build()
        }
        val params = QueryProductDetailsParams.newBuilder()
            .setProductList(products)
            .build()
        // PBL 9.1.0: onProductDetailsResponse now hands back a QueryProductDetailsResult
        // (productDetailsList + unfetchedProductList) instead of a raw List<ProductDetails>.
        client.queryProductDetailsAsync(params) { result, queryProductDetailsResult ->
            if (result.responseCode != BillingClient.BillingResponseCode.OK) {
                Log.e(TAG, "queryProductDetails failed: ${result.debugMessage}")
                return@queryProductDetailsAsync
            }
            val unfetched = queryProductDetailsResult.unfetchedProductList
            if (unfetched.isNotEmpty()) {
                Log.w(TAG, "Products not fetched (check Play Console config): " +
                        unfetched.joinToString { "${it.productId} (status=${it.statusCode})" })
            }
            for (pd in queryProductDetailsResult.productDetailsList) {
                productDetails[pd.productId] = pd
                val price = pd.oneTimePurchaseOfferDetails?.formattedPrice ?: ""
                if (price.isNotEmpty()) {
                    activity.runOnUiThread { nativeOnBillingPrice(pd.productId, price) }
                }
            }
        }
    }

    // ── Launch a purchase (called from C++ via JNI) ───────────────────────────
    fun launchPurchase(productId: String) {
        if (auth.currentUser == null) {
            Log.w(TAG, "launchPurchase while not logged in")
            return
        }
        ensureConnected {
            val pd = productDetails[productId]
            if (pd == null) {
                Log.e(TAG, "No product details for $productId; re-querying")
                queryProducts()
                return@ensureConnected
            }
            logAttempt(productId, "pending")

            val params = BillingFlowParams.newBuilder()
                .setProductDetailsParamsList(
                    listOf(
                        BillingFlowParams.ProductDetailsParams.newBuilder()
                            .setProductDetails(pd)
                            .build()
                    )
                )
                .build()
            activity.runOnUiThread {
                val r = client.launchBillingFlow(activity, params)
                if (r.responseCode != BillingClient.BillingResponseCode.OK) {
                    // PBL 9.1.0: the BillingResult from launchBillingFlow() can carry a
                    // sub-response code (e.g. insufficient funds) for a more specific reason.
                    val subCode = r.onPurchasesUpdatedSubResponseCode
                    Log.e(TAG, "launchBillingFlow failed: ${r.debugMessage} (subCode=$subCode)")
                    markAttempt(productId, "failed_launch_${r.responseCode}_$subCode")
                }
            }
        }
    }

    private fun queryOwnedPurchases() {
        val params = QueryPurchasesParams.newBuilder()
            .setProductType(BillingClient.ProductType.INAPP)
            .build()
        client.queryPurchasesAsync(params) { result, purchases ->
            if (result.responseCode != BillingClient.BillingResponseCode.OK) return@queryPurchasesAsync
            var starterOwned = false
            for (p in purchases) {
                if (p.products.contains(STARTER) &&
                    p.purchaseState == Purchase.PurchaseState.PURCHASED) {
                    starterOwned = true
                }
                // Reconcile anything not yet processed (e.g. app killed mid-flow).
                handlePurchase(p)
            }
            activity.runOnUiThread { nativeOnStarterOwned(starterOwned) }
        }
    }

    // ── Purchase result handling ──────────────────────────────────────────────
    private fun onPurchasesUpdated(result: BillingResult, purchases: List<Purchase>?) {
        when (result.responseCode) {
            BillingClient.BillingResponseCode.OK -> {
                purchases?.forEach { handlePurchase(it) }
            }
            BillingClient.BillingResponseCode.USER_CANCELED -> {
                Log.d(TAG, "Purchase cancelled by user")
                markAllPending("cancelled")
            }
            else -> {
                // PBL 9.1.0: surface the sub-response code (insufficient funds, user
                // ineligible, etc.) when Play provides one, for better diagnostics.
                val subCode = result.onPurchasesUpdatedSubResponseCode
                Log.e(TAG, "Purchase failed: ${result.debugMessage} (subCode=$subCode)")
                markAllPending("failed_${result.responseCode}_$subCode")
            }
        }
    }

    private fun handlePurchase(purchase: Purchase) {
        if (purchase.purchaseState != Purchase.PurchaseState.PURCHASED) {
            if (purchase.purchaseState == Purchase.PurchaseState.PENDING)
                markAllPending("pending_payment")
            return
        }
        val uid = auth.currentUser?.uid ?: return
        val productId = purchase.products.firstOrNull() ?: return
        val token = purchase.purchaseToken

        // Idempotent grant keyed on the purchase token.
        val purchaseRef = db.collection("Players").document(uid)
            .collection("purchases").document(token)
        val playerRef = db.collection("Players").document(uid)

        db.runTransaction { tx ->
            val pSnap = tx.get(purchaseRef)
            if (pSnap.getBoolean("granted") == true) return@runTransaction false  // already granted

            val update = mutableMapOf<String, Any>()
            var coins = 0
            var gems = 0
            when (productId) {
                STARTER -> {
                    coins = STARTER_COINS
                    gems = STARTER_GEMS
                    update["coins"] = FieldValue.increment(STARTER_COINS.toLong())
                    update["gems"] = FieldValue.increment(STARTER_GEMS.toLong())
                    update["hints"] = FieldValue.increment(STARTER_HINTS.toLong())
                    update["unlockedCategories"] =
                        FieldValue.arrayUnion(*STARTER_CATEGORIES.toTypedArray())
                }
                else -> {
                    gems = GEM_REWARD[productId] ?: 0
                    if (gems > 0) update["gems"] = FieldValue.increment(gems.toLong())
                }
            }
            if (update.isNotEmpty()) tx.set(playerRef, update, com.google.firebase.firestore.SetOptions.merge())

            tx.set(purchaseRef, mapOf(
                "productId" to productId,
                "orderId" to (purchase.orderId ?: ""),
                "status" to "purchased",
                "granted" to true,
                "coins" to coins,
                "gems" to gems,
                "purchaseTime" to purchase.purchaseTime,
                "grantedAt" to FieldValue.serverTimestamp()
            ), com.google.firebase.firestore.SetOptions.merge())

            intArrayOf(coins, gems)
        }.addOnSuccessListener { res ->
            // Consume gems (repeatable) / acknowledge starter (one-time).
            finalizeWithPlay(purchase, productId)
            markAttempt(productId, "purchased")
            if (res is IntArray) {
                val coins = res[0]; val gems = res[1]
                // Re-read balances so C++ shows the new totals in realtime.
                playerRef.get().addOnSuccessListener { snap ->
                    val newCoins = (snap.getLong("coins") ?: 0L).toInt()
                    val newGems = (snap.getLong("gems") ?: 0L).toInt()
                    activity.runOnUiThread {
                        CurrencyManager.nativeOnCurrencyUpdated(0, newCoins)
                        CurrencyManager.nativeOnCurrencyUpdated(1, newGems)
                        val unlocked = (snap.get("unlockedCategories") as? List<*>)
                            ?.mapNotNull { it as? String } ?: emptyList()
                        CurrencyManager.nativeOnCategoryUnlocksUpdated(
                            (unlocked + "technology").distinct().joinToString(",")
                        )
                        if (productId == STARTER) nativeOnStarterOwned(true)
                        nativeOnPurchaseRewardFx(coins, gems)
                    }
                }
            } else {
                // Already granted previously — still make sure Play is finalized.
            }
        }.addOnFailureListener { e ->
            Log.e(TAG, "Grant transaction failed: ${e.message}")
            markAttempt(productId, "grant_failed")
        }
    }

    private fun finalizeWithPlay(purchase: Purchase, productId: String) {
        if (productId in CONSUMABLES) {
            val params = ConsumeParams.newBuilder()
                .setPurchaseToken(purchase.purchaseToken)
                .build()
            client.consumeAsync(params) { r, _ ->
                if (r.responseCode != BillingClient.BillingResponseCode.OK)
                    Log.e(TAG, "consume failed: ${r.debugMessage}")
            }
        } else if (!purchase.isAcknowledged) {
            val params = AcknowledgePurchaseParams.newBuilder()
                .setPurchaseToken(purchase.purchaseToken)
                .build()
            client.acknowledgePurchase(params) { r ->
                if (r.responseCode != BillingClient.BillingResponseCode.OK)
                    Log.e(TAG, "acknowledge failed: ${r.debugMessage}")
            }
        }
    }

    private fun logAttempt(productId: String, status: String) {
        val uid = auth.currentUser?.uid ?: return
        val attemptId = UUID.randomUUID().toString()
        pendingAttempts[productId] = attemptId
        db.collection("Players").document(uid)
            .collection("purchases").document(attemptId)
            .set(mapOf(
                "productId" to productId,
                "status" to status,
                "type" to "attempt",
                "createdAt" to FieldValue.serverTimestamp()
            ))
            .addOnFailureListener { Log.w(TAG, "logAttempt failed: ${it.message}") }
    }

    private fun markAttempt(productId: String, status: String) {
        val uid = auth.currentUser?.uid ?: return
        val attemptId = pendingAttempts.remove(productId) ?: return
        db.collection("Players").document(uid)
            .collection("purchases").document(attemptId)
            .update(mapOf("status" to status, "resolvedAt" to FieldValue.serverTimestamp()))
            .addOnFailureListener { Log.w(TAG, "markAttempt failed: ${it.message}") }
    }

    private fun markAllPending(status: String) {
        // We don't know which product the user backed out of, so resolve all.
        val ids = pendingAttempts.keys.toList()
        ids.forEach { markAttempt(it, status) }
    }
}