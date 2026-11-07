plugins {
    alias(libs.plugins.android.application)
    id("com.google.gms.google-services") version "4.4.2" apply true
}

android {
    namespace = "com.linbytestudios.trivia"
    compileSdk = 36

    defaultConfig {
        applicationId = "com.linbytestudios.trivia"
        minSdk = 24
        targetSdk = 36
        versionCode = 1900
        versionName = "0.01.9"
        buildConfigField("String", "GAME_NAME", "\"Trivia Pro\"")

        ndk {
            abiFilters.addAll(listOf("arm64-v8a", "armeabi-v7a", "x86", "x86_64"))
        }

        externalNativeBuild {
            cmake {
                cppFlags += "-std=c++17"
            }
        }
    }

    buildFeatures {
        buildConfig = true
    }

    signingConfigs {
        create("release") {
            storeFile = file("Trivia.jks")
            storePassword = System.getenv("TRIVIA_KEYSTORE_PASSWORD")
            keyAlias = "key0"
            keyPassword = System.getenv("TRIVIA_KEY_PASSWORD")
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("release")

            ndk {
                abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86", "x86_64")
            }

            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
        }

        debug {
            ndk {
                abiFilters += listOf("armeabi-v7a", "x86_64")
            }
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    androidResources {
        // Raw media stays on disk for editing + packer; exclude from APK (aapt ! = ignore).
        ignoreAssetsPatterns.add("!images")
        ignoreAssetsPatterns.add("!audios")
        ignoreAssetsPatterns.add("!*.png")
        ignoreAssetsPatterns.add("!*.jpg")
        ignoreAssetsPatterns.add("!*.jpeg")
        ignoreAssetsPatterns.add("!*.mp3")
        ignoreAssetsPatterns.add("!*.wav")
    }

}

tasks.register("buildAssetPack") {
    group = "asset"
    description = "Build encrypted asset packs before APK build"

    doLast {
        val isWindows =
            System.getProperty("os.name")
                .lowercase()
                .contains("win")

        val packerSrc = File(projectDir, "tools/Packer.cpp")
        val packerExe = if (isWindows) {
            File(projectDir, "tools/packer.exe")
        } else {
            File(projectDir, "tools/packer")
        }

        if (!packerExe.exists() || packerSrc.lastModified() > packerExe.lastModified()) {
            val toolsDir = File(projectDir, "tools")
            val compileCmd = listOf(
                "g++",
                "-std=c++17",
                "-O2",
                "-static-libgcc",
                "-static-libstdc++",
                "-I", toolsDir.absolutePath,
                File(toolsDir, "Packer.cpp").absolutePath,
                File(toolsDir, "aes.c").absolutePath,
                "-o", packerExe.absolutePath
            )
            val compile = ProcessBuilder(compileCmd)
                .directory(rootDir)
                .redirectErrorStream(true)
                .start()
            val compileOut = compile.inputStream.bufferedReader().readText()
            if (compile.waitFor() != 0) {
                throw GradleException("Packer compile failed:\n$compileOut")
            }
        }

        val process = ProcessBuilder(packerExe.absolutePath)
            .directory(rootDir)
            .redirectErrorStream(true)
            .start()

        val output = process.inputStream.bufferedReader().readText()
        val exit = process.waitFor()
        if (output.isNotBlank()) println(output)
        if (exit != 0) {
            throw GradleException(
                "Asset packing failed (exit $exit)${if (output.isBlank()) " — no output; is g++ on PATH?" else ":\n$output"}"
            )
        }

        val assetsDir = File(projectDir, "src/main/assets")
        listOf("images.pack.enc", "audios.pack.enc").forEach { name ->
            File(assetsDir, name).takeIf { it.exists() }?.delete()
        }
    }
}

tasks.matching {
    it.name == "preBuild"
}.configureEach {
    dependsOn("buildAssetPack")
}

dependencies {
    implementation("com.google.android.material:material:1.12.0")
    implementation(platform("com.google.firebase:firebase-bom:34.14.0"))
    implementation("com.google.firebase:firebase-auth")
    implementation("com.google.firebase:firebase-firestore")
    implementation("com.google.android.gms:play-services-games-v2:21.0.0")
    implementation("com.google.code.gson:gson:2.14.0")
    implementation("com.android.billingclient:billing-ktx:9.1.0")

    testImplementation(libs.junit)
    androidTestImplementation(libs.androidx.junit)
    androidTestImplementation(libs.androidx.espresso.core)
}
