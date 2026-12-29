#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// ============================================================================
// Configuration
// ============================================================================
static bool  g_enabled        = true;
static bool  g_fixStutter     = true;
static float g_refDt          = 1.0f / 60.0f;
static float g_minTau         = 0.15f;
static bool  g_enableLog      = true;
static char  g_modDir[MAX_PATH] = {0};

// ============================================================================
// Logging
// ============================================================================
static void LogMsg(const char* fmt, ...) {
    if (!g_enableLog) return;
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\DS3PhysicsFix.log", g_modDir);
    FILE* f = fopen(path, "a");
    if (!f) return;

    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fprintf(f, "\n");
    fclose(f);
}

static void LoadConfig() {
    char iniPath[MAX_PATH];
    snprintf(iniPath, sizeof(iniPath), "%s\\DS3PhysicsFix.ini", g_modDir);

    g_enableLog  = GetPrivateProfileIntA("PhysicsFix", "EnableLog", 1, iniPath) != 0;
    g_enabled    = GetPrivateProfileIntA("PhysicsFix", "Enabled", 1, iniPath) != 0;
    g_fixStutter = GetPrivateProfileIntA("PhysicsFix", "FixHighFPSStutter", 1, iniPath) != 0;

    // Reference FPS for Havok Baumgarte solver tau scaling (recommended: 60)
    int refFps = GetPrivateProfileIntA("PhysicsFix", "PhysicsFPS", 60, iniPath);
    if (refFps < 20) refFps = 20;
    if (refFps > 120) refFps = 120;
    g_refDt = 1.0f / static_cast<float>(refFps);

    // Minimum solver tau floor so smashed crates/debris keep crisp impact feel even at 500-1000 FPS
    char minTauBuf[64] = {0};
    GetPrivateProfileStringA("PhysicsFix", "MinTau", "0.15", minTauBuf, sizeof(minTauBuf), iniPath);
    float parsedMinTau = 0.15f;
    if (sscanf(minTauBuf, "%f", &parsedMinTau) == 1 && parsedMinTau >= 0.02f && parsedMinTau <= 0.60f) {
        g_minTau = parsedMinTau;
    }

    // Clear previous log on startup
    if (g_enableLog) {
        char logPath[MAX_PATH];
        snprintf(logPath, sizeof(logPath), "%s\\DS3PhysicsFix.log", g_modDir);
        FILE* f = fopen(logPath, "w");
        if (f) fclose(f);
    }

    LogMsg("DS3PhysicsFix v2.2 (Sqrt SolverTau + StutterFix) initialized. Enabled=%d, FixHighFPSStutter=%d, PhysicsFPS=%d (refDt=%.6fs), MinTau=%.3f",
           g_enabled ? 1 : 0, g_fixStutter ? 1 : 0, refFps, g_refDt, g_minTau);
}

// ============================================================================
// System dinput8.dll Proxy
// ============================================================================
static HMODULE g_realDInput8 = nullptr;

typedef HRESULT (WINAPI *DirectInput8Create_t)(HINSTANCE, DWORD, REFIID, LPVOID*, void*);
typedef HRESULT (WINAPI *DllCanUnloadNow_t)();
typedef HRESULT (WINAPI *DllGetClassObject_t)(REFCLSID, REFIID, LPVOID*);
typedef HRESULT (WINAPI *DllRegisterServer_t)();
typedef HRESULT (WINAPI *DllUnregisterServer_t)();

static DirectInput8Create_t  pDirectInput8Create  = nullptr;
static DllCanUnloadNow_t     pDllCanUnloadNow     = nullptr;
static DllGetClassObject_t   pDllGetClassObject   = nullptr;
static DllRegisterServer_t   pDllRegisterServer   = nullptr;
static DllUnregisterServer_t pDllUnregisterServer = nullptr;

