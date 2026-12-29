# Dead Space 3 High-Framerate Physics & Stutter Fix (`DS3PhysicsFix`)

**English** | [简体中文](README_zh.md)

A lightweight, non-invasive 32-bit `dinput8.dll` proxy mod for **Dead Space 3 (PC)** that fixes two major high-framerate (>60 FPS) engine issues:

1. **Havok Physics Instability**: Prevents crates, items, corpses, and debris from violently launching or jittering on collision at 120 / 144 / 240 / 500+ FPS, while keeping crisp crate-smash impact and 100% compatibility with **Kinesis** and **Stasis**.
2. **High-FPS Movement Stutter (`SleepEx` Bug)**: Fixes the severe frame-pacing stutter that occurs when running uncapped at very high framerates (500–1000+ FPS).

---

## Detailed Installation Guide

### Step 1: Locate Your Dead Space 3 Game Folder
Find the folder containing `deadspace3.exe`:
- **Steam**: Right-click *Dead Space 3* in Steam → **Manage** → **Browse local files**
  (Default path: `...\SteamLibrary\steamapps\common\Dead Space 3\`)
- **EA App / Origin**: Open the game's properties → check **Install Location**
  (Default path: `C:\Program Files\EA Games\Dead Space 3\`)

### Step 2: Download & Copy the Mod Files
1. Download this repository (click the green **Code** button → **Download ZIP**, then extract it).
2. Open the extracted **`release/`** folder.
3. Copy **both** files into your Dead Space 3 root folder (right next to `deadspace3.exe`):
   - `dinput8.dll`
   - `DS3PhysicsFix.ini`

Your game directory should look like this:
```text
Dead Space 3\
├── deadspace3.exe
├── dinput8.dll          <-- copied from release/
├── DS3PhysicsFix.ini    <-- copied from release/
├── bigfile0.viv
└── ...
```

### Step 3: Recommended In-Game Graphics Settings
1. Launch **Dead Space 3**.
2. Go to **Settings → Visuals** and turn **V-Sync OFF**.
   - *Why?* Dead Space 3's built-in V-Sync is notoriously buggy and locks the game to 30 FPS.
   - If you want tear-free visuals or a custom FPS cap, enable V-Sync or Max Frame Rate in your **NVIDIA Control Panel**, **AMD Adrenalin**, or **RivaTuner (RTSS)** instead.

### Step 4: Verify the Mod Is Working
After launching the game and entering a level, a log file named **`DS3PhysicsFix.log`** will appear in the game folder. Open it with Notepad and check for:
```text
DS3PhysicsFix v2.2 (Sqrt SolverTau + StutterFix) initialized...
SUCCESS: Havok hkpWorld::stepDeltaTime (SolverTau Scaling) hook installed!
SUCCESS: High-FPS SleepEx stutter fix applied at 0x00B3D9D2 (32 C0 -> B0 01)!
Detected new hkpWorld (...): baseTau=0.6000, baseDamp=1.0000
Active stats after 300 frames: ...
```
Seeing those `SUCCESS` lines confirms both fixes are actively running.

### How to Uninstall
No original game files are ever modified. To uninstall completely, simply delete:
- `dinput8.dll`
- `DS3PhysicsFix.ini`
- `DS3PhysicsFix.log`

---

## Configuration (`DS3PhysicsFix.ini`)

You can edit `DS3PhysicsFix.ini` with Notepad to fine-tune the physics feel:

```ini
[PhysicsFix]
; Enable Havok high-FPS physics fix (1 = enabled, 0 = disabled)
Enabled = 1

; Fix the engine's high-FPS (>500 FPS) repeated-timestamp SleepEx(0, TRUE) stutter bug (1 = enabled, 0 = disabled)
FixHighFPSStutter = 1

; Reference FPS for Havok constraint solver tau scaling (recommended: 60)
PhysicsFPS = 60

; Minimum solver tau floor (0.02 - 0.60, default: 0.15)
; Raise this (e.g. 0.20 - 0.25) for stronger crate-smash / debris impact;
; lower it (e.g. 0.08 - 0.12) if items still jitter at 500+ FPS.
MinTau = 0.15

; Write diagnostic log to DS3PhysicsFix.log (1 = enabled, 0 = disabled)
EnableLog = 1
```

### Recommended Tuning Tips
- **120 – 240 FPS**: Default settings (`PhysicsFPS = 60`, `MinTau = 0.15`) work great out of the box.
- **500 – 1000+ FPS**: Keep `FixHighFPSStutter = 1`. If thrown crates feel slightly soft when smashing, raise `MinTau` to `0.20`–`0.25`; if small objects still jitter, lower `MinTau` to `0.10`–`0.12`.
- **Compatible with ReShade / DXVK / dgVoodoo2**: Because this mod proxies `dinput8.dll` rather than `d3d9.dll`, it does not conflict with graphics wrappers.

---

## Technical Details

- **Target Binary**: `deadspace3.exe` (32-bit x86, ImageBase `0x00400000`, no ASLR, Havok 6.5.0-r1).
- **DRM-Safe Runtime Hooking**: Waits on a background thread until EA Activation decrypts `.text` in memory, then verifies exact byte signatures before patching.
- **Havok SolverTau Scaling (`0x00B48D24` → `0x008AA3C0`)**:
  - Hooks `PhysicsManager::StepPhysics`'s call to `hkpWorld::stepDeltaTime(float dt)`.
  - Steps Havok **every single frame with the real `dt`** so Kinesis, Stasis, character controllers, and scripts never desync or diverge to `NaN`.
  - Dynamically adjusts `m_solverInfo.m_tau` (at `hkpWorld + 0x1C0`) via Havok's native `hkpSolverInfo::setTauAndDamping` (`0x008A9510`) using a square-root curve with a configurable floor:
    $$\tau_{\text{scaled}} = \max\left(\text{MinTau},\ \tau_{\text{base}} \cdot \sqrt{\min\left(1,\ \frac{\Delta t}{\Delta t_{\text{ref}}}\right)}\right)$$
- **High-FPS Stutter Patch (`0x00B3D9D2`)**:
  - In `GameEngine::Tick` (`0x00B3D980`), consecutive identical timestamps (>5 times in a row at 500+ FPS) cause `0x00B3D9D2` (`32 C0` / `xor al, al`) to return `FALSE`, sending the main loop (`0x0040E17D`) into `SleepEx(0, TRUE)`.
  - Patching `32 C0` → `B0 01` (`mov al, 1`) eliminates the stutter completely.

---

## Building from Source

Requires Python 3 with [`ziglang`](https://pypi.org/project/ziglang/) (`pip install ziglang`):

```bat
cd src
build.bat
```

This compiles `src/DS3PhysicsFix.cpp` + `src/dinput8.def` as a standalone 32-bit x86 Windows DLL (`-target x86-windows-gnu`) into `release/dinput8.dll` with zero external runtime dependencies.

---

## Repository Structure

```text
├── release/
│   ├── dinput8.dll          # Pre-built 32-bit proxy DLL
│   └── DS3PhysicsFix.ini    # Default configuration
├── src/
│   ├── DS3PhysicsFix.cpp    # Proxy + Havok SolverTau hook + Stutter fix
│   ├── dinput8.def          # DLL export definitions
│   └── build.bat            # One-click build script
├── LICENSE                  # MIT License
├── README.md                # English documentation
└── README_zh.md             # 简体中文说明文档
```
