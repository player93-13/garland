// Тонкий мост к C API projectM. Все вызовы идут из потока с текущим EGL-контекстом.
#include <jni.h>

#include <algorithm>
#include <string>
#include <vector>

#include <projectM-4/projectM.h>

namespace {

struct Milk {
    projectm_handle projectm = nullptr;
    std::string error;
    std::vector<float> samples;
};

Milk* fromHandle(jlong handle) {
    return reinterpret_cast<Milk*>(handle);
}

void onSwitchFailed(const char*, const char* message, void* userData) {
    const char* text = message != nullptr ? message : "";
    static_cast<Milk*>(userData)->error = *text != '\0' ? text : "неизвестная ошибка";
}

} // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_garland_milk_probe_ProjectM_create(JNIEnv*, jobject, jint width, jint height, jint fps) {
    projectm_handle projectm = projectm_create();
    if (projectm == nullptr) {
        return 0;
    }
    auto* milk = new Milk;
    milk->projectm = projectm;
    projectm_set_preset_switch_failed_event_callback(projectm, onSwitchFailed, milk);
    projectm_set_window_size(projectm, static_cast<size_t>(width), static_cast<size_t>(height));
    projectm_set_fps(projectm, fps);
    projectm_set_aspect_correction(projectm, true);
    projectm_set_hard_cut_enabled(projectm, false);
    projectm_set_soft_cut_duration(projectm, 2.0);
    return reinterpret_cast<jlong>(milk);
}

// Возвращает текст ошибки или null. Байты, а не String: пресеты бывают в latin-1.
extern "C" JNIEXPORT jstring JNICALL
Java_garland_milk_probe_ProjectM_load(JNIEnv* env, jobject, jlong handle, jbyteArray data, jboolean smooth) {
    Milk* milk = fromHandle(handle);
    std::string preset(static_cast<size_t>(env->GetArrayLength(data)), '\0');
    env->GetByteArrayRegion(data, 0, static_cast<jsize>(preset.size()),
                            reinterpret_cast<jbyte*>(preset.data()));
    milk->error.clear();
    projectm_load_preset_data(milk->projectm, preset.c_str(), smooth == JNI_TRUE);
    return milk->error.empty() ? nullptr : env->NewStringUTF(milk->error.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_garland_milk_probe_ProjectM_render(JNIEnv* env, jobject, jlong handle, jfloatArray window) {
    Milk* milk = fromHandle(handle);
    // Буфер projectM короче нашего окна, отдаём только самые свежие сэмплы.
    const jsize size = env->GetArrayLength(window);
    const jsize count = std::min<jsize>(size, static_cast<jsize>(projectm_pcm_get_max_samples()));
    milk->samples.resize(static_cast<size_t>(count));
    env->GetFloatArrayRegion(window, size - count, count, milk->samples.data());
    projectm_pcm_add_float(milk->projectm, milk->samples.data(), static_cast<unsigned int>(count),
                           PROJECTM_MONO);
    projectm_opengl_render_frame(milk->projectm);
}

extern "C" JNIEXPORT void JNICALL
Java_garland_milk_probe_ProjectM_destroy(JNIEnv*, jobject, jlong handle) {
    Milk* milk = fromHandle(handle);
    projectm_destroy(milk->projectm);
    delete milk;
}
