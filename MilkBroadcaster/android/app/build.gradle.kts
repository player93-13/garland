// Kotlin встроен в AGP 9, отдельный плагин не нужен.
plugins {
    id("com.android.application")
}

android {
    namespace = "garland.milk.probe"
    compileSdk = 36

    defaultConfig {
        applicationId = "garland.milk.probe"
        minSdk = 34
        // С target 37 для UDP в локальную сеть нужно разрешение ACCESS_LOCAL_NETWORK.
        targetSdk = 36
        versionCode = 1
        versionName = "0.1"
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
}
