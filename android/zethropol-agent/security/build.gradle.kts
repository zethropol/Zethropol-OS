plugins {
    kotlin("jvm")
}

dependencies {
    api(project(":core"))
    api(project(":protocol"))
    testImplementation(kotlin("test"))
    testImplementation("org.junit.jupiter:junit-jupiter:5.11.4")
}
