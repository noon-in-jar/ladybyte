plugins {
    id("com.android.application") version "8.7.3"
}

android {
    namespace = "@ID@"
    compileSdk = 35
    defaultConfig {
        applicationId = "@ID@"
        minSdk = providers.gradleProperty("minApi").orNull?.toInt() ?: 26
        targetSdk = 35
        ndk {
            abiFilters += providers.gradleProperty("abi").orNull ?: "arm64-v8a"
        }
    }
    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
        }
    }
}
