# GTA1Plus

Modern comfort features for the original **Grand Theft Auto** (1997, Windows).  
ASI plugin, no game files changed.

## Supported versions

| Game | Status |
|---|---|
| `GTA.exe` 1.0.0.1 (1997, e.g. *Ready2Play*, also `GTA_Intro.exe`) | All features |
| `GTA_London.exe` (London 1969) | All except portrait colours |
| `GTA_London_1961.exe` (London 1961) | All except portrait colours |
| `Grand Theft Auto.exe` (Rockstar Classics, 2002, folder `WINO`) | All features |


## Install

Extract `GTA1Plus.zip` from the [latest release](https://github.com/randomcodegen/GTA1Plus_ap/releases/latest) into the game folder (next to `GTA.exe`). 

`dsound.dll` is a small loader for `scripts\*.asi`. Works with the Ready2Play CD-music fix (`winmm.dll`), unlike the Ultimate ASI Loader.

**Rockstar Classics**: if `WINO` already has the Ultimate ASI Loader (`ddraw.dll`, e.g. widescreen fix), only extract the `scripts` folder into `WINO`.

**Uninstall**: delete `dsound.dll` and the GTA1Plus files in `scripts`. Saves are in `scripts\GTA1Plus_saves`.

### Linux / Steam Deck

1. Wine ignores DLLs next to the game by default. Add this to the launch options in Steam:

   ```
   WINEDLLOVERRIDES="dsound,ddraw,winmm=n,b" %command%
   ```

2. "Error 257.426 Please run 'Settings' first": run `Settings.exe` once in the same Wine prefix and close it with *OK*. In Steam, set the shortcut's *Target* to `Settings.exe` for one start, then change it back.

## Features

**Menu and map**
- Pause menu (Esc) with city map: your position, mission targets, waypoints.
- GPS route to waypoint or mission target, plus direction arrow on screen.
- Round minimap (N), corner, size and zoom selectable. Moves aside for the game's HUD.
- Paint shops, bomb shops, car cranes and helicopters on the map.
- Missions on the map (off by default): phones, job cars, kill frenzies.
- Briefings: reread the last phone and pager messages.
- Progress page: score vs. target, missions, secrets, lives, multiplier.
- The game's own arrows and the crosshair can be hidden.

**Saves**
- One save per level and character, on foot, between missions.
- Autosave after each mission.
- Autoload popup on level start.
- Keeps mission progress, score, weapons, armour, position, crates, doors, mission cars and characters.

**Controls**
- Twin-stick: WASD + mouse aim, optional strafing and WASD driving.
- Xbox, PS4/PS5 and other pads, also in the main menu. Vibration (Xbox, PS4).
- Alt+F4 quits.

**Camera and picture**
- Look ahead with mouse or right stick.
- Steadier camera, no drifting or swaying.
- Smooth motion: extra frames between the game's 23 steps per second, up to your screen's refresh rate. Frame rate limit in the pause menu. Above 60 fps: set `maxgameticks=-1` and `maxfps=0` in `ddraw.ini` (R2P: also `launcher\_Files\ddraw.ini`). `GTA.exe` 1.0.0.1 only.
- Camera distance on foot and in vehicles, 50 to 450 %.
- Ground coirrectly drawn under bridges.
- Larger traffic range (optional): cars appear further off screen.
- 256-colour graphics of the DOS version (optional, off).
- Smooth textures like GTA2 (optional, off). Needs 32-bit colour.
- Tilted camera like *GTA Chinatown Wars* (prototype, off). Needs 32-bit colour.

**Gameplay**
- Health hearts below the score.
- Roll on the ground (jump) to put out fire. Burning no longer fails missions.
- Damage instead of instant death: pistol 35 %, machine gun 20 %, punch 10 %. Adjustable, 100/100/0 = original.
- Drive through trees, lamp posts and sign posts, like GTA2.
- Steering aid like GTA2: car straightens along the street. Gentle, medium, strong or off.
- Drive-by like *London 1961* (optional, off).
- Wanted level wears off like GTA2 (optional, off).
- Tank turret follows the crosshair (optional, off).
- Extra time for timed missions (optional).
- Quick retry after a failed mission.
- Keep multiplier when busted.
- Female characters in all languages.
- Player colours match the portrait (GTA1 only).

**Cut content** (GTA1 and Rockstar Classics)
- Trams in San Andreas: four trams, 19 stops with the game's unused stop sign.
- Firebomb: in some pistol and machine-gun crates (not in Archipelago games). Thrown at the crosshair location.
- Helicopter: four per city. Weapon keys climb and descend.

**Rockstar Classics extras** (`[Display]` in the INI)
- `FrameBuffer`: no flicker of half-drawn pictures.
- `ScaleMenu`: main menu enlarged to screen height.
- `HudScale`: game HUD enlarged at high resolutions (also in the pause menu).

## Controls

| Action | Keyboard / mouse | Controller (PS / Xbox) |
|---|---|---|
| Pause menu | Esc | Options / Start |
| Map | M | Share / Back |
| Minimap | N | R3 |
| Move / steer | WASD, arrows | Left stick, D-pad |
| Aim / look | Mouse | Right stick |
| Fire | Left click, Ctrl | R2 / RT, Circle / B |
| Accelerate / brake | W / S | R2 / L2 |
| Enter / exit vehicle | F, Enter | Triangle / Y |
| Jump / handbrake / roll | Space | Cross / A |
| Horn | Tab | Square / X |
| Switch weapon | Q / E, mouse wheel | L1 / R1 |

The game's own key settings keep working.

## Settings

Pause menu → "GTA1Plus options", saved to `scripts\GTA1Plus.ini` (all options and keys, explained in the file). Settings with * need a restart. Texts: `scripts\GTA1Plus_lang.ini` (English, German, French, Italian). A new section there, e.g. `[es]`, adds a language.

## Archipelago Support

Play GTA 1 in an [Archipelago](https://archipelago.gg) multiworld (`GTA.exe` 1.0.0.1 only).  
See the [setup guide](https://github.com/randomcodegen/GTA1Plus_ap/blob/main/apworld/gta1/docs/setup_en.md).

## Troubleshooting

- Log: `scripts\GTA1Plus.log` (partly German). First lines show if your version was recognised ("erkannt").
- Game won't start: remove `dsound.dll`, check if another mod uses that name.

## Building

You need Visual Studio 2022, CMake 3.24 or newer (in `PATH`) and [APCpp](https://github.com/randomcodegen/APCpp):

```
git clone --recursive https://github.com/randomcodegen/APCpp
```

Set the environment variable `APCPP_SOURCE_DIR` to that folder (default: `%USERPROFILE%\Documents\projects\APCpp`).  
The first build also builds APCpp.

Open `GTA1Plus.sln` and build **Release | x86**:
- `Release\GTA1Plus\GTA1Plus.asi` (mod)
- `Release\Loader\dsound.dll` (loader)

`tools\make-package.ps1` builds `dist\GTA1Plus`, `dist\GTA1Plus.zip` (with this README as `README.txt`) and `dist\gta1.apworld`. Game addresses: `src/gta1.cpp`.

**Testing aids**: empty file next to the ASI:
- `GTA1Plus.shot`: save next frame as BMP
- `GTA1Plus.burn` / `.douse`: set player on fire / put it out
- `GTA1Plus.rumble`: full vibration for one second
- `GTA1Plus.firebomb`: ten firebombs
- `GTA1Plus.heli`: helicopter two blocks east (numbers in file = angle and another car model)

`ShowInfo=1` in the INI shows debug info.

## Credits

GTA1Plus by MoeRonimoe.  
Archipelago support by Rando, with [APCpp](https://github.com/randomcodegen/APCpp) by N00byKing (LGPL 2.1).  
Library licenses: `scripts\GTA1Plus_licenses.txt` (source: `third_party/LICENSES.txt`).  
ASI conventions from the Ultimate ASI Loader by ThirteenAG.  
Grand Theft Auto (c) 1997 DMA Design / Rockstar Games. Fan project, not affiliated with Rockstar Games.
