package com.linbytestudios.trivia.firebase

import android.util.Log
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.auth.FirebaseAuthRecentLoginRequiredException
import com.google.firebase.auth.FirebaseAuthUserCollisionException
import com.google.firebase.auth.FirebaseUser
import com.google.firebase.auth.PlayGamesAuthProvider
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.SetOptions
import com.google.gson.Gson

class FirebaseAuthManager {

    private val tag = "FirebaseAuth"
    private val firebaseAuth = FirebaseAuth.getInstance()
    private val db = FirebaseFirestore.getInstance()
    private val gson = Gson()

    interface AuthCallback {
        fun onSuccess(userJson: String)
        fun onFailure(errorMessage: String)
    }

    private var callback: AuthCallback? = null

    fun setCallback(callback: AuthCallback) {
        this.callback = callback
    }

    /**
     * Exchanges a Play Games server auth code for Firebase authentication.
     * When linking an already signed-in legacy account, this preserves its
     * Firebase UID and existing Firestore profile.
     */
    fun authenticateWithPlayGames(
        serverAuthCode: String,
        playerName: String,
        playerAvatarUrl: String,
        linkCurrentFirebaseAccount: Boolean
    ) {
        if (serverAuthCode.isBlank()) {
            callback?.onFailure("Play Games did not return an authentication code")
            return
        }

        val credential = PlayGamesAuthProvider.getCredential(serverAuthCode)
        val currentUser = firebaseAuth.currentUser
        val isAlreadyLinked = currentUser?.providerData?.any {
            it.providerId == PlayGamesAuthProvider.PROVIDER_ID
        } == true

        if (currentUser != null && linkCurrentFirebaseAccount) {
            if (isAlreadyLinked) {
                createOrFetchProfile(currentUser, playerName, playerAvatarUrl)
                return
            }

            currentUser.linkWithCredential(credential)
                .addOnSuccessListener {
                    createOrFetchProfile(firebaseAuth.currentUser, playerName, playerAvatarUrl)
                }
                .addOnFailureListener { error ->
                    Log.e(tag, "Could not link Play Games to the current Firebase account", error)
                    val message = if (error is FirebaseAuthUserCollisionException) {
                        "This Play Games profile is already linked to another Trivia account. No account data was changed."
                    } else {
                        "Could not connect Play Games: ${error.message ?: "unknown error"}"
                    }
                    callback?.onFailure(message)
                }
            return
        }

        firebaseAuth.signInWithCredential(credential)
            .addOnSuccessListener {
                createOrFetchProfile(firebaseAuth.currentUser, playerName, playerAvatarUrl)
            }
            .addOnFailureListener { error ->
                Log.e(tag, "Play Games Firebase sign-in failed", error)
                val message = if (error is FirebaseAuthUserCollisionException) {
                    "This Play Games account matches an older Trivia sign-in. Sign in to that existing account first, then connect Play Games from your profile."
                } else {
                    "Firebase sign-in failed: ${error.message ?: "unknown error"}"
                }
                callback?.onFailure(message)
            }
    }

    private fun createOrFetchProfile(
        user: FirebaseUser?,
        playerName: String = "",
        playerAvatarUrl: String = ""
    ) {
        user ?: run {
            callback?.onFailure("No authenticated Firebase user")
            return
        }

        val docRef = db.collection("Players").document(user.uid)
        docRef.get()
            .addOnSuccessListener { document ->
                if (document.exists()) {
                    val data = document.data?.toMutableMap()
                    if (data == null) {
                        createNewProfile(user, playerName, playerAvatarUrl)
                        return@addOnSuccessListener
                    }

                    val existingName = data["fullName"] as? String ?: "Player"
                    val existingPhoto = data["photoUrl"] as? String ?: ""
                    val updates = mapOf(
                        "lastLoginAt" to System.currentTimeMillis(),
                        "email" to (user.email ?: data["email"] ?: ""),
                        "fullName" to playerName.ifBlank { user.displayName ?: existingName },
                        "photoUrl" to playerAvatarUrl.ifBlank {
                            user.photoUrl?.toString().orEmpty().ifBlank { existingPhoto }
                        },
                        "provider" to "play_games"
                    )
                    docRef.set(updates, SetOptions.merge())
                        .addOnSuccessListener {
                            data.putAll(updates)
                            callback?.onSuccess(gson.toJson(data))
                        }
                        .addOnFailureListener { error ->
                            callback?.onFailure("Profile update failed: ${error.message}")
                        }
                } else {
                    createNewProfile(user, playerName, playerAvatarUrl)
                }
            }
            .addOnFailureListener { error ->
                Log.e(tag, "Firestore profile read failed", error)
                callback?.onFailure("Could not load your player profile: ${error.message}")
            }
    }

    private fun createNewProfile(user: FirebaseUser, playerName: String, playerAvatarUrl: String) {
        val profile = PlayerProfileCreator(db).createProfile(
            user,
            playerNameOverride = playerName,
            photoUrlOverride = playerAvatarUrl,
            provider = "play_games"
        )
        db.collection("Players")
            .document(user.uid)
            .set(profile, SetOptions.merge())
            .addOnSuccessListener { callback?.onSuccess(gson.toJson(profile)) }
            .addOnFailureListener { error ->
                callback?.onFailure("Profile creation failed: ${error.message}")
            }
    }

    fun signOut() {
        // PGS v2 sign-in is a persistent platform identity; this signs out of
        // the Trivia/Firebase account without changing the device's PGS profile.
        firebaseAuth.signOut()
        callback?.onSuccess("{\"signedOut\": true}")
    }

    fun deleteAccount() {
        val user = firebaseAuth.currentUser ?: run {
            callback?.onFailure("No account to delete")
            return
        }
        val uid = user.uid
        db.collection("Players").document(uid).delete()
            .addOnCompleteListener { profileTask ->
                if (!profileTask.isSuccessful) {
                    Log.w(tag, "Failed to delete profile document", profileTask.exception)
                }
                user.delete().addOnCompleteListener { deleteTask ->
                    if (deleteTask.isSuccessful) {
                        callback?.onSuccess("{\"signedOut\": true}")
                    } else {
                        val error = deleteTask.exception
                        if (error is FirebaseAuthRecentLoginRequiredException) {
                            callback?.onFailure("Please sign in again, then delete your account")
                        } else {
                            callback?.onFailure("Account deletion failed: ${error?.message ?: "unknown error"}")
                        }
                    }
                }
            }
    }

    fun restoreCurrentUser() {
        val user = firebaseAuth.currentUser ?: run {
            callback?.onFailure("No saved session")
            return
        }
        createOrFetchProfile(user)
    }

    fun getCurrentUser(): String? {
        val user = firebaseAuth.currentUser ?: return null
        db.collection("Players").document(user.uid).get()
            .addOnSuccessListener { document ->
                val data = document.data
                if (document.exists() && data != null) callback?.onSuccess(gson.toJson(data))
            }
        return gson.toJson(
            mapOf(
                "uid" to user.uid,
                "email" to (user.email ?: ""),
                "displayName" to (user.displayName ?: ""),
                "photoUrl" to (user.photoUrl?.toString() ?: "")
            )
        )
    }
}
