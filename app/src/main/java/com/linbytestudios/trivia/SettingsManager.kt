//package com.linbytestudios.trivia
//
//import android.content.Context
//import android.content.SharedPreferences
//import android.util.Log
//
///**
// * PHASE 2 – Settings System
// *
// * Kotlin owns all settings persistence via SharedPreferences.
// * Changes save immediately (apply()) and are exposed to C++ via JNI callbacks.
// *
// * Data flow:
// *   User tap → C++ SettingsPopup → JNI nativeSaveSetting()
// *           → SettingsManager.kt saves to SharedPreferences
// *           → notifyNative() pushes snapshot back to C++
// *
// * Startup:
// *   Activity.onCreate → SettingsManager.pushToNative()
// *           → C++ SettingsManager singleton receives all values
// */
//class SettingsManager(context: Context) {
//
//    private val prefs: SharedPreferences =
//        context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
//
//    companion object {
//        private const val PREFS_NAME = "trivia_settings"
//        private const val KEY_MUSIC         = "music_enabled"
//        private const val KEY_SOUND         = "sound_enabled"
//        private const val KEY_NOTIFICATIONS = "notifications_enabled"
//        private const val KEY_VIBRATION     = "vibration_enabled"
//        private const val KEY_SHOW_HINTS    = "show_hints"
//        private const val KEY_LANGUAGE      = "language"
//        private const val KEY_GRAPHICS      = "graphics_quality"
//
//        private const val TAG = "SettingsManager"
//
//        init { System.loadLibrary("LinByte") }
//
//        // JNI callbacks into C++ SettingsManager
//        @JvmStatic external fun nativeOnMusicChanged(enabled: Boolean)
//        @JvmStatic external fun nativeOnSoundChanged(enabled: Boolean)
//        @JvmStatic external fun nativeOnNotificationsChanged(enabled: Boolean)
//        @JvmStatic external fun nativeOnVibrationChanged(enabled: Boolean)
//        @JvmStatic external fun nativeOnShowHintsChanged(enabled: Boolean)
//        @JvmStatic external fun nativeOnLanguageChanged(language: String)
//        @JvmStatic external fun nativeOnGraphicsChanged(quality: Int)
//    }
//
//    // ── Getters ──────────────────────────────────────────────────────────────
//
//    fun isMusicEnabled(): Boolean     = prefs.getBoolean(KEY_MUSIC,         true)
//    fun isSoundEnabled(): Boolean     = prefs.getBoolean(KEY_SOUND,         true)
//    fun isNotificationsEnabled(): Boolean = prefs.getBoolean(KEY_NOTIFICATIONS, true)
//    fun isVibrationEnabled(): Boolean = prefs.getBoolean(KEY_VIBRATION,     true)
//    fun isShowHints(): Boolean        = prefs.getBoolean(KEY_SHOW_HINTS,    true)
//    fun getLanguage(): String         = prefs.getString(KEY_LANGUAGE,       "en") ?: "en"
//    fun getGraphicsQuality(): Int     = prefs.getInt(KEY_GRAPHICS,          1)   // 0=low 1=med 2=high
//
//    // ── Setters – save immediately and notify C++ ─────────────────────────
//
//    fun setMusicEnabled(enabled: Boolean) {
//        prefs.edit().putBoolean(KEY_MUSIC, enabled).apply()
//        nativeOnMusicChanged(enabled)
//        Log.d(TAG, "music → $enabled")
//    }
//
//    fun setSoundEnabled(enabled: Boolean) {
//        prefs.edit().putBoolean(KEY_SOUND, enabled).apply()
//        nativeOnSoundChanged(enabled)
//        Log.d(TAG, "sound → $enabled")
//    }
//
//    fun setNotificationsEnabled(enabled: Boolean) {
//        prefs.edit().putBoolean(KEY_NOTIFICATIONS, enabled).apply()
//        nativeOnNotificationsChanged(enabled)
//        Log.d(TAG, "notifications → $enabled")
//    }
//
//    fun setVibrationEnabled(enabled: Boolean) {
//        prefs.edit().putBoolean(KEY_VIBRATION, enabled).apply()
//        nativeOnVibrationChanged(enabled)
//        Log.d(TAG, "vibration → $enabled")
//    }
//
//    fun setShowHints(enabled: Boolean) {
//        prefs.edit().putBoolean(KEY_SHOW_HINTS, enabled).apply()
//        nativeOnShowHintsChanged(enabled)
//        Log.d(TAG, "showHints → $enabled")
//    }
//
//    fun setLanguage(language: String) {
//        prefs.edit().putString(KEY_LANGUAGE, language).apply()
//        nativeOnLanguageChanged(language)
//        Log.d(TAG, "language → $language")
//    }
//
//    fun setGraphicsQuality(quality: Int) {
//        prefs.edit().putInt(KEY_GRAPHICS, quality).apply()
//        nativeOnGraphicsChanged(quality)
//        Log.d(TAG, "graphics → $quality")
//    }
//
//    /**
//     * Push all persisted settings into C++ at startup.
//     * Called once from MainActivity after nativeInit().
//     */
//    fun pushToNative() {
//        nativeOnMusicChanged(isMusicEnabled())
//        nativeOnSoundChanged(isSoundEnabled())
//        nativeOnNotificationsChanged(isNotificationsEnabled())
//        nativeOnVibrationChanged(isVibrationEnabled())
//        nativeOnShowHintsChanged(isShowHints())
//        nativeOnLanguageChanged(getLanguage())
//        nativeOnGraphicsChanged(getGraphicsQuality())
//        Log.d(TAG, "Settings pushed to native")
//    }
//}
