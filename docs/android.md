# Android (phone / tablet), touch

Build: `bash tools/make_android_apk.sh` (Linux; Android SDK + NDK, JDK 17+). arm64-v8a, Android 9+, OpenGL ES 3.
No game data in the APK: the first start imports your own `hotd.zip` and a .zip of your 1998 PC game (the installed folder,
or its CD image: .cue + .bin, or .iso).

| Touch | In play | Menus |
|---|---|---|
| Tap | shoots there (every finger) | clicks there |
| Tap while out of the game | also Start (continue / join) | |
| Hold | skips a cut-scene (2 s) | drags (after 0.35 s) |
| Swipe | | vertical: scrolls; horizontal: drags |
| Android Back | pause | back |

Pause: tap an item. Reload: Auto Reload (on by default) or a tap on the black bars, when the picture has them.
Code: `src/util/touch_ui.h` (gesture rules, test `tests/touch_ui_test.cpp`), `touchPoll` and `HOTD_TOUCH` in `src/main.cpp`.
