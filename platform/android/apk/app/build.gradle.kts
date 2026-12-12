plugins {
    id("com.android.application")
}

val evengineAbi = providers.gradleProperty("evengineAbi").getOrElse("arm64-v8a")

android {
    namespace = "com.evengine.example"
    compileSdk = 34

    defaultConfig {
        applicationId = "com.evengine.example"
        minSdk = 24
        targetSdk = 34
        // Derived from EVENGINE_*_VERSION by scripts/release.py:
        // major*10000 + minor*100 + patch. Do not edit by hand.
        versionCode = 702
        versionName = "0.7.2"
        manifestPlaceholders["evengineActivity"] = "com.evengine.example.EVEngineActivity"

        ndk {
            abiFilters += listOf(evengineAbi)
        }
    }

    buildTypes {
        getByName("debug") {
            isDebuggable = true
        }
        getByName("release") {
            isMinifyEnabled = false
        }
        create("runner") {
            initWith(getByName("debug"))
            applicationIdSuffix = ".testapp"
            manifestPlaceholders["evengineActivity"] = "com.evengine.example.EVTestActivity"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    sourceSets {
        getByName("main") {
            // The game SDK keeps its packaging layout; the test runner has separate inputs.
            jniLibs.setSrcDirs(emptyList<String>())
            assets.setSrcDirs(emptyList<String>())
        }
        for (gameBuildType in listOf("debug", "release")) {
            getByName(gameBuildType) {
                jniLibs.srcDir("src/main/jniLibs")
                assets.srcDir("src/main/assets")
            }
        }
        getByName("runner") {
            jniLibs.srcDir(layout.buildDirectory.dir("evengine-test/jniLibs"))
            assets.srcDir(layout.buildDirectory.dir("evengine-test/assets"))
        }
    }

    packaging {
        jniLibs {
            useLegacyPackaging = true
        }
    }

    lint {
        abortOnError = false
    }
}

dependencies {
    // SDL Java sources are compiled from src/main/java/org/libsdl/app
}