static bool LoadRealDInput8() {
    if (g_realDInput8) return true;
    char sysDir[MAX_PATH];
    UINT len = GetSystemDirectoryA(sysDir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH - 16) return false;

    char dllPath[MAX_PATH];
    snprintf(dllPath, sizeof(dllPath), "%s\\dinput8.dll", sysDir);
    g_realDInput8 = LoadLibraryA(dllPath);
    if (!g_realDInput8) return false;

    pDirectInput8Create  = reinterpret_cast<DirectInput8Create_t>(GetProcAddress(g_realDInput8, "DirectInput8Create"));
    pDllCanUnloadNow     = reinterpret_cast<DllCanUnloadNow_t>(GetProcAddress(g_realDInput8, "DllCanUnloadNow"));
    pDllGetClassObject   = reinterpret_cast<DllGetClassObject_t>(GetProcAddress(g_realDInput8, "DllGetClassObject"));
    pDllRegisterServer   = reinterpret_cast<DllRegisterServer_t>(GetProcAddress(g_realDInput8, "DllRegisterServer"));
    pDllUnregisterServer = reinterpret_cast<DllUnregisterServer_t>(GetProcAddress(g_realDInput8, "DllUnregisterServer"));
    return true;
}

extern "C" {
HRESULT WINAPI Proxy_DirectInput8Create(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID* ppvOut, void* punkOuter) {
    if (!LoadRealDInput8() || !pDirectInput8Create) return E_FAIL;
    return pDirectInput8Create(hinst, dwVersion, riidltf, ppvOut, punkOuter);
}

HRESULT WINAPI Proxy_DllCanUnloadNow() {
    if (!LoadRealDInput8() || !pDllCanUnloadNow) return S_FALSE;
    return pDllCanUnloadNow();
}

HRESULT WINAPI Proxy_DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    if (!LoadRealDInput8() || !pDllGetClassObject) return CLASS_E_CLASSNOTAVAILABLE;
    return pDllGetClassObject(rclsid, riid, ppv);
}

HRESULT WINAPI Proxy_DllRegisterServer() {
    if (!LoadRealDInput8() || !pDllRegisterServer) return E_FAIL;
    return pDllRegisterServer();
}

HRESULT WINAPI Proxy_DllUnregisterServer() {
    if (!LoadRealDInput8() || !pDllUnregisterServer) return E_FAIL;
    return pDllUnregisterServer();
}
} // extern "C"

// ============================================================================
// Havok hkpWorld::stepDeltaTime + hkpSolverInfo::setTauAndDamping Hook
//
// deadspace3.exe (ImageBase 0x00400000, no ASLR):
//   0x00b48d10: PhysicsManager::StepPhysics(float dt)
//   0x00b48d20: C6 47 48 01       mov byte ptr [edi + 0x48], 1
//   0x00b48d24: E8 97 16 D6 FF    call 0x008aa3c0  ; hkpWorld::stepDeltaTime(float dt)
//
//   hkpWorld + 0x1c0: hkpSolverInfo m_solverInfo
//     +0x04: float m_tau
//     +0x08: float m_damping
//   0x008a9510: void __thiscall hkpSolverInfo::setTauAndDamping(float tau, float damping)
//
// Why SolverTau Scaling instead of skipping stepDeltaTime:
//   Skipping physics frames desyncs Havok from per-frame Kinesis / keyframe /
//   character velocity calculations (vel = deltaPos / frameDt), causing overshoot
//   and NaN positions (character disappearing when using Kinesis).
//   Instead, we step Havok EVERY frame with the real dt, and dynamically scale
//   m_solverInfo.m_tau = baseTau * min(1.0f, dt / refDt) so that the Baumgarte
//   penetration recovery velocity (tau / dt) stays constant regardless of FPS!
// ============================================================================
static constexpr uintptr_t ADDR_SIGNATURE        = 0x00b48d20;
static constexpr uintptr_t ADDR_CALL_SITE        = 0x00b48d24;
static constexpr uintptr_t ADDR_STEP_ORIG        = 0x008aa3c0;
static constexpr uintptr_t ADDR_SET_TAU_DAMPING  = 0x008a9510;
static constexpr uintptr_t OFFSET_SOLVER_INFO    = 0x1c0;

// High-FPS repeated-timestamp SleepEx(0, TRUE) stutter guard in GameEngine::Tick (+0xc8):
//   0x00b3d9cc: 89 81 E0 0A 00 00   mov dword ptr [ecx + 0xae0], eax
//   0x00b3d9d2: 32 C0               xor al, al  --> patched to B0 01 (mov al, 1)
//   0x00b3d9d4: C3                  ret
static constexpr uintptr_t ADDR_STUTTER_SIG      = 0x00b3d9cc;
static constexpr uintptr_t ADDR_STUTTER_PATCH    = 0x00b3d9d2;
static const uint8_t EXPECTED_STUTTER_BYTES[9] = {
    0x89, 0x81, 0xE0, 0x0A, 0x00, 0x00,
    0x32, 0xC0,
    0xC3
};

