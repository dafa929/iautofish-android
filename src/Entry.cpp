#include <android/log.h>
__attribute__((constructor)) void OnModLoad() {
    __android_log_print(ANDROID_LOG_INFO, "iAutoFish", "Mod loaded!");
}
