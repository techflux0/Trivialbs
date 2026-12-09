<div align="center">

# Trivia Pro

### Think fast. Play together. Keep your streak alive.

A landscape Android trivia game with quick matches, room-based multiplayer, daily goals, and plenty of topics to explore.

[![Android](https://img.shields.io/badge/Platform-Android-3DDC84?logo=android&logoColor=white)](#build)
[![Version](https://img.shields.io/badge/Version-2.0.2-6C63FF)](#)
[![Language](https://img.shields.io/badge/Kotlin%20%2B%20C%2B%2B-7F52FF?logo=kotlin&logoColor=white)](#built-with)

</div>

---

## The game

Trivia Pro is a fast-paced quiz game built for quick rounds and friendly competition. Pick a topic, answer questions, earn points, and build your progress over time. Play on your own or connect with friends and other players online.

## What you can do

- **Play Local** — jump into a quiz on your device.
- **Quick Play** — get matched into an online game.
- **Create or join a room** — play online with a room code.
- **Explore quiz categories** — unlock more topics as you play.
- **Work toward daily goals** — earn rewards and keep your progress moving.
- **Track achievements and scores** — connect Google Play Games for supported achievements, leaderboards, and cloud saves.
- **Make it yours** — customize your profile and collect in-game rewards.

## Built with

| Area | Technology |
| --- | --- |
| App | Android, Kotlin, Material Components |
| Game engine | C++17, Dear ImGui, Android NDK |
| Online multiplayer | Photon Realtime |
| Player data and quizzes | Firebase Authentication and Cloud Firestore |
| Achievements and cloud saves | Google Play Games Services |
| Purchases | Google Play Billing |

## Build

### Requirements

- Android Studio with Android SDK 36
- Android NDK and CMake 3.22.1 (Android Studio can install these from SDK Manager)
- A C++ compiler with `g++` available on your `PATH` for the asset-packing step

### Build a debug APK

Clone the repository and open it in Android Studio, or build from a terminal:

```bash
git clone https://github.com/techflux0/Trivialbs.git
cd Trivialbs
./gradlew assembleDebug
```

On Windows, use `gradlew.bat assembleDebug` instead. The debug APK is written to `app/build/outputs/apk/debug/`.

The Gradle build packs the game’s image and audio assets before compiling the app. Online services such as Firebase and Google Play Games require the corresponding project configuration to be available in your development environment.

## Project layout

```text
app/src/main/java/       Android app and Kotlin service integrations
app/src/main/cpp/        C++ game engine, screens, and native integrations
app/src/main/assets/     Game data and source media assets
scripts/                 Quiz data and maintenance scripts
```

## Contributing

Issues and pull requests are welcome. For larger changes, open an issue first to discuss the idea.

## License

See [LICENSE](LICENSE) for license information.
