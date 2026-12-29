# Dead Space 3 High-Framerate Physics Fix (`DS3PhysicsFix`)

Fixes high-framerate (>60 FPS) Havok physics instability in **Dead Space 3 (PC)** — preventing items, crates, corpses, and limbs from flying around erratically or clipping during collisions while keeping uncapped high-FPS rendering.

修复《死亡空间 3》PC 版在高帧率（>60 FPS）下的 Havok 物理引擎异常问题，解决物品、箱子、尸体在碰撞时到处乱飘/鬼畜的现象，同时保留高帧率画面渲染。

---

## Root Cause / 技术原理

*Dead Space 3* (`deadspace3.exe`, 32-bit x86, Havok 6.5.0-r1) passes the raw per-frame `deltaTime` directly into `hkpWorld::stepDeltaTime(float dt)` via `PhysicsManager::StepPhysics` (`0x00B48D10`, calling `0x008AA3C0` at `0x00B48D24`).

At high framerates (120 / 144 / 240+ FPS), `dt` becomes very small and `1/dt` grows proportionally, causing Havok's constraint solver penetration recovery impulses to explode on contact.

This mod acts as a lightweight 32-bit `dinput8.dll` proxy:
1. Forwards all DirectInput8 calls cleanly to the system `dinput8.dll`.
2. Waits until `deadspace3.exe`'s `.text` section is decrypted in memory at runtime and verifies the exact instruction signature at `0x00B48D20` (`C6 47 48 01 E8 97 16 D6 FF`).
3. Hooks `hkpWorld::stepDeltaTime` with a **fixed-timestep accumulator** (default `60 Hz` / `1/60s`, configurable in `DS3PhysicsFix.ini`), keeping Havok physics deterministic while rendering runs at full framerate.

---

## Installation / 安装方法

1. Copy both files from [`release/`](release/) into your **Dead Space 3** root folder (next to `deadspace3.exe`):
   - `dinput8.dll`
   - `DS3PhysicsFix.ini`
2. Turn **OFF** in-game VSync (the built-in VSync caps the game to 30 FPS).
3. Launch the game normally. A `DS3PhysicsFix.log` file will be created confirming the hook is active.

### Uninstall / 卸载
Simply delete `dinput8.dll`, `DS3PhysicsFix.ini`, and `DS3PhysicsFix.log`. No original game files are modified.

---

## Configuration / 配置说明 (`DS3PhysicsFix.ini`)

```ini
[PhysicsFix]
; Enable Havok high-FPS physics fix (1 = enabled, 0 = disabled)
Enabled = 1

; Target Havok physics simulation rate in Hz (recommended: 60; set 30 for original console physics)
PhysicsFPS = 60

; Maximum delta time allowed in a single physics step (seconds)
MaxStepTime = 0.05

; Write diagnostic log to DS3PhysicsFix.log (1 = enabled, 0 = disabled)
EnableLog = 1
```

---

## Building from Source / 从源码编译

Requires Python with [`ziglang`](https://pypi.org/project/ziglang/) (`pip install ziglang`):

```bat
cd src
build.bat
```

This compiles `src/DS3PhysicsFix.cpp` + `src/dinput8.def` as a 32-bit x86 Windows DLL (`-target x86-windows-gnu`) into `release/dinput8.dll` with zero external runtime dependencies.

---

## Repository Structure / 目录结构

```text
├── release/
│   ├── dinput8.dll          # Pre-built 32-bit proxy DLL
│   └── DS3PhysicsFix.ini    # Default configuration
├── src/
│   ├── DS3PhysicsFix.cpp    # Proxy + Havok fixed-timestep hook source
│   ├── dinput8.def          # DLL export definitions
│   └── build.bat            # Build script
├── LICENSE
└── README.md
```
