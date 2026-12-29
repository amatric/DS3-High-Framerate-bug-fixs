#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// ============================================================================
// Configuration
// ============================================================================
static bool  g_enabled   = true;
static float g_fixedStep = 1.0f / 60.0f;
static float g_maxStep   = 0.05f;
static bool  g_enableLog = true;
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

    g_enableLog = GetPrivateProfileIntA("PhysicsFix", "EnableLog", 1, iniPath) != 0;
    g_enabled   = GetPrivateProfileIntA("PhysicsFix", "Enabled", 1, iniPath) != 0;

    int fps = GetPrivateProfileIntA("PhysicsFix", "PhysicsFPS", 60, iniPath);
    if (fps < 20) fps = 20;
    if (fps > 120) fps = 120;
    g_fixedStep = 1.0f / static_cast<float>(fps);

    char maxBuf[64] = {0};
    GetPrivateProfileStringA("PhysicsFix", "MaxStepTime", "0.05", maxBuf, sizeof(maxBuf), iniPath);
    float parsedMax = 0.05f;
    if (sscanf(maxBuf, "%f", &parsedMax) == 1 && parsedMax >= g_fixedStep && parsedMax <= 0.25f) {
        g_maxStep = parsedMax;
    }

    // Clear previous log on startup
    if (g_enableLog) {
        char logPath[MAX_PATH];
        snprintf(logPath, sizeof(logPath), "%s\\DS3PhysicsFix.log", g_modDir);
        FILE* f = fopen(logPath, "w");
        if (f) fclose(f);
    }

    LogMsg("DS3PhysicsFix initialized. Enabled=%d, PhysicsFPS=%d (fixedStep=%.6fs), MaxStepTime=%.4fs",
           g_enabled ? 1 : 0, fps, g_fixedStep, g_maxStep);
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
// Havok hkpWorld::stepDeltaTime Hook
//
// deadspace3.exe (ImageBase 0x00400000, no ASLR):
//   0x00b48d10: PhysicsManager::StepPhysics(float dt)
//   0x00b48d20: C6 47 48 01       mov byte ptr [edi + 0x48], 1
//   0x00b48d24: E8 97 16 D6 FF    call 0x008aa3c0  ; hkpWorld::stepDeltaTime(float dt)
// ============================================================================
static constexpr uintptr_t ADDR_SIGNATURE    = 0x00b48d20;
static constexpr uintptr_t ADDR_CALL_SITE    = 0x00b48d24;
static constexpr uintptr_t ADDR_STEP_ORIG    = 0x008aa3c0;

static const uint8_t EXPECTED_BYTES[9] = {
    0xC6, 0x47, 0x48, 0x01,       // mov byte ptr [edi + 0x48], 1
    0xE8, 0x97, 0x16, 0xD6, 0xFF  // call 0x008aa3c0
};

typedef int (__attribute__((thiscall)) *StepDeltaTimeFn)(void* world, float dt);
static const StepDeltaTimeFn OrigStepDeltaTime = reinterpret_cast<StepDeltaTimeFn>(ADDR_STEP_ORIG);

static void*    g_lastWorld     = nullptr;
static float    g_accumulator   = 0.0f;
static uint64_t g_totalCalls    = 0;
static uint64_t g_executedSteps = 0;
static uint64_t g_skippedSteps  = 0;
static bool     g_loggedStats   = false;

static int __attribute__((thiscall)) HookedStepDeltaTime(void* world, float dt) {
    if (!g_enabled || dt <= 0.0f || dt > 0.25f) {
        return OrigStepDeltaTime(world, dt);
    }

    if (world != g_lastWorld) {
        g_lastWorld = world;
        g_accumulator = 0.0f;
    }

    g_totalCalls++;

    // Log a one-time confirmation after 300 frames so user can verify it's active
    if (!g_loggedStats && g_totalCalls >= 300) {
        g_loggedStats = true;
        LogMsg("Active stats after %llu frames: executed=%llu, skipped=%llu, last_dt=%.5fs (%.1f FPS)",
               g_totalCalls, g_executedSteps, g_skippedSteps, dt, (dt > 0.0f ? 1.0f / dt : 0.0f));
    }

    // If running at or below target PhysicsFPS, run normal step (flushing any tiny remainder)
    if (dt >= g_fixedStep) {
        float step = g_accumulator + dt;
        if (step > g_maxStep) step = g_maxStep;
        g_accumulator = 0.0f;
        g_executedSteps++;
        return OrigStepDeltaTime(world, step);
    }

    // High FPS path: accumulate dt and step Havok at fixed timestep (e.g. 1/60s)
    g_accumulator += dt;
    if (g_accumulator >= g_fixedStep) {
        g_accumulator -= g_fixedStep;
        if (g_accumulator > g_fixedStep * 2.0f) {
            g_accumulator = 0.0f;
        }
        g_executedSteps++;
        return OrigStepDeltaTime(world, g_fixedStep);
    }

    // Intermediate high-FPS render frame: skip Havok step, return HK_STEP_RESULT_SUCCESS (0)
    g_skippedSteps++;
    return 0;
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
    if (!g_enabled) {
        LogMsg("PhysicsFix disabled in INI; exiting hook thread.");
        return 0;
    }

    LogMsg("Waiting for deadspace3.exe .text section to be decrypted...");
    bool found = false;
    for (int attempt = 0; attempt < 2400; ++attempt) { // up to 60 seconds
        if (IsMemoryReadable(ADDR_SIGNATURE, sizeof(EXPECTED_BYTES))) {
            if (memcmp(reinterpret_cast<const void*>(ADDR_SIGNATURE), EXPECTED_BYTES, sizeof(EXPECTED_BYTES)) == 0) {
                found = true;
                break;
            }
        }
        Sleep(25);
    }

    if (!found) {
        LogMsg("ERROR: Timed out waiting for signature at 0x%08X. Patch not applied.", static_cast<unsigned>(ADDR_SIGNATURE));
        return 0;
    }

    LogMsg("Signature verified at 0x%08X! Patching call at 0x%08X -> HookedStepDeltaTime (0x%08X)...",
           static_cast<unsigned>(ADDR_SIGNATURE),
           static_cast<unsigned>(ADDR_CALL_SITE),
           static_cast<unsigned>(reinterpret_cast<uintptr_t>(&HookedStepDeltaTime)));

    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<LPVOID>(ADDR_CALL_SITE), 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
        LogMsg("ERROR: VirtualProtect failed (err=%lu).", GetLastError());
        return 0;
    }

    uintptr_t hookAddr = reinterpret_cast<uintptr_t>(&HookedStepDeltaTime);
    int32_t relOffset = static_cast<int32_t>(hookAddr - (ADDR_CALL_SITE + 5));
    *reinterpret_cast<uint8_t*>(ADDR_CALL_SITE) = 0xE8;
    *reinterpret_cast<int32_t*>(ADDR_CALL_SITE + 1) = relOffset;

    DWORD tmpProt = 0;
    VirtualProtect(reinterpret_cast<LPVOID>(ADDR_CALL_SITE), 5, oldProt, &tmpProt);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<LPCVOID>(ADDR_CALL_SITE), 5);

    LogMsg("SUCCESS: Havok hkpWorld::stepDeltaTime hook installed!");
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
