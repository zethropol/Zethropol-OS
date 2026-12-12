plugins {
    kotlin("jvm")
    id("com.google.protobuf")
}

dependencies {
    api(project(":core"))
    api("com.google.protobuf:protobuf-kotlin-lite:4.29.3")
    testImplementation(kotlin("test"))
    testImplementation("org.junit.jupiter:junit-jupiter:5.11.4")
}

sourceSets {
    main {
        proto {
            srcDir("${rootDir}/../../proto")
        }
    }
}

protobuf {
    protoc {
        artifact = "com.google.protobuf:protoc:4.29.3"
    }
    generateProtoTasks {
        all().configureEach {
            builtins {
                named("java") {
                    option("lite")
                }
                create("kotlin") {
                    option("lite")
                }
            }
        }
    }
}
