#include <jni.h>
#include <android/log.h>
#include <cstdint>
#include <cmath>
#include <dlfcn.h>
#include "Gloss.h"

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

// Helper memicu klik kanan / gunakan item (tarik & lempar pancing)
void TriggerUseFishingRod(void* player) {
    if (!player || !fn_GameMode_baseUseItem) return;

    // Offset pointer GameMode & SelectedItem disesuaikan dengan struct Player 1.26.70.26
    // Catatan: gunakan symbol lookup atau offset hasil dump libminecraftpe.so 1.26.70.26
    void* gameMode = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(player) + 0xB80);
    void* selectedItem = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(player) + 0xB98);

    if (gameMode && selectedItem) {
        fn_GameMode_baseUseItem(gameMode, selectedItem);
    }
}

// Hook saat gerakan pelampung (FishingHook) diperbarui oleh server
void hook_FishingHook_lerpMotion(void* hook, void* deltaVec) {
    orig_FishingHook_lerpMotion(hook, deltaVec);
    if (!hook || !deltaVec) return;

    // Struktur Vec3 { float x, y, z; }
    float* vel = reinterpret_cast<float*>(deltaVec);
    float dy = vel[1];

    // Ikan menyambar ditandai dengan tarikan ke bawah yang tajam pada sumbu Y
    if (dy < -0.05f && !g_shouldRecast) {
        LOGI("Ikan menyambar (dy=%.3f)! Menarik kail...", dy);
        if (g_localPlayer) {
            TriggerUseFishingRod(g_localPlayer); // Tarik pancing
            g_shouldRecast = true;
            g_recastTimer = 15; // Tunggu 15 tick (~0.75 detik) sebelum lempar ulang
        }
    }
}

// Hook setiap tick pemain untuk menghitung jeda lempar ulang
void hook_Player_normalTick(void* player) {
    orig_Player_normalTick(player);
    if (!player) return;

    g_localPlayer = player;

    if (g_shouldRecast) {
        if (g_recastTimer > 0) {
            g_recastTimer--;
        } else {
            LOGI("Melempar pancing kembali...");
            TriggerUseFishingRod(player); // Lempar ulang pancing
            g_shouldRecast = false;
        }
    }
}

// Inisialisasi Hook saat libminecraftpe.so sudah dimuat di memori
void InitHooks() {
    GlossInit(true);
    GHandle handle = GlossOpen("libminecraftpe.so");
    if (!handle) {
        LOGE("Gagal membuka handle libminecraftpe.so");
        return;
    }

    // Symbol mangled standar Itanium C++ ABI di Minecraft Bedrock Android (arm64-v8a)
    uintptr_t addrLerpMotion = GlossSymbol(handle, "_ZN11FishingHook10lerpMotionERK4Vec3");
    uintptr_t addrNormalTick = GlossSymbol(handle, "_ZN6Player10normalTickEv");
    uintptr_t addrBaseUseItem = GlossSymbol(handle, "_ZN8GameMode11baseUseItemER9ItemStack");

    if (addrBaseUseItem) {
        fn_GameMode_baseUseItem = reinterpret_cast<bool (*)(void*, void*)>(addrBaseUseItem);
    }

    if (addrLerpMotion) {
        GlossHook(reinterpret_cast<void*>(addrLerpMotion),
                  reinterpret_cast<void*>(hook_FishingHook_lerpMotion),
                  reinterpret_cast<void**>(&orig_FishingHook_lerpMotion));
        LOGI("Hook FishingHook::lerpMotion terpasang.");
    } else {
        LOGE("Symbol FishingHook::lerpMotion tidak ditemukan (perlu signature scan untuk 1.26.70.26).");
    }

    if (addrNormalTick) {
        GlossHook(reinterpret_cast<void*>(addrNormalTick),
                  reinterpret_cast<void*>(hook_Player_normalTick),
                  reinterpret_cast<void**>(&orig_Player_normalTick));
        LOGI("Hook Player::normalTick terpasang.");
    }
}

__attribute__((constructor))
void OnModLoad() {
    LOGI("Memulai inisialisasi iAutoFish Android 1.26.70.26...");
    InitHooks();
}
