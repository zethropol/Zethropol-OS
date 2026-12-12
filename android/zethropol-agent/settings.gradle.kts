pluginManagement {
    repositories {
        google()
        gradlePluginPortal()
        mavenCentral()
    }
}

dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "zethropol-agent"

include(":core")
include(":protocol")
include(":security")
include(":persistence")
include(":authorization")
include(":session")
include(":pairing")
include(":transport")

// Include Android :app module when Android SDK is configured in the environment
val hasAndroidSdk = !System.getenv("ANDROID_HOME").isNullOrBlank() ||
    !System.getenv("ANDROID_SDK_ROOT").isNullOrBlank() ||
    file("local.properties").exists()
if (hasAndroidSdk) {
    include(":app")
}
