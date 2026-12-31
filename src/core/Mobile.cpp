// What a phone needs before the game starts: a folder with the sounds.
#include "core/Mobile.h"
#if defined(__ANDROID__)
#include <android_native_app_glue.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
extern "C" struct android_app* GetAndroidApp(void);  // raylib
static int rows = 0;
extern "C" int ArenaRows(void) { return rows; }  // asked when the window opens (mobile/CMakeLists.txt)
namespace ac {
void ScreenRows(int wanted) { rows = wanted; }
int SteadyRate() {
    ANativeActivity* activity = GetAndroidApp()->activity; JNIEnv* env = nullptr; float hertz = 60;
    if (activity->vm->AttachCurrentThread(&env, nullptr) == JNI_OK && env) {
        env->PushLocalFrame(8);
        const jclass kind = env->GetObjectClass(activity->clazz);
        const jmethodID manager = env->GetMethodID(kind, "getWindowManager", "()Landroid/view/WindowManager;");
        const jobject windows = env->CallObjectMethod(activity->clazz, manager);
        if (windows && !env->ExceptionCheck()) {
            const jobject display = env->CallObjectMethod(windows, env->GetMethodID(env->FindClass("android/view/WindowManager"), "getDefaultDisplay", "()Landroid/view/Display;"));
            if (display && !env->ExceptionCheck()) hertz = env->CallFloatMethod(display, env->GetMethodID(env->FindClass("android/view/Display"), "getRefreshRate", "()F"));
        }
        if (env->ExceptionCheck()) { env->ExceptionClear(); hertz = 60; }
        env->PopLocalFrame(nullptr); activity->vm->DetachCurrentThread();
    }
    if (!(hertz > 30 && hertz < 300)) hertz = 60;
    int every = 1; while (hertz / static_cast<float>(every + 1) >= 58) ++every;
    return static_cast<int>(hertz / static_cast<float>(every)) + 2;  // a little above, so that the screen sets the pace
}
namespace {
std::string Asset(AAssetManager* assets, const std::string& name) {
    std::string bytes; AAsset* file = AAssetManager_open(assets, name.c_str(), AASSET_MODE_STREAMING); if (!file) return bytes;
    char piece[16384]; for (int n; (n = AAsset_read(file, piece, sizeof(piece))) > 0;) bytes.append(piece, static_cast<size_t>(n));
    AAsset_close(file); return bytes;
}
}  // namespace
// The files inside an APK are not real files: copy them to the folder of the
// app, which also becomes the current one, so paths work as they do on a PC.
void PrepareMobile() {
    ANativeActivity* activity = GetAndroidApp()->activity;
    if (chdir(activity->internalDataPath) != 0) return;
    std::istringstream list(Asset(activity->assetManager, "lista.txt")); std::string name;
    while (std::getline(list, name)) {
        if (name.empty()) continue;
        AAsset* file = AAssetManager_open(activity->assetManager, name.c_str(), AASSET_MODE_STREAMING); if (!file) continue;
        const auto size = static_cast<uintmax_t>(AAsset_getLength64(file)); AAsset_close(file);
        std::error_code ec; if (std::filesystem::file_size(name, ec) == size && !ec) continue;
        std::filesystem::create_directories(std::filesystem::path(name).parent_path(), ec);
        const std::string bytes = Asset(activity->assetManager, name); std::ofstream(name, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
}
}  // namespace ac
#endif
