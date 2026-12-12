plugins {
    kotlin("jvm")
}

dependencies {
    api(project(":core"))
    api(project(":protocol"))
    api(project(":security"))
    api(project(":persistence"))
    api(project(":authorization"))
    testImplementation(kotlin("test"))
    testImplementation("org.junit.jupiter:junit-jupiter:5.11.4")
}
