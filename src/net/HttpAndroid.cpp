// HttpURLConnection through JNI: the certificates and the proxy are the phone's.
#if defined(__ANDROID__)
#include "net/Http.h"
#include <android_native_app_glue.h>
#include <jni.h>
extern "C" struct android_app* GetAndroidApp(void);  // raylib
namespace ac::net {
namespace {
int Run(JNIEnv* env, const std::string& address, const std::string* body, int silence, const std::function<bool(const char*, size_t)>& data) {
    auto failed = [env] { if (!env->ExceptionCheck()) return false; env->ExceptionClear(); return true; };
    jclass urlClass = env->FindClass("java/net/URL"), http = env->FindClass("java/net/HttpURLConnection"), input = env->FindClass("java/io/InputStream"), output = env->FindClass("java/io/OutputStream");
    if (failed() || !urlClass || !http || !input || !output) return 0;
    jobject url = env->NewObject(urlClass, env->GetMethodID(urlClass, "<init>", "(Ljava/lang/String;)V"), env->NewStringUTF(address.c_str()));
    if (failed()) return 0;
    jobject link = env->CallObjectMethod(url, env->GetMethodID(urlClass, "openConnection", "()Ljava/net/URLConnection;"));
    if (failed() || !link) return 0;
    const jmethodID header = env->GetMethodID(http, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    env->CallVoidMethod(link, env->GetMethodID(http, "setConnectTimeout", "(I)V"), 8000);
    env->CallVoidMethod(link, env->GetMethodID(http, "setReadTimeout", "(I)V"), silence * 1000);
    env->CallVoidMethod(link, env->GetMethodID(http, "setUseCaches", "(Z)V"), JNI_FALSE);
    env->CallVoidMethod(link, header, env->NewStringUTF("User-Agent"), env->NewStringUTF("ArenaColiseum"));
    env->CallVoidMethod(link, header, env->NewStringUTF("Accept-Encoding"), env->NewStringUTF("identity"));  // no waiting for a full block
    int status = 0;
    const jmethodID disconnect = env->GetMethodID(http, "disconnect", "()V");
    if (failed()) return 0;
    if (body) {
        env->CallVoidMethod(link, env->GetMethodID(http, "setDoOutput", "(Z)V"), JNI_TRUE);
        env->CallVoidMethod(link, env->GetMethodID(http, "setFixedLengthStreamingMode", "(I)V"), static_cast<jint>(body->size()));
        jobject out = env->CallObjectMethod(link, env->GetMethodID(http, "getOutputStream", "()Ljava/io/OutputStream;"));
        if (failed() || !out) { env->CallVoidMethod(link, disconnect); failed(); return 0; }
        jbyteArray bytes = env->NewByteArray(static_cast<jsize>(body->size()));
        env->SetByteArrayRegion(bytes, 0, static_cast<jsize>(body->size()), reinterpret_cast<const jbyte*>(body->data()));
        env->CallVoidMethod(out, env->GetMethodID(output, "write", "([B)V"), bytes);
        if (!failed()) { env->CallVoidMethod(out, env->GetMethodID(output, "close", "()V")); failed(); }
    }
    status = env->CallIntMethod(link, env->GetMethodID(http, "getResponseCode", "()I"));
    if (failed()) status = 0;
    if (status == 200) {
        jobject in = env->CallObjectMethod(link, env->GetMethodID(http, "getInputStream", "()Ljava/io/InputStream;"));
        const jmethodID read = env->GetMethodID(input, "read", "([B)I");
        if (!failed() && in) {
            jbyteArray buffer = env->NewByteArray(2048); char piece[2048];
            for (;;) {
                const int count = env->CallIntMethod(in, read, buffer);
                if (failed() || count < 0) break;
                env->GetByteArrayRegion(buffer, 0, count, reinterpret_cast<jbyte*>(piece));
                if (!data(piece, static_cast<size_t>(count))) break;
            }
        }
    }
    env->CallVoidMethod(link, disconnect); failed();
    return status;
}
}  // namespace

int HttpRequest(const std::string& url, const std::string* body, int silence, const std::function<bool(const char*, size_t)>& data) {
    android_app* app = GetAndroidApp(); JNIEnv* env = nullptr;
    if (!app || !app->activity) return 0;
    JavaVM* vm = app->activity->vm;
    const bool attached = vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK;
    if (!attached && vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return 0;
    int status = 0;
    if (env->PushLocalFrame(48) == 0) { status = Run(env, url, body, silence, data); env->PopLocalFrame(nullptr); }
    if (!attached) vm->DetachCurrentThread();
    return status;
}
}  // namespace ac::net
#endif
