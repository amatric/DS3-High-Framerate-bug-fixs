# 《死亡空间 3》高帧率物理与卡顿修复 Mod (`DS3PhysicsFix`)

[English](README.md) | **简体中文**

一个轻量、无侵入的 32 位 `dinput8.dll` 代理 Mod，专门解决 **《死亡空间 3》（Dead Space 3）PC 版**在高帧率（>60 FPS）下的两大引擎问题：

1. **Havok 物理乱飘修复**：彻底解决 120 / 144 / 240 / 500+ FPS 下物品、箱子、尸体碰撞后到处乱飞或剧烈抽搐的问题，同时保留箱子砸碎时的干脆冲击力，并 **100% 兼容念力（Kinesis）与静滞力场（Stasis）**。
2. **高帧率移动卡顿修复（`SleepEx` Bug）**：修复帧率极高（500–1000+ FPS）时移动画面一顿一顿、有明显掉帧感的问题。

---

## 详细安装教程

### 第一步：找到《死亡空间 3》游戏根目录
找到包含 `deadspace3.exe` 的文件夹：
- **Steam 版**：在 Steam 库中右键点击 *Dead Space 3* → **管理** → **浏览本地文件**
  （默认路径类似：`...\SteamLibrary\steamapps\common\Dead Space 3\`）
- **EA App / Origin 版**：在游戏属性中查看 **安装位置**
  （默认路径类似：`C:\Program Files\EA Games\Dead Space 3\`）

### 第二步：下载并复制 Mod 文件
1. 点击本页面右上角绿色的 **Code** 按钮 → **Download ZIP** 下载压缩包并解压。
2. 打开解压后的 **`release/`** 文件夹。
3. 将里面的**两个文件**一起复制到游戏根目录（与 `deadspace3.exe` 同级）：
   - `dinput8.dll`
   - `DS3PhysicsFix.ini`

放好后的游戏根目录结构应类似这样：
```text
Dead Space 3\
├── deadspace3.exe
├── dinput8.dll          <-- 从 release/ 复制进来
├── DS3PhysicsFix.ini    <-- 从 release/ 复制进来
├── bigfile0.viv
└── ...
```

### 第三步：推荐的游戏内画面设置
1. 正常启动 **《死亡空间 3》**。
2. 进入游戏设置：**选项 → 视频设置**，将 **垂直同步（V-Sync）关闭**。
   - **原因**：游戏自带的垂直同步存在 Bug，开启后会被强制锁在 30 帧。
   - 如果需要防画面撕裂或自定义锁帧，建议在 **NVIDIA 控制面板**、**AMD Adrenalin** 或 **RivaTuner (RTSS)** 中单独为 `deadspace3.exe` 开启垂直同步或设置帧率上限。

### 第四步：确认 Mod 已生效
启动游戏并进入游玩场景后，游戏根目录会自动生成一个 **`DS3PhysicsFix.log`** 日志文件。用记事本打开，如果看到以下内容即代表完全生效：
```text
DS3PhysicsFix v2.2 (Sqrt SolverTau + StutterFix) initialized...
SUCCESS: Havok hkpWorld::stepDeltaTime (SolverTau Scaling) hook installed!
SUCCESS: High-FPS SleepEx stutter fix applied at 0x00B3D9D2 (32 C0 -> B0 01)!
Detected new hkpWorld (...): baseTau=0.6000, baseDamp=1.0000
Active stats after 300 frames: ...
```

### 卸载方法
本 Mod **不会修改任何原版游戏文件**。如需卸载，直接删除游戏根目录下的以下文件即可恢复纯原版：
- `dinput8.dll`
- `DS3PhysicsFix.ini`
- `DS3PhysicsFix.log`

---

## 配置文件说明（`DS3PhysicsFix.ini`）

可以用记事本直接打开游戏根目录里的 `DS3PhysicsFix.ini` 按喜好微调：

```ini
[PhysicsFix]
; 是否启用 Havok 高帧率物理修复（1 = 开启，0 = 关闭）
Enabled = 1

; 是否启用高帧率（>500 FPS）重复时间戳 SleepEx 移动卡顿修复（1 = 开启，0 = 关闭）
FixHighFPSStutter = 1

