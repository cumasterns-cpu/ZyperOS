@file:Suppress("UnstableApiUsage")

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.parcelize)
    alias(libs.plugins.compose.compiler)
}

/**
 * The version code Android compares an update against, from the version name: 1.1.2 is 1010299,
 * its release candidates and test kits (1.1.2-rc.8, 1.1.2-kit.2) come before it (1010208,
 * 1010202), and every later version after. Android installs an update only over an older code.
 */
fun versionCodeOf(name: String): Int {
    val m = Regex("""^(\d+)\.(\d+)\.(\d+)(?:-[a-z]+\.(\d+))?$""").matchEntire(name)
        ?: error("versionName $name is not major.minor.patch, or that with -rc.N or -kit.N")
    val g = m.groupValues
    val pre = if (g[4].isEmpty()) 99 else g[4].toInt()
    require(pre in 0..99 && g[2].toInt() < 100 && g[3].toInt() < 100) { "versionName $name is out of range" }
    return ((g[1].toInt() * 100 + g[2].toInt()) * 100 + g[3].toInt()) * 100 + pre
}

// The release key, from the environment: release.yml puts the project's keystore there from the
// repository's secrets for a tag, and a throwaway one for a pull request that changes it
// (android/README.md, "Releases and signing"). Without it the release build is unsigned. A key
// is never in the tree (.gitignore).
val releaseKeystore: String? = providers.environmentVariable("ANDROID_KEYSTORE").orNull

android {
    val sdkMin = 23
    val sdkTarget = 36

    // EtchDroid's, which its code and its resources' R class are in
    namespace = "eu.depau.etchdroid"
    compileSdk = sdkTarget

    defaultConfig {
        applicationId = "com.zyperos.installer"
        minSdk = sdkMin
        targetSdk = sdkTarget
        // ZyperOS's version, written by tools/set-version.sh and held by tools/check-version.sh
        versionName = "1.1.2-rc.2"
        versionCode = versionCodeOf(versionName!!)
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        vectorDrawables {
            useSupportLibrary = true
        }
    }
    signingConfigs {
        if (releaseKeystore != null) {
            create("release") {
                storeFile = file(releaseKeystore)
                storePassword = providers.environmentVariable("ANDROID_KEYSTORE_PASSWORD").get()
                keyAlias = providers.environmentVariable("ANDROID_KEY_ALIAS").get()
                keyPassword = providers.environmentVariable("ANDROID_KEY_PASSWORD").get()
            }
        }
    }
    buildTypes {
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
            signingConfig = signingConfigs.findByName("release")
        }
        debug {
            isMinifyEnabled = false
            isPseudoLocalesEnabled = true
        }
    }
    packaging {
        resources {
            excludes += "META-INF/AL2.0"
            excludes += "META-INF/LGPL2.1"
            excludes += "META-INF/licenses/ASM"
            excludes += "META-INF/libaums_release.kotlin_module"
            excludes += "win32-x86/attach_hotspot_windows.dll"
            excludes += "win32-x86-64/attach_hotspot_windows.dll"
        }
    }
    compileOptions {
        encoding = "UTF-8"
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    buildFeatures {
        compose = true
        buildConfig = true
    }
}

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
    }
}

dependencies {
    implementation(libs.activity.compose)
    implementation(libs.compose.ui)
    implementation(libs.compose.ui.graphics)
    implementation(libs.compose.ui.tooling.preview)
    implementation(libs.constraintlayout.compose)
    implementation(libs.core.ktx)
    implementation(libs.libaums.core)
    implementation(libs.lifecycle.runtime.ktx)
    implementation(libs.lifecycle.service)
    implementation(libs.localbroadcastmanager)
    implementation(libs.lottie.compose)
    implementation(libs.material)
    implementation(libs.material.icons.extended)
    implementation(libs.material3)
    implementation(libs.material3.adaptive)
    // The card images' .xz, unpacked on the phone as they are written
    implementation(libs.xz)
    implementation(platform(libs.compose.bom))

    debugImplementation(libs.compose.ui.test.manifest)
    debugImplementation(libs.compose.ui.tooling)

    testImplementation(libs.junit4)

    androidTestImplementation(libs.compose.ui.test.junit4)
    androidTestImplementation(libs.espresso.core)
    androidTestImplementation(libs.test.runner)
    androidTestImplementation(platform(libs.compose.bom))
}