static const uint8_t EXPECTED_BYTES[9] = {
    0xC6, 0x47, 0x48, 0x01,       // mov byte ptr [edi + 0x48], 1
    0xE8, 0x97, 0x16, 0xD6, 0xFF  // call 0x008aa3c0
};

typedef int  (__attribute__((thiscall)) *StepDeltaTimeFn)(void* world, float dt);
typedef void (__attribute__((thiscall)) *SetTauAndDampingFn)(void* solverInfo, float tau, float damping);

static const StepDeltaTimeFn    OrigStepDeltaTime = reinterpret_cast<StepDeltaTimeFn>(ADDR_STEP_ORIG);
static const SetTauAndDampingFn SetTauAndDamping  = reinterpret_cast<SetTauAndDampingFn>(ADDR_SET_TAU_DAMPING);

static void*    g_lastWorld   = nullptr;
static float    g_baseTau     = 0.6f;
static float    g_baseDamp    = 1.0f;
static bool     g_baseValid   = false;
static uint64_t g_totalCalls  = 0;
static bool     g_loggedStats = false;

static int __attribute__((thiscall)) HookedStepDeltaTime(void* world, float dt) {
    if (g_enabled && world != nullptr && dt > 0.0f && dt < 0.25f) {
        uint8_t* solverInfo = reinterpret_cast<uint8_t*>(world) + OFFSET_SOLVER_INFO;

        if (world != g_lastWorld) {
            g_lastWorld = world;
            float tau  = *reinterpret_cast<float*>(solverInfo + 0x04);
            float damp = *reinterpret_cast<float*>(solverInfo + 0x08);
            if (tau >= 0.05f && tau <= 2.0f && damp >= 0.05f && damp <= 2.0f) {
                g_baseTau   = tau;
                g_baseDamp  = damp;
                g_baseValid = true;
                LogMsg("Detected new hkpWorld (0x%08X): baseTau=%.4f, baseDamp=%.4f",
                       static_cast<unsigned>(reinterpret_cast<uintptr_t>(world)), g_baseTau, g_baseDamp);
            } else {
                g_baseValid = false;
                LogMsg("WARNING: Unexpected solverInfo values at hkpWorld (0x%08X): tau=%.4f, damp=%.4f",
                       static_cast<unsigned>(reinterpret_cast<uintptr_t>(world)), tau, damp);
            }
        }

        if (g_baseValid) {
            float ratio = dt / g_refDt;
            if (ratio > 1.0f) ratio = 1.0f;
            // Use sqrt curve so high-FPS collisions don't explode, while thrown/smashed crates keep crisp impact energy
            float scale = sqrtf(ratio);
            float scaledTau = g_baseTau * scale;
            if (scaledTau < g_minTau) scaledTau = g_minTau;

            SetTauAndDamping(solverInfo, scaledTau, g_baseDamp);

            g_totalCalls++;
            if (!g_loggedStats && g_totalCalls >= 300) {
                g_loggedStats = true;
                LogMsg("Active stats after %llu frames: last_dt=%.5fs (%.1f FPS), scaledTau=%.4f (baseTau=%.4f, damp=%.4f)",
                       g_totalCalls, dt, (dt > 0.0f ? 1.0f / dt : 0.0f), scaledTau, g_baseTau, g_baseDamp);
            }
        }
    }

    return OrigStepDeltaTime(world, dt);
}

static bool IsMemoryReadable(uintptr_t addr, size_t size) {
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == 0) {
        return false;
    }
    if (mbi.State != MEM_COMMIT) return false;
    DWORD p = mbi.Protect & 0xFF;
    bool readable = (p == PAGE_READONLY || p == PAGE_READWRITE ||
                     p == PAGE_EXECUTE_READ || p == PAGE_EXECUTE_READWRITE ||
                     p == PAGE_WRITECOPY || p == PAGE_EXECUTE_WRITECOPY);
    if (!readable) return false;
    uintptr_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return (addr + size) <= regionEnd;
}

