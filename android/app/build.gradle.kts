plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

/** A setting of gradle.properties, or given with -P. */
fun setting(name: String) = providers.gradleProperty(name).get()

android {
    namespace = "app.bloodytube"
    compileSdk = 37
    defaultConfig {
        applicationId = "app.bloodytube"
        minSdk = 28
        targetSdk = 36
        versionCode = setting("app.code").toInt()
        versionName = setting("app.name")
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        // Where new versions are announced. A test may point it at this computer, without encryption.
        buildConfigField("String", "FEED", "\"${setting("app.feed")}\"")
        manifestPlaceholders["plain"] = setting("app.feed").startsWith("http://")
        ndk { abiFilters += "arm64-v8a" }
    }
    buildTypes {
        debug { isDebuggable = false }
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "keep.pro")
            signingConfig = signingConfigs.getByName("debug")
        }
    }
    buildFeatures { compose = true; buildConfig = true }
    lint { checkReleaseBuilds = false }
}

val engine = tasks.register<Exec>("bloodEngine") {
    workingDir = rootDir
    commandLine("bash", "engine.sh")
    inputs.files(fileTree("../../packages/droid"), fileTree("../../packages/innertube"), fileTree("../../packages/core"), "src/main/cpp/bridge.c", "../engine.sh")
    outputs.dir("src/main/jniLibs")
}
tasks.named("preBuild") { dependsOn(engine) }

dependencies {
    val media3 = "1.11.2"
    implementation(platform("androidx.compose:compose-bom:2026.09.00"))
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.material3:material3")
    implementation("androidx.compose.ui:ui")
    implementation("androidx.compose.material:material-icons-extended")
    implementation("androidx.activity:activity-compose:1.13.0")
    implementation("androidx.window:window:1.5.0")
    implementation("androidx.media3:media3-exoplayer:$media3")
    implementation("androidx.media3:media3-exoplayer-hls:$media3")
    implementation("androidx.media3:media3-session:$media3")
    implementation("androidx.media3:media3-ui:$media3")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-guava:1.10.2")
    implementation("io.coil-kt.coil3:coil-compose:3.6.2")
    implementation("io.coil-kt.coil3:coil-network-okhttp:3.6.2")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.media:media:1.7.0")
}
