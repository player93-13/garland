// Kotlin встроен в AGP 9, отдельный плагин не нужен.
plugins {
    id("com.android.application")
}

android {
    namespace = "garland.milk.probe"
    compileSdk = 36
    ndkVersion = "27.3.13750724"

    defaultConfig {
        applicationId = "garland.milk.probe"
        minSdk = 34
        // С target 37 для UDP в локальную сеть нужно разрешение ACCESS_LOCAL_NETWORK.
        targetSdk = 36
        versionCode = 3
        versionName = "0.3"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"

        ndk {
            // Эмулятору в CI нужен x86_64: -PprobeAbi=x86_64.
            abiFilters += providers.gradleProperty("probeAbi").getOrElse("arm64-v8a")
        }
        externalNativeBuild {
            cmake {
                // projectM без оптимизации заметно медленнее, поэтому и в debug RelWithDebInfo.
                arguments += listOf(
                    "-DANDROID_STL=c++_shared",
                    "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
                    "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
                )
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.31.5"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
    androidTestImplementation("junit:junit:4.13.2")
    androidTestImplementation("androidx.test:runner:1.6.2")
}
