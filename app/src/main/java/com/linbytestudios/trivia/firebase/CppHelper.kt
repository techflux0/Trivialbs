package com.linbytestudios.trivia.firebase

import android.app.Activity
import android.content.Intent

class AuthJNI(private val activity: Activity) {

    companion object {
        const val RC_SIGN_IN = 9001

        init {
            System.loadLibrary("LinByte")
        }
    }

    fun notifyAuthSuccess(userJson: String) {
        onAuthSuccess(userJson)
    }

    fun notifyAuthFailure(errorMessage: String) {
        onAuthFailure(errorMessage)
    }

    private external fun onAuthSuccess(userJson: String)
    private external fun onAuthFailure(errorMessage: String)
}
