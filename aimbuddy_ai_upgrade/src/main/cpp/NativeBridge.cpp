/**
 * NativeBridge.cpp - JNI bridge for AimBuddy with AI detection support
 * 
 * Compiles to libesp_native.so
 * Requires MNN (libMNN.so) for AI inference
 */

#include <jni.h>
#include <android/hardware_buffer.h>
#include <android/hardware_buffer_jni.h>
#include <android/log.h>
#include <vector>
#include <string>
#include <mutex>
#include <memory>

#include "AIDetector.hpp"
#include "FrameProcessor.hpp"
#include "TouchBackend.hpp"
#include "SettingsManager.hpp"

#define LOG_TAG "AimBuddy/NativeBridge"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// =============================================================================
// Global state
// =============================================================================
static std::unique_ptr<AIDetector> g_aiDetector;
static std::unique_ptr<FrameProcessor> g_frameProcessor;
static std::unique_ptr<TouchBackend> g_touchBackend;
static std::unique_ptr<SettingsManager> g_settings;
static std::mutex g_mutex;

// Java VM reference for callbacks
static JavaVM* g_jvm = nullptr;

// =============================================================================
// JNI Helper functions
// =============================================================================
static inline jfloatArray toJavaFloatArray(JNIEnv* env, const std::vector<float>& data) {
    if (data.empty()) return nullptr;
    jfloatArray arr = env->NewFloatArray(data.size());
    env->SetFloatArrayRegion(arr, 0, data.size(), data.data());
    return arr;
}

static inline std::string jstringToStdString(JNIEnv* env, jstring str) {
    if (!str) return "";
    const char* chars = env->GetStringUTFChars(str, nullptr);
    std::string result(chars);
    env->ReleaseStringUTFChars(str, chars);
    return result;
}

// =============================================================================
// Existing NativeBridge methods (preserved)
// =============================================================================