static DWORD WINAPI InitThread(LPVOID) {
    LoadConfig();
    if (!g_enabled && !g_fixStutter) {
        LogMsg("All fixes disabled in INI; exiting hook thread.");
        return 0;
    }

    LogMsg("Waiting for deadspace3.exe .text section to be decrypted...");
    bool found = false;
    for (int attempt = 0; attempt < 2400; ++attempt) {
        if (IsMemoryReadable(ADDR_SIGNATURE, sizeof(EXPECTED_BYTES))) {
            if (memcmp(reinterpret_cast<const void*>(ADDR_SIGNATURE), EXPECTED_BYTES, sizeof(EXPECTED_BYTES)) == 0) {
                found = true;
                break;
            }
        }
        Sleep(25);
    }

    if (!found) {
        LogMsg("ERROR: Timed out waiting for signature at 0x%08X. Patches not applied.", static_cast<unsigned>(ADDR_SIGNATURE));
        return 0;
    }

    if (g_enabled) {
        LogMsg("Signature verified at 0x%08X! Patching call at 0x%08X -> HookedStepDeltaTime (0x%08X)...",
               static_cast<unsigned>(ADDR_SIGNATURE),
               static_cast<unsigned>(ADDR_CALL_SITE),
               static_cast<unsigned>(reinterpret_cast<uintptr_t>(&HookedStepDeltaTime)));

        DWORD oldProt = 0;
        if (!VirtualProtect(reinterpret_cast<LPVOID>(ADDR_CALL_SITE), 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
            LogMsg("ERROR: VirtualProtect failed for physics hook (err=%lu).", GetLastError());
        } else {
            uintptr_t hookAddr = reinterpret_cast<uintptr_t>(&HookedStepDeltaTime);
            int32_t relOffset = static_cast<int32_t>(hookAddr - (ADDR_CALL_SITE + 5));
            *reinterpret_cast<uint8_t*>(ADDR_CALL_SITE) = 0xE8;
            *reinterpret_cast<int32_t*>(ADDR_CALL_SITE + 1) = relOffset;

            DWORD tmpProt = 0;
            VirtualProtect(reinterpret_cast<LPVOID>(ADDR_CALL_SITE), 5, oldProt, &tmpProt);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<LPCVOID>(ADDR_CALL_SITE), 5);
            LogMsg("SUCCESS: Havok hkpWorld::stepDeltaTime (SolverTau Scaling) hook installed!");
        }
    }

    if (g_fixStutter) {
        if (IsMemoryReadable(ADDR_STUTTER_SIG, sizeof(EXPECTED_STUTTER_BYTES)) &&
            memcmp(reinterpret_cast<const void*>(ADDR_STUTTER_SIG), EXPECTED_STUTTER_BYTES, sizeof(EXPECTED_STUTTER_BYTES)) == 0) {
            DWORD oldProt = 0;
            if (VirtualProtect(reinterpret_cast<LPVOID>(ADDR_STUTTER_PATCH), 2, PAGE_EXECUTE_READWRITE, &oldProt)) {
                *reinterpret_cast<uint8_t*>(ADDR_STUTTER_PATCH)     = 0xB0; // mov al, 1
                *reinterpret_cast<uint8_t*>(ADDR_STUTTER_PATCH + 1) = 0x01;
                DWORD tmpProt = 0;
                VirtualProtect(reinterpret_cast<LPVOID>(ADDR_STUTTER_PATCH), 2, oldProt, &tmpProt);
                FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<LPCVOID>(ADDR_STUTTER_PATCH), 2);
                LogMsg("SUCCESS: High-FPS SleepEx stutter fix applied at 0x%08X (32 C0 -> B0 01)!", static_cast<unsigned>(ADDR_STUTTER_PATCH));
            } else {
                LogMsg("ERROR: VirtualProtect failed for stutter fix (err=%lu).", GetLastError());
            }
        } else {
            LogMsg("WARNING: Stutter guard signature at 0x%08X did not match; skipped.", static_cast<unsigned>(ADDR_STUTTER_SIG));
        }
    }

    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);

        GetModuleFileNameA(hModule, g_modDir, MAX_PATH);
        char* lastSlash = strrchr(g_modDir, '\\');
        if (lastSlash) *lastSlash = '\0';

        LoadRealDInput8();
        HANDLE hThread = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    } else if (ul_reason_for_call == DLL_PROCESS_DETACH) {
        if (g_realDInput8) {
            FreeLibrary(g_realDInput8);
            g_realDInput8 = nullptr;
        }
    }
    return TRUE;
}
