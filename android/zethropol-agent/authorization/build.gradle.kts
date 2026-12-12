plugins {
    kotlin("jvm")
}

dependencies {
    api(project(":core"))
    api(project(":protocol"))
    api(project(":security"))
    api(project(":persistence"))
    testImplementation(kotlin("test"))
    testImplementation("org.junit.jupiter:junit-jupiter:5.11.4")
}
