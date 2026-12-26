# Dynamic Title Screen

A standalone C++ [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) mod for **Sword Art Online: Fatal Bullet** on Windows.

Move the mouse and the title artwork glides in the opposite direction. Leave it still for two seconds and a gentle drift fades in. The menu controls stay in place. A short opening zoom and a slow zoom cycle keep the scene moving even when you play with a controller.

**[Download DynamicTitleScreen.zip](https://github.com/eluwave/SAOFB_DynamicTitleScreen/releases/latest/download/DynamicTitleScreen.zip)**

## Installation

1. Close the game. Install UE4SS if needed. The DLL was built against [UE4SS experimental ba9c1253](https://github.com/UE4SS-RE/RE-UE4SS/commit/ba9c125346c8fc309837a19414da7993dceaca30), Game Shipping x64. Other UE4SS builds may be incompatible.
2. Extract the mod ZIP into `SAOFB/Binaries/Win64/ue4ss/Mods/`. Check that `DynamicTitleScreen/dlls/main.dll` and `DynamicTitleScreen/enabled.txt` are there.
3. Launch the game and move the cursor toward a corner of the title screen. To check activation, search `UE4SS.log` for `[DynamicTitleScreen] Animating`.

To uninstall, close the game and remove the `DynamicTitleScreen` folder.

## Custom artwork

Keep your current background mod installed. This mod animates the existing `WBP_TitleWidget_C.bg` image and ships no game artwork. Texture replacements that retain that widget should work without extra setup. Better Graphics is optional.

Zoom crops the edges. Logos or text baked into the image will move with it. Mods that replace the title widget or animate the same render transform may conflict.

## Settings

Edit `DynamicTitleScreen/config.ini` with the game closed.

| Setting | Default | Effect |
| --- | --- | --- |
| Enabled | true | Master switch |
| MouseParallax | true | Follow cursor movement |
| Controller | false | Let the first XInput right stick take over while deflected |
| ParallaxStrength | 0.018 | Maximum cursor travel as a fraction of viewport width and height |
| SmoothingSpeed | 3.0 | Higher values respond faster |
| BaseZoom | 1.05 | Minimum scale. Extra space allows the image to move without exposing edges |
| BreathingZoom | 0.015 | Additional cyclic zoom. Set to 0 to disable |
| BreathingSpeed | 0.15 | Zoom cycle speed in radians per second |
| IdleDrift | true | Drift after two seconds without movement |
| IdleDriftStrength | 0.005 | Drift amplitude relative to viewport size |
| EntranceAnimation | true | Ease out from a closer view on entry |
| EntranceDuration | 3.0 | Entrance length in seconds |

For **mouse movement only**, set `IdleDrift=false`, `EntranceAnimation=false` and `BreathingZoom=0`. For less cropping, try `BaseZoom=1.03` and `ParallaxStrength=0.01`. Travel is capped by the available zoom margin.

## Build from source

Use PowerShell, Git, MSVC x64 and a matching UE4SS source checkout with submodules initialized and generated headers present. The script downloads missing header dependencies, runs the motion tests and builds `dist/DynamicTitleScreen.zip`.

```powershell
./build.ps1 -Ue4ssSource "C:/path/to/RE-UE4SS" -Ue4ssDll "C:/path/to/ue4ss/UE4SS.dll"
```
