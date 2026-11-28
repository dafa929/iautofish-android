#include <jni.h>
#include <android/log.h>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>

#define LOG_TAG "iAutoFish"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// State otomatis mancing
static bool g_shouldRecast = false;
static int g_recastTimer = 0;
static void* g_localPlayer = nullptr;

// Pointer fungsi asli dari libminecraftpe.so
static void (*orig_FishingHook_lerpMotion)(void* hook, void* deltaVec) = nullptr;
static void (*orig_Player_normalTick)(void* player) = nullptr;
static bool (*fn_GameMode_baseUseItem)(void* gameMode, void* itemStack) = nullptr;

// Helper ARM64 Inline Hook sederhana (16-byte trampoline: LDR X16, #8; BR X16; .quad target)
bool InstallArm64Hook(void* targetFunc, void* hookFunc, void** origBackup) {
    if (!targetFunc || !hookFunc) return false;

    size_t pageSize = sysconf(_SC_PAGESIZE);
    uintptr_t pageStart = reinterpret_cast<uintptr_t>(targetFunc) & ~(pageSize - 1);

    // Buat trampoline untuk memanggil fungsi asli
    void* trampoline = mmap(nullptr, pageSize, PROT_READ | PROT_WRITE | PROT_EXEC,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (trampoline == MAP_FAILED) return false;

    uint32_t* trampCode = reinterpret_cast<uint32_t*>(trampoline);
    // Salin 4 instruksi pertama (16 byte) dari fungsi asli ke trampoline
    memcpy(trampCode, targetFunc, 16);
    // Lompat kembali ke targetFunc + 16
    trampCode[4] = 0x58000050; // LDR X16, #8
    trampCode[5] = 0xD61F0200; // BR X16
    *reinterpret_cast<uintptr_t*>(&trampCode[6]) = reinterpret_cast<uintptr_t>(targetFunc) + 16;

    __builtin___clear_cache(reinterpret_cast<char*>(trampoline), reinterpret_cast<char*>(trampoline) + 32);
    *origBackup = trampoline;

    // Ubah izin memori fungsi target menjadi RWX lalu pasang lompatan ke hookFunc
    if (mprotect(reinterpret_cast<void*>(pageStart), pageSize, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        return false;
    }

    uint32_t* patch = reinterpret_cast<uint32_t*>(targetFunc);
    patch[0] = 0x58000050; // LDR X16, #8
    patch[1] = 0xD61F0200; // BR X16
    *reinterpret_cast<uintptr_t*>(&patch[2]) = reinterpret_cast<uintptr_t>(hookFunc);

    __builtin___clear_cache(reinterpret_cast<char*>(targetFunc), reinterpret_cast<char*>(targetFunc) + 16);
    return true;
}

void TriggerUseFishingRod(void* player) {
    if (!player || !fn_GameMode_baseUseItem) return;

    void* gameMode = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(player) + 0xB80);
    void* selectedItem = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(player) + 0xB98);

    if (gameMode && selectedItem) {
        fn_GameMode_baseUseItem(gameMode, selectedItem);
    }
}

void hook_FishingHook_lerpMotion(void* hook, void* deltaVec) {
    if (orig_FishingHook_lerpMotion) {
        orig_FishingHook_lerpMotion(hook, deltaVec);
    }
    if (!hook || !deltaVec) return;

    float* vel = reinterpret_cast<float*>(deltaVec);
    float dy = vel[1];

    if (dy < -0.05f && !g_shouldRecast) {
        LOGI("Ikan menyambar (dy=%.3f)! Menarik kail...", dy);
        if (g_localPlayer) {
            TriggerUseFishingRod(g_localPlayer);
            g_shouldRecast = true;
            g_recastTimer = 15;
        }
    }
}

void hook_Player_normalTick(void* player) {
    if (orig_Player_normalTick) {
        orig_Player_normalTick(player);
    }
    if (!player) return;

    g_localPlayer = player;

    if (g_shouldRecast) {
        if (g_recastTimer > 0) {
            g_recastTimer--;
        } else {
            LOGI("Melempar pancing kembali...");
            TriggerUseFishingRod(player);
            g_shouldRecast = false;
        }
    }
}

void InitHooks() {
    void* handle = dlopen("libminecraftpe.so", RTLD_NOLOAD);
    if (!handle) {
        handle = dlopen("libminecraftpe.so", RTLD_LAZY);
    }
    if (!handle) {
        LOGE("Gagal membuka libminecraftpe.so");
        return;
    }

    void* addrLerpMotion = dlsym(handle, "_ZN11FishingHook10lerpMotionERK4Vec3");
    void* addrNormalTick = dlsym(handle, "_ZN6Player10normalTickEv");
    void* addrBaseUseItem = dlsym(handle, "_ZN8GameMode11baseUseItemER9ItemStack");

    if (addrBaseUseItem) {
        fn_GameMode_baseUseItem = reinterpret_cast<bool (*)(void*, void*)>(addrBaseUseItem);
    }

    if (addrLerpMotion && InstallArm64Hook(addrLerpMotion, reinterpret_cast<void*>(hook_FishingHook_lerpMotion), reinterpret_cast<void**>(&orig_FishingHook_lerpMotion))) {
        LOGI("Hook FishingHook::lerpMotion aktif.");
    } else {
        LOGE("Symbol FishingHook::lerpMotion tidak ditemukan.");
    }

    if (addrNormalTick && InstallArm64Hook(addrNormalTick, reinterpret_cast<void*>(hook_Player_normalTick), reinterpret_cast<void**>(&orig_Player_normalTick))) {
        LOGI("Hook Player::normalTick aktif.");
    }
}

__attribute__((constructor))
void OnModLoad() {
    LOGI("Memuat iAutoFish Android...");
    InitHooks();
}
