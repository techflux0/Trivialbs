package com.linbytestudios.trivia.firebase

import android.app.Activity
import android.content.Intent
import android.util.Log
import com.google.android.gms.auth.api.signin.GoogleSignIn
import com.google.android.gms.auth.api.signin.GoogleSignInAccount
import com.google.android.gms.auth.api.signin.GoogleSignInClient
import com.google.android.gms.auth.api.signin.GoogleSignInOptions
import com.google.android.gms.common.api.ApiException
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.auth.FirebaseUser
import com.google.firebase.auth.GoogleAuthProvider
import com.google.firebase.firestore.FirebaseFirestore
import com.linbytestudios.trivia.R
import com.google.gson.Gson

class FirebaseAuthManager(private val activity: Activity) {

    private val TAG = "FirebaseAuth"
    private lateinit var googleSignInClient: GoogleSignInClient
    private lateinit var firebaseAuth: FirebaseAuth
    private val db = FirebaseFirestore.getInstance()
    private val gson = Gson()

    interface AuthCallback {
        fun onSuccess(userJson: String)
        fun onFailure(errorMessage: String)
    }

    private var callback: AuthCallback? = null

    init {
        setupGoogleSignIn()
        firebaseAuth = FirebaseAuth.getInstance()
    }

    private fun setupGoogleSignIn() {
        val gso = GoogleSignInOptions.Builder(GoogleSignInOptions.DEFAULT_SIGN_IN)
            .requestIdToken(activity.getString(R.string.default_web_client_id))
            .requestEmail()
            .requestProfile()
            .build()
        googleSignInClient = GoogleSignIn.getClient(activity, gso)
    }

    fun setCallback(callback: AuthCallback) {
        this.callback = callback
    }

    fun getSignInIntent(): Intent {
        return googleSignInClient.signInIntent
    }

    fun handleGoogleSignInResult(data: Intent?) {
        try {
            val task = GoogleSignIn.getSignedInAccountFromIntent(data)
            val account = task.getResult(ApiException::class.java)
            firebaseAuthWithGoogle(account)
        } catch (e: ApiException) {
            Log.e(TAG, "Google sign in failed", e)
            callback?.onFailure("Google sign in failed: ${e.message}")
        }
    }

    private fun firebaseAuthWithGoogle(account: GoogleSignInAccount?) {
        val credential = GoogleAuthProvider.getCredential(account?.idToken, null)
        firebaseAuth.signInWithCredential(credential)
            .addOnCompleteListener { task ->
                if (task.isSuccessful) {
                    val user = firebaseAuth.currentUser
                    createOrFetchProfile(user)
                } else {
                    callback?.onFailure("Firebase auth failed: ${task.exception?.message}")
                }
            }
    }

    private fun createOrFetchProfile(user: FirebaseUser?) {
        user ?: return
        val docRef = db.collection("Players").document(user.uid)
        docRef.get().addOnSuccessListener { document ->
            if (document.exists()) {
                val data = document.data
                if (data != null) {
                    data["lastLoginAt"] = System.currentTimeMillis()
                    docRef.update("lastLoginAt", System.currentTimeMillis())
                    val json = gson.toJson(data)
                    callback?.onSuccess(json)
                } else {
                    createNewProfile(user)
                }
            } else {
                createNewProfile(user)
            }
        }.addOnFailureListener { e ->
            Log.e(TAG, "Firestore fetch failed, creating new profile", e)
            createNewProfile(user)
        }
    }

    private fun createNewProfile(user: FirebaseUser) {
        val profile = PlayerProfileCreator(db).createProfile(user)
        db.collection("Players")
            .document(user.uid)
            .set(profile)
            .addOnSuccessListener {
                val json = gson.toJson(profile)
                callback?.onSuccess(json)
            }
            .addOnFailureListener { e ->
                callback?.onFailure("Profile creation failed: ${e.message}")
            }
    }

    fun signOut() {
        firebaseAuth.signOut()
        googleSignInClient.signOut().addOnCompleteListener {
            callback?.onSuccess("{\"signedOut\": true}")
        }
    }

    fun getCurrentUser(): String? {
        val user = firebaseAuth.currentUser ?: return null
        db.collection("Players").document(user.uid).get()
            .addOnSuccessListener { document ->
                if (document.exists()) {
                    val data = document.data
                    if (data != null) {
                        val json = gson.toJson(data)
                        callback?.onSuccess(json)
                    }
                }
            }
        val basicProfile = hashMapOf(
            "uid" to user.uid,
            "email" to (user.email ?: ""),
            "displayName" to (user.displayName ?: ""),
            "photoUrl" to (user.photoUrl?.toString() ?: "")
        )
        return gson.toJson(basicProfile)
    }
}
