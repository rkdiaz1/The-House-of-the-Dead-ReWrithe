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

## The phone version (installed as "HOTD")

- Full screen (no system bars, beside the camera hole). Menus sized for a finger, one large Back button; options and
  texts for a PC (mouse, keys, window, resolution, co-op with a second mouse) are left out or reworded.
- Picture defaults: 60 FPS with Smooth Motion (or up to 120 FPS in Video), menus at 60, no live demo behind the menu.
  Shadow Depth 24 (64 is MAME's curve, which turns every shade up to 64 black).
- Auto Reload off (Controls): a pistol button above the bullets reloads.
- The Typing of the Dead 0 has its own see-through keyboard with large keys (letters; digits only while a word needs them; no space bar); the words stay above it.
- On the phone every typing prompt is a single word, the bosses' too.
- Phone menus: no second Back button on the main menu panels, no wordmark under the logo; the Gallery, Jukebox and score tables have large controls (the Gallery without Cut-scenes, blood / damage panels and layouts); The Typing of the Dead has Play and one Practice.
- The app icon is this port's own drawing (a house in a crosshair). The reload button is our own pixel art.
- One player only: no PRESS START for a second seat, and the character select shows one large character.
- Brazilian Portuguese only (the APK carries no other language file). No System tab, and each setting is in one place: lives, continues and Free Play on the first tab; volumes on Audio; Auto Reload on Controls; blood color on Gameplay.
- Mods: Big Head and Role Swap (rescued researchers and humanoid zombies trade looks; drawing only; their part trees differ, so the parts are paired by game/skeleton_match.h, and the borrowed skeleton is built with its own joint offsets and the other's motion, so necks and waists close; the belly skin is rebuilt on the new chest and hips; wounds are not shown on swapped bodies). The other sample mods are neither listed nor applied.
- A faint pause button at the middle of the top edge during play.
