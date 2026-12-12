plugins {
    kotlin("jvm")
}

dependencies {
    api(project(":core"))
    api(project(":protocol"))
    api(project(":security"))
    api(project(":persistence"))
    api(project(":session"))
    api(project(":pairing"))
    api("com.squareup.okhttp3:okhttp:4.12.0")
    testImplementation(kotlin("test"))
    testImplementation("org.junit.jupiter:junit-jupiter:5.11.4")
    testImplementation("com.squareup.okhttp3:mockwebserver:4.12.0")
    testImplementation("com.squareup.okhttp3:okhttp-tls:4.12.0")
}
