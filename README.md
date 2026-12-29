# Dead Space 3 High-Framerate Physics Fix (`DS3PhysicsFix`)

Fixes high-framerate (>60 FPS) Havok physics instability in **Dead Space 3 (PC)** — preventing items, crates, corpses, and limbs from flying around erratically or clipping during collisions while keeping uncapped high-FPS rendering and full Kinesis / character stability.

修复《死亡空间 3》PC 版在高帧率（>60 FPS）下的 Havok 物理引擎异常问题，解决物品、箱子、尸体在碰撞时到处乱飘/鬼畜的现象，同时保留高帧率画面渲染，并完全兼容念力（Kinesis）与角色控制。

---

## Root Cause & Fix / 技术原理

*Dead Space 3* (`deadspace3.exe`, 32-bit x86, Havok 6.5.0-r1) steps physics every frame via `PhysicsManager::StepPhysics` (`0x00B48D10`) calling `hkpWorld::stepDeltaTime(float dt)` (`0x008AA3C0`) at `0x00B48D24`.

In Havok's constraint solver (`hkpSolverInfo` at `hkpWorld + 0x1C0`), Baumgarte penetration recovery velocity scales as:

$$v_{\text{correction}} = \frac{\tau}{\Delta t} \cdot \text{penetration}$$

At high framerates (120 / 144 / 240+ FPS), `dt` shrinks and `1/dt` grows 2x–8x, causing contact recovery impulses to explode and launch objects across the room. Skipping physics steps is unsafe because Kinesis and keyframed/character controllers compute per-frame velocities from `frameDt`.

**v2.1 Solution (Dynamic SolverTau Scaling + High-FPS Stutter Fix):**
1. Forwards all DirectInput8 calls cleanly via a 32-bit `dinput8.dll` proxy.
2. Waits until `deadspace3.exe`'s `.text` section is decrypted in memory at runtime and verifies the exact instruction signatures.
3. **Havok Physics Fix**: Hooks `hkpWorld::stepDeltaTime` so Havok still steps **every single frame with the real `dt`** (preventing Kinesis/character desync or NaN), while dynamically scaling `m_solverInfo.m_tau = baseTau * min(1.0f, dt / refDt)` via Havok's own `hkpSolverInfo::setTauAndDamping` (`0x008A9510`). This keeps $\tau / \Delta t$ strictly constant at any framerate.
4. **High-FPS Stutter Fix (`FixHighFPSStutter`)**: At very high framerates (500–1000+ FPS), `GameEngine::Tick` (`0x00B3D980`) hits a repeated-timestamp guard (`0x00B3D9D2: 32 C0` / `xor al, al`) that forces the main loop into `SleepEx(0, TRUE)`, causing severe movement stuttering. Patching `0x00B3D9D2` to `B0 01` (`mov al, 1`) eliminates this stutter completely.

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

; Reference FPS for Havok constraint solver tau scaling (recommended: 60; set 30 for softer console-like collisions)
PhysicsFPS = 60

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