; Havok 约束求解器刚度缩放的参考帧率（推荐：60）
PhysicsFPS = 60

; 求解器刚度下限 MinTau（范围 0.02 - 0.60，默认：0.15）
; 调高（如 0.20 - 0.25）可增强箱子砸碎/碎片飞溅的冲击力；
; 如果在 500+ FPS 下个别小物件仍有抖动，可适当调低（如 0.10 - 0.12）。
MinTau = 0.15

; 是否输出运行日志到 DS3PhysicsFix.log（1 = 开启，0 = 关闭）
EnableLog = 1
```

### 常见问题（FAQ）
- **Q：会和 ReShade / DXVK / dgVoodoo2 冲突吗？**
  A：不会。本 Mod 代理的是 `dinput8.dll`，不占用 `d3d9.dll`，可以放心共存。
- **Q：使用念力（Kinesis）或静滞力场（Stasis）会出 Bug 吗？**
  A：不会。Mod 每一帧都会用真实 `dt` 正常步进 Havok（不跳帧），念力抓取、角色控制以及静滞力场的减速/解冻计时全部保持原版一致。
- **Q：进游戏后没有生成 `DS3PhysicsFix.log` 怎么办？**
  A：请检查 `dinput8.dll` 是否放在了与 `deadspace3.exe` 同级的根目录，而不是子文件夹中；同时确认杀毒软件没有误删 `dinput8.dll`。

---

## 技术原理

- **目标程序**：`deadspace3.exe`（32 位 x86，固定基址 `0x00400000`，内置 Havok 6.5.0-r1 物理引擎）。
- **DRM 安全的运行时挂载**：后台线程等待 EA Activation 解密内存中的 `.text` 代码段并严格校验特征码后才应用内存补丁，不触碰原版 `.exe`。
- **Havok 动态刚度缩放（`0x00B48D24` → `0x008AA3C0`）**：
  - 拦截 `PhysicsManager::StepPhysics` 对 `hkpWorld::stepDeltaTime(float dt)` 的调用。
  - 每帧仍以真实 `dt` 步进物理世界，避免跳帧导致念力/角色速度积分超调发散为 `NaN`。
  - 通过 Havok 原生函数 `hkpSolverInfo::setTauAndDamping`（`0x008A9510`）动态调节 `hkpWorld + 0x1C0` 处的 `m_tau`：
    $$\tau_{\text{scaled}} = \max\left(\text{MinTau},\ \tau_{\text{base}} \cdot \sqrt{\min\left(1,\ \frac{\Delta t}{\Delta t_{\text{ref}}}\right)}\right)$$
    在抑制高帧率碰撞穿透冲量爆炸的同时，保持箱子碎裂与抛掷的打击感。
- **高帧率卡顿修复（`0x00B3D9D2`）**：
  - 在 `GameEngine::Tick`（`0x00B3D980`）中，当帧率超过 ~500 FPS 时，连续 6 帧时间戳相同会触发 `0x00B3D9D2`（`32 C0` / `xor al, al`）返回 `FALSE`，导致主循环（`0x0040E17D`）进入 `SleepEx(0, TRUE)` 挂起。
  - 将 `32 C0` 热修补为 `B0 01`（`mov al, 1`）即可彻底消除该卡顿。

---

## 从源码自行编译

需要安装 Python 3 与 [`ziglang`](https://pypi.org/project/ziglang/)（`pip install ziglang`）：

```bat
cd src
build.bat
```

脚本会自动使用 `-target x86-windows-gnu` 将 `src/DS3PhysicsFix.cpp` 和 `src/dinput8.def` 编译为无外部运行库依赖的 32 位 DLL，输出至 `release/dinput8.dll`。

---

## 仓库结构

```text
├── release/
│   ├── dinput8.dll          # 预编译好的 32 位代理 DLL
│   └── DS3PhysicsFix.ini    # 默认配置文件
├── src/
│   ├── DS3PhysicsFix.cpp    # 代理转发 + Havok 物理修复 + 卡顿修复源码
│   ├── dinput8.def          # DLL 导出表定义
│   └── build.bat            # 一键编译脚本
├── LICENSE                  # MIT 开源协议
├── README.md                # 英文说明文档
└── README_zh.md             # 简体中文说明文档
```
