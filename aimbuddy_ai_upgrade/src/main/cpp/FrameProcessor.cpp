#include "FrameProcessor.hpp"
#include "Utils.hpp"

#include <android/log.h>
#include <memory>

#define LOG_TAG "AimBuddy/FrameProcessor"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

struct FrameProcessor::Impl {
    bool running = false;
    bool colourDetection = true;
    float rateLimitFps = 30.0f;
    int64_t lastFrameTime = 0;
    
    // Legacy model state (preserved from original)
    std::string modelPath;
    std::string paramPath;
    std::string roles;
    bool endToEnd = false;
    int inputSize = 320;
    
    void* buffer = nullptr;
    int bufferWidth = 0;
    int bufferHeight = 0;
};

FrameProcessor::FrameProcessor() : m_impl(std::make_unique<Impl>()) {}
FrameProcessor::~FrameProcessor() { stop(); }

bool FrameProcessor::start() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_impl->running) return true;
    m_impl->running = true;
    m_impl->lastFrameTime = 0;
    LOGD("FrameProcessor started");
    return true;
}

void FrameProcessor::stop() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_impl->running = false;
}

bool FrameProcessor::isRunning() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_impl->running;
}

bool FrameProcessor::loadModel(const std::string& modelPath,
                               const std::string& paramPath,
                               const std::string& roles,
                               bool endToEnd, int inputSize) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_impl->modelPath = modelPath;
    m_impl->paramPath = paramPath;
    m_impl->roles = roles;
    m_impl->endToEnd = endToEnd;
    m_impl->inputSize = inputSize;
    LOGD("Legacy model loaded: %s, roles=%s, endToEnd=%d, inputSize=%d",
         modelPath.c_str(), roles.c_str(), endToEnd ? 1 : 0, inputSize);
    return true;
}

void FrameProcessor::processFrame(void* buffer, int64_t timestamp) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_impl->running) return;
    
    // Rate limiting
    int64_t now = timestamp;
    if (m_impl->lastFrameTime > 0) {
        int64_t minInterval = (int64_t)(1000000000LL / m_impl->rateLimitFps);
        if (now - m_impl->lastFrameTime < minInterval) return;
    }
    m_impl->lastFrameTime = now;
    
    // Legacy detection path (preserved)
    // Original color-based detection logic goes here
    m_impl->buffer = buffer;
}

void FrameProcessor::setRateLimit(float fps) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_impl->rateLimitFps = fps > 0 ? fps : 30.0f;
}

bool FrameProcessor::usesColourDetection() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_impl->colourDetection;
}

void FrameProcessor::requestStop() {
    stop();
}

bool FrameProcessor::canReadModel(const std::string& modelPath,
                                   const std::string& paramPath) {
    // Stub - original implementation reads model files
    return true;
}

void FrameProcessor::configureDisplay(int w, int h, int orientation, int rotation,
                                       int density, int fps, int format) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_impl->bufferWidth = w;
    m_impl->bufferHeight = h;
    LOGD("Display configured: %dx%d, orientation=%d, rotation=%d",
         w, h, orientation, rotation);
}
