cmake_minimum_required(VERSION 3.22.1)
project("LinByte")

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/engine/imgui)

add_library(sqlite3 SHARED third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite)
target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=1 SQLITE_DEFAULT_MEMSTATUS=0)

add_library(${CMAKE_PROJECT_NAME} SHARED

        jni/main.cpp
        jni/Auth.cpp
        jni/Settings.cpp
        jni/Leaderboard.cpp
        jni/Quiz.cpp
        jni/currency.cpp
        jni/Billing.cpp
        jni/Network.cpp
        jni/image_loader.cpp
        data/profile.cpp
        engine/core/Game.cpp
        engine/core/HomeScreen.cpp
        engine/core/CurrencyBar.cpp
        engine/core/CurrencyFx.cpp
        engine/core/Button.cpp
        engine/core/Shop.cpp
        engine/core/ImGuiManager.cpp
        engine/ui/UIFonts.cpp
        engine/ui/GoalsPopup.cpp
        engine/core/Engagement.cpp
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_android.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
        ${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp
        engine/input/InputManager.cpp
        engine/utils/AssetManager.cpp
        engine/utils/aes.c
        engine/scenes/playlocal/PlayLocal.cpp
        engine/scenes/playlocal/PlayLocalQuiz.cpp
        engine/scenes/playlocal/PlayLocalRender.cpp
        engine/scenes/playonline/PlayOnline.cpp
        engine/scenes/playonline/PlayOnlineRooms.cpp
        engine/scenes/playonline/PlayOnlineMatch.cpp
        engine/scenes/playonline/PlayOnlineQuickMatch.cpp
        engine/scenes/playonline/PlayOnlineCreateRoom.cpp
        engine/scenes/playonline/PlayOnlineCategoryPicker.cpp
        engine/scenes/playonline/PlayOnlineJoinRoom.cpp
        engine/scenes/LeaderBoard.cpp
        engine/scenes/Achievements.cpp
        engine/scenes/Credits.cpp
        engine/scenes/quickplay/QuickPlay.cpp
        engine/scenes/quickplay/QuickPlayQuiz.cpp
        engine/scenes/quickplay/QuickPlayPhoton.cpp
        engine/scenes/quickplay/QuickPlayRender.cpp
        engine/ui/Announcement.cpp
        engine/ui/SettingsPopUp.cpp
        engine/ui/Profile.cpp
        engine/ui/Reward.cpp
        engine/ui/StarterPack.cpp
        engine/ui/ConfirmationDialog.cpp
        engine/ui/GameOverScreen.cpp
        engine/ui/Splash.cpp
        engine/ui/LottieLoader.cpp
        engine/network/PhotonManager.cpp
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
        ${CMAKE_SOURCE_DIR}/engine/openssl/include/openssl
        ${CMAKE_SOURCE_DIR}/engine/rlottie/include
        ${CMAKE_CURRENT_SOURCE_DIR}/photon
        ${CMAKE_CURRENT_SOURCE_DIR}/photon/Common-cpp/inc
        ${CMAKE_CURRENT_SOURCE_DIR}/photon/Photon-cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/photon/Photon-cpp/inc
        ${CMAKE_CURRENT_SOURCE_DIR}/photon/Photon-cpp/inc/Enums
)

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        IMGUI_IMPL_OPENGL_ES3
)

add_library(photon_common STATIC IMPORTED)
set_target_properties(photon_common PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/photon/Common-cpp/lib/common-cpp-prebuilt/libcommon-cpp-static_release_android_${ANDROID_ABI}_no-rtti.a)

add_library(photon_core STATIC IMPORTED)
set_target_properties(photon_core PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/photon/Photon-cpp/lib/photon-cpp-prebuilt/libphoton-cpp-static_release_android_${ANDROID_ABI}_no-rtti.a)

add_library(photon_lb STATIC IMPORTED)
set_target_properties(photon_lb PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/photon/LoadBalancing-cpp/lib/loadbalancing-cpp-prebuilt/libloadbalancing-cpp-static_release_android_${ANDROID_ABI}_no-rtti.a)

add_library(websockets STATIC IMPORTED)
set_target_properties(websockets PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/photon/libwebsockets_release_android_${ANDROID_ABI}_no-rtti.a)

add_library(openssl_crypto STATIC IMPORTED)
set_target_properties(openssl_crypto PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/engine/openssl/lib/libcrypto_release_android_${ANDROID_ABI}_no-rtti.a)

add_library(openssl_ssl STATIC IMPORTED)
set_target_properties(openssl_ssl PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/engine/openssl/lib/libssl_release_android_${ANDROID_ABI}_no-rtti.a)

target_link_libraries(${CMAKE_PROJECT_NAME}
        photon_lb
        photon_core
        photon_common
        websockets
        openssl_crypto
        openssl_ssl
        sqlite3
        android
        log
        GLESv3
        EGL
)

target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
        -fno-rtti
)