extern "C" JNIEXPORT jboolean JNICALL
Java_com_aimbuddy_NativeBridge_canReadModel(JNIEnv* env, jclass, jstring modelPath, jstring paramPath) {
    std::string model = jstringToStdString(env, modelPath);
    std::string param = jstringToStdString(env, paramPath);
    return FrameProcessor::canReadModel(model, param);
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_configureDisplay(JNIEnv*, jclass,
    jint w, jint h, jint orientation, jint rotation,
    jint density, jint fps, jint format) {
    FrameProcessor::configureDisplay(w, h, orientation, rotation, density, fps, format);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_aimbuddy_NativeBridge_isRunning(JNIEnv*, jclass) {
    return g_frameProcessor && g_frameProcessor->isRunning();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_aimbuddy_NativeBridge_loadModel(JNIEnv* env, jclass,
    jstring modelPath, jstring paramPath, jstring roles, jboolean endToEnd, jint inputSize) {
    
    std::string model = jstringToStdString(env, modelPath);
    std::string param = jstringToStdString(env, paramPath);
    std::string r = jstringToStdString(env, roles);
    
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_frameProcessor) {
        g_frameProcessor = std::make_unique<FrameProcessor>();
    }
    return g_frameProcessor->loadModel(model, param, r, endToEnd, inputSize);
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_loadSettings(JNIEnv* env, jclass, jstring path) {
    std::string p = jstringToStdString(env, path);
    if (g_settings) g_settings->load(p);
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_onFrame(JNIEnv* env, jclass, jobject hardwareBuffer, jlong timestamp) {
    AHardwareBuffer* buffer = AHardwareBuffer_fromHardwareBuffer(env, hardwareBuffer);
    if (buffer && g_frameProcessor) {
        g_frameProcessor->processFrame(buffer, timestamp);
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_onStopRequested(JNIEnv*, jclass) {
    if (g_frameProcessor) g_frameProcessor->requestStop();
    if (g_aiDetector) g_aiDetector->requestStop();
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_onStreamerModeChanged(JNIEnv*, jclass, jboolean enabled) {
    if (g_touchBackend) g_touchBackend->setStreamerMode(enabled);
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_resetSettings(JNIEnv*, jclass) {
    if (g_settings) g_settings->reset();
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_saveSettings(JNIEnv*, jclass) {
    if (g_settings) g_settings->save();
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_setDetectionRateLimit(JNIEnv*, jclass, jfloat fps) {
    if (g_frameProcessor) g_frameProcessor->setRateLimit(fps);
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_setSetting(JNIEnv* env, jclass, jstring key, jstring value) {
    std::string k = jstringToStdString(env, key);
    std::string v = jstringToStdString(env, value);
    if (g_settings) g_settings->set(k, v);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_aimbuddy_NativeBridge_settingsSnapshot(JNIEnv* env, jclass) {
    std::string snapshot = g_settings ? g_settings->snapshot() : "{}";
    return env->NewStringUTF(snapshot.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_shutdown(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_aiDetector.reset();
    g_frameProcessor.reset();
    g_touchBackend.reset();
    g_settings.reset();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_aimbuddy_NativeBridge_start(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_frameProcessor) g_frameProcessor = std::make_unique<FrameProcessor>();
    if (!g_touchBackend) g_touchBackend = std::make_unique<TouchBackend>();
    if (!g_settings) g_settings = std::make_unique<SettingsManager>();
    return g_frameProcessor->start();
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_stop(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_frameProcessor) g_frameProcessor->stop();
    if (g_touchBackend) g_touchBackend->stop();
}

extern "C" JNIEXPORT jint JNICALL
Java_com_aimbuddy_NativeBridge_touchBackend(JNIEnv*, jclass) {
    return g_touchBackend ? g_touchBackend->getBackendType() : 0;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_aimbuddy_NativeBridge_touchConnect(JNIEnv* env, jclass, jint port, jstring token) {
    std::string t = jstringToStdString(env, token);
    return g_touchBackend ? g_touchBackend->connect(port, t) : -1;
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_touchDisconnect(JNIEnv*, jclass) {
    if (g_touchBackend) g_touchBackend->disconnect();
}

extern "C" JNIEXPORT jint JNICALL
Java_com_aimbuddy_NativeBridge_touchStatus(JNIEnv*, jclass) {
    return g_touchBackend ? g_touchBackend->getStatus() : 0;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_aimbuddy_NativeBridge_usesColourDetection(JNIEnv*, jclass) {
    return g_frameProcessor && g_frameProcessor->usesColourDetection();
}

// =============================================================================
// NEW: AI Detection Methods
// =============================================================================

extern "C" JNIEXPORT jboolean JNICALL
Java_com_aimbuddy_NativeBridge_loadAIModel(JNIEnv* env, jclass,
    jstring modelPath, jstring paramPath, jint inputSize) {
    
    std::string model = jstringToStdString(env, modelPath);
    std::string param = jstringToStdString(env, paramPath);
    int size = static_cast<int>(inputSize);
    
    LOGD("Loading AI model: %s, param: %s, inputSize: %d", model.c_str(), param.c_str(), size);
    
    std::lock_guard<std::mutex> lock(g_mutex);
    
    #ifdef HAVE_MNN
    try {
        if (!g_aiDetector) {
            g_aiDetector = std::make_unique<AIDetector>();
        }
        bool success = g_aiDetector->loadModel(model, param, size);
        if (success) {
            LOGD("AI model loaded successfully");
        } else {
            LOGE("Failed to load AI model");
        }
        return success;
    } catch (const std::exception& e) {
        LOGE("Exception loading AI model: %s", e.what());
        return JNI_FALSE;
    }
    #else
    LOGE("MNN not compiled in - AI detection unavailable");
    return JNI_FALSE;
    #endif
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_aimbuddy_NativeBridge_aiDetect(JNIEnv* env, jclass,
    jobject hardwareBuffer, jlong timestamp) {
    
    AHardwareBuffer* buffer = AHardwareBuffer_fromHardwareBuffer(env, hardwareBuffer);
    if (!buffer) {
        LOGE("Invalid hardware buffer");
        return nullptr;
    }
    
    #ifdef HAVE_MNN
    if (!g_aiDetector || !g_aiDetector->isReady()) {
        return nullptr;
    }
    
    try {
        std::vector<Detection> detections = g_aiDetector->detect(buffer, timestamp);
        
        // Convert to flat float array: [x1, y1, x2, y2, conf, class_id, ...]
        std::vector<float> result;
        result.reserve(detections.size() * 6);
        
        for (const auto& det : detections) {
            result.push_back(det.x1);
            result.push_back(det.y1);
            result.push_back(det.x2);
            result.push_back(det.y2);
            result.push_back(det.confidence);
            result.push_back(static_cast<float>(det.classId));
        }
        
        return toJavaFloatArray(env, result);
    } catch (const std::exception& e) {
        LOGE("AI detection exception: %s", e.what());
        return nullptr;
    }
    #else
    return nullptr;
    #endif
}

extern "C" JNIEXPORT jint JNICALL
Java_com_aimbuddy_NativeBridge_aiGetInputSize(JNIEnv*, jclass) {
    #ifdef HAVE_MNN
    return g_aiDetector ? g_aiDetector->getInputSize() : 0;
    #else
    return 0;
    #endif
}

extern "C" JNIEXPORT jint JNICALL
Java_com_aimbuddy_NativeBridge_aiGetNumClasses(JNIEnv*, jclass) {
    #ifdef HAVE_MNN
    return g_aiDetector ? g_aiDetector->getNumClasses() : 0;
    #else
    return 0;
    #endif
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_aiSetConfidenceThreshold(JNIEnv*, jclass, jfloat threshold) {
    #ifdef HAVE_MNN
    if (g_aiDetector) g_aiDetector->setConfidenceThreshold(threshold);
    #endif
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_aiSetNMSThreshold(JNIEnv*, jclass, jfloat threshold) {
    #ifdef HAVE_MNN
    if (g_aiDetector) g_aiDetector->setNMSThreshold(threshold);
    #endif
}

extern "C" JNIEXPORT void JNICALL
Java_com_aimbuddy_NativeBridge_aiShutdown(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_aiDetector.reset();
}

// =============================================================================
// JNI_OnLoad - cache JavaVM
// =============================================================================
extern "C" JNIEXPORT jint JNICALL
JNI_OnLoad(JavaVM* vm, void* reserved) {
    g_jvm = vm;
    JNIEnv* env;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }
    return JNI_VERSION_1_6;
}
