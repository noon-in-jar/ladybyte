import java.util.Properties

plugins {
    id("com.android.application") version "@AGP@"
}

val selectedNdk = file(providers.gradleProperty("ndkPath").get())
val ndkProperties = Properties().apply {
    selectedNdk.resolve("source.properties").inputStream().use { load(it) }
}

android {
    namespace = "@ID@"
    compileSdk = @COMPILE_SDK@
    buildToolsVersion = "@BUILD_TOOLS@"
    ndkPath = selectedNdk.absolutePath
    ndkVersion = ndkProperties.getProperty("Pkg.Revision")
    defaultConfig {
        applicationId = "@ID@"
        minSdk = 28
        targetSdk = 35
        versionCode = 1
        versionName = "@VERSION@"
        ndk {
            abiFilters += providers.gradleProperty("abis").orNull
                ?.split(",") ?: listOf("armeabi-v7a", "arm64-v8a", "x86_64")
        }
    }
    sourceSets.getByName("main") {
        java.srcDir(file(providers.gradleProperty("sdlSource").get())
            .resolve("android-project/app/src/main/java"))
        jniLibs.srcDir("lib")
        assets.srcDir("bin")
    }
    // Ladybyte's NDK CMake build supplies the libraries. Gradle only packages
    // them, along with the exact SDLActivity Java sources and APK resources.
    androidResources {
        noCompress += "lbp"
        noCompress += "lbc"
    }
}
