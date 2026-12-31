// Talks to Juego.java, which shows the text field and the keyboard of Android.
#if defined(__ANDROID__)
#include "core/Keyboard.h"
#include <android_native_app_glue.h>
#include <jni.h>
extern "C" struct android_app* GetAndroidApp(void);  // raylib
static bool writing = false;
// The field takes the focus of the window; the game must not stop for that.
extern "C" bool ArenaKeepsRunning(void) { return writing; }
namespace ac {
namespace {
struct Java {
    JNIEnv* env{nullptr}; jobject game{nullptr}; jclass type{nullptr}; JavaVM* vm{nullptr};
    Java() {
        ANativeActivity* activity = GetAndroidApp()->activity; vm = activity->vm;
        if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) { if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) { env = nullptr; return; } }
        env->PushLocalFrame(16); game = activity->clazz; type = env->GetObjectClass(game);
    }
    ~Java() { if (!env) return; if (env->ExceptionCheck()) env->ExceptionClear(); env->PopLocalFrame(nullptr); }  // the thread of the game stays attached
    jmethodID Find(const char* name, const char* signature) { jmethodID id = env ? env->GetMethodID(type, name, signature) : nullptr; if (env && env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; } return id; }
};
}  // namespace
void OpenKeyboard(const std::string& text, bool code, int max, const std::string& hint) {
    Java java; if (jmethodID id = java.Find("escribir", "(Ljava/lang/String;ZILjava/lang/String;)V")) { writing = true; java.env->CallVoidMethod(java.game, id, java.env->NewStringUTF(text.c_str()), static_cast<jboolean>(code), static_cast<jint>(max), java.env->NewStringUTF(hint.c_str())); }
}
void SetKeyboardText(const std::string& read, const std::string& text) {
    Java java; if (jmethodID id = java.Find("cambiarTexto", "(Ljava/lang/String;Ljava/lang/String;)V")) java.env->CallVoidMethod(java.game, id, java.env->NewStringUTF(read.c_str()), java.env->NewStringUTF(text.c_str()));
}
KeyboardState ReadKeyboard(std::string& text) {
    Java java; const jmethodID state = java.Find("estadoTeclado", "()I"), read = java.Find("leerTexto", "()Ljava/lang/String;");
    if (!state || !read) { writing = false; return KeyboardState::Closed; }
    const int now = java.env->CallIntMethod(java.game, state);
    auto value = static_cast<jstring>(java.env->CallObjectMethod(java.game, read));
    if (value) if (const char* raw = java.env->GetStringUTFChars(value, nullptr)) { text = raw; java.env->ReleaseStringUTFChars(value, raw); }
    if (now != 1) writing = false;
    return now == 1 ? KeyboardState::Open : now == 2 ? KeyboardState::Done : KeyboardState::Closed;
}
void CloseKeyboard() { writing = false; Java java; if (jmethodID id = java.Find("cerrarTeclado", "()V")) java.env->CallVoidMethod(java.game, id); }
}  // namespace ac
#endif
