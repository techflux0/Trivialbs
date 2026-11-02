package com.linbytestudios.trivia

import android.content.Context
import android.net.ConnectivityManager
import android.net.NetworkCapabilities

/**
 * Thin connectivity check used by the native splash gate. Called from C++ via
 * JNI (see jni/Network.cpp) as isOnline():Z.
 */
class NetworkMonitor(context: Context) {

    private val connectivityManager =
        context.applicationContext.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager

    /** True when the active network has validated internet access. */
    fun isOnline(): Boolean {
        return try {
            val network = connectivityManager.activeNetwork ?: return false
            val caps = connectivityManager.getNetworkCapabilities(network) ?: return false
            caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET) &&
                caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_VALIDATED)
        } catch (e: Exception) {
            android.util.Log.w("NetworkMonitor", "isOnline check failed: ${e.message}")
            false
        }
    }
}
