package com.linbytestudios.trivia.firebase

import android.app.Activity

class AuthJNI(private val activity: Activity) {

    companion object {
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
