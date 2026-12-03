/**
 * AIDetector.cpp - MNN-based AI detector for AimBuddy
 * 
 * Build with MNN shared library from Alibaba.
 * Download prebuilt MNN: https://github.com/alibaba/MNN/releases
 */

#include "AIDetector.hpp"
#include "Utils.hpp"

#include <MNN/ImageProcess.hpp>
#include <MNN/Interpreter.hpp>
#include <MNN/Tensor.hpp>
#include <MNN/Session.hpp>
#include <MNN/MNNDefine.h>

#include <android/hardware_buffer.h>
#include <android/hardware_buffer_jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/log.h>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <memory>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>

#define LOG_TAG "AimBuddy/AIDetector"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

struct AIDetector::Impl {
    #ifdef HAVE_MNN
    std::shared_ptr<MNN::Interpreter> interpreter;
    MNN::Session* session = nullptr;
    MNN::Tensor* inputTensor = nullptr;
    MNN::CV::ImageProcess::Config config;
    std::shared_ptr<MNN::CV::ImageProcess> pretreat;
    #endif
    
    int inputSize = 320;
    int numClasses = 80;
    float confThreshold = 0.5f;
    float nmsThreshold = 0.45f;
    int maxDetections = 100;
    std::vector<std::string> classNames;
    bool stopRequested = false;
    
    // Output tensor info
    int outputCount = 0;
    std::vector<int> outputShape;
};

// =============================================================================
// Helper: Non-Maximum Suppression
// =============================================================================
static float IoU(float x1, float y1, float x2, float y2,
                 float x1b, float y1b, float x2b, float y2b) {
    float inter_x1 = std::max(x1, x1b);
    float inter_y1 = std::max(y1, y1b);
    float inter_x2 = std::min(x2, x2b);
    float inter_y2 = std::min(y2, y2b);
    float inter_w = std::max(0.0f, inter_x2 - inter_x1);
    float inter_h = std::max(0.0f, inter_y2 - inter_y1);
    float inter = inter_w * inter_h;
    float area1 = (x2 - x1) * (y2 - y1);
    float area2 = (x2b - x1b) * (y2b - y1b);
    float uni = area1 + area2 - inter;
    return uni > 0 ? inter / uni : 0.0f;
}

static void nms(std::vector<Detection>& dets, float iouThresh, int maxDet) {
    std::sort(dets.begin(), dets.end(),
              [](const Detection& a, const Detection& b) {
                  return a.confidence > b.confidence;
              });
    
    std::vector<Detection> result;
    std::vector<bool> suppressed(dets.size(), false);
    
    for (size_t i = 0; i < dets.size(); ++i) {
        if (suppressed[i]) continue;
        result.push_back(dets[i]);
        if ((int)result.size() >= maxDet) break;
        
        for (size_t j = i + 1; j < dets.size(); ++j) {
            if (suppressed[j]) continue;
            if (dets[i].classId != dets[j].classId) continue;
            if (IoU(dets[i].x1, dets[i].y1, dets[i].x2, dets[i].y2,
                    dets[j].x1, dets[j].y1, dets[j].x2, dets[j].y2) > iouThresh) {
                suppressed[j] = true;
            }
        }
    }
    dets = result;
}

// =============================================================================
// AIDetector implementation
// =============================================================================
AIDetector::AIDetector()
    : m_impl(std::make_unique<Impl>()) {}

AIDetector::~AIDetector() {
    stopRequested = true;
}

bool AIDetector::loadModel(const std::string& modelPath,
                           const std::string& paramPath,
                           int inputSize) {
    m_impl->inputSize = inputSize;
    
    #ifdef HAVE_MNN
    // Load class names from param file if provided
    if (!paramPath.empty()) {
        std::ifstream f(paramPath);
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty()) m_impl->classNames.push_back(line);
        }
        m_impl->numClasses = (int)m_impl->classNames.size();
        if (m_impl->numClasses == 0) m_impl->numClasses = 80;
    }
    
    // Create interpreter
    m_impl->interpreter = MNN::Interpreter::createFromFile(modelPath.c_str());
    if (!m_impl->interpreter) {
        LOGE("Failed to create MNN interpreter from %s", modelPath.c_str());
        return false;
    }
    
    // Session config
    MNN::ScheduleConfig scheduleConfig;
    scheduleConfig.type = MNN_FORWARD_AUTO;  // NPU/GPU/CPU auto selection
    
    MNN::BackendConfig backendConfig;
    backendConfig.precision = MNN::BackendConfig::Precision_Low;  // FP16 for speed
    backendConfig.power = MNN::BackendConfig::Power_High;
    scheduleConfig.backendConfig = &backendConfig;
    
    m_impl->session = m_impl->interpreter->createSession(scheduleConfig);
    if (!m_impl->session) {
        LOGE("Failed to create MNN session");
        return false;
    }
    
    // Get input tensor
    m_impl->inputTensor = m_impl->interpreter->getSessionInput(m_impl->session, nullptr);
    if (!m_impl->inputTensor) {
        LOGE("Failed to get input tensor");
        return false;
    }
    
    // Get output count
    std::vector<Tensor*> outputs;
    m_impl->interpreter->getSessionOutputAll(m_impl->session, outputs);
    m_impl->outputCount = (int)outputs.size();
    
    // Setup image preprocessing
    MNN::CV::ImageProcess::Config config;
    config.filterType = MNN::CV::BILINEAR;
    config.wrap = MNN::CV::ZERO;
    config.sourceFormat = MNN::CV::RGB;
    config.destFormat = MNN::CV::RGB;
    
    // Mean/std for YOLO-style models (ImageNet normalization)
    const float mean[3] = {0.485f * 255.0f, 0.456f * 255.0f, 0.406f * 255.0f};
    const float std[3]  = {1.0f / (0.229f * 255.0f), 1.0f / (0.224f * 255.0f), 1.0f / (0.225f * 255.0f)};
    memcpy(config.mean, mean, sizeof(mean));
    memcpy(config.normal, std, sizeof(std));
    
    m_impl->pretreat = MNN::CV::ImageProcess::create(config);
    if (!m_impl->pretreat) {
        LOGE("Failed to create ImageProcess");
        return false;
    }
    
    LOGD("AI model loaded: inputSize=%d, numClasses=%d, outputs=%d",
         inputSize, m_impl->numClasses, m_impl->outputCount);
    
    return true;
    #else
    LOGE("MNN not available - AI detection disabled");
    return false;
    #endif
}

std::vector<Detection> AIDetector::detect(AHardwareBuffer* buffer, int64_t timestamp) {
    std::vector<Detection> results;
    
    if (m_impl->stopRequested) return results;
    
    #ifdef HAVE_MNN
    if (!m_impl->interpreter || !m_impl->session || !m_impl->inputTensor || !m_impl->pretreat) {
        return results;
    }
    
    // Lock buffer
    int32_t stride = 0;
    uint8_t* data = nullptr;
    int ret = AHardwareBuffer_lock(buffer, AHARDWAREBUFFER_USAGE_CPU_READ, -1, nullptr, (void**)&data);
    if (ret != 0) {
        LOGE("Failed to lock hardware buffer: %d", ret);
        return results;
    }
    
    // Convert AHardwareBuffer to MNN tensor via ImageProcess
    // Get buffer dimensions from the AHardwareBuffer
    AHardwareBuffer_Desc desc;
    AHardwareBuffer_describe(buffer, &desc);
    int width = desc.width;
    int height = desc.height;
    
    // Create MNN tensor for input (NHWC format)
    MNN::Tensor inputTensor(m_impl->inputTensor->getShape(), m_impl->inputTensor->getType(),
                            m_impl->inputTensor->getDimensionType());
    
    // Preprocess: resize + normalize + NHWC->NCHW
    MNN::CV::ImageProcess::Config config;
    config.filterType = MNN::CV::BILINEAR;
    config.wrap = MNN::CV::ZERO;
    config.sourceFormat = MNN::CV::RGB;
    config.destFormat = MNN::CV::RGB;
    const float mean[3] = {0.485f * 255.0f, 0.456f * 255.0f, 0.406f * 255.0f};
    const float std[3]  = {1.0f / (0.229f * 255.0f), 1.0f / (0.224f * 255.0f), 1.0f / (0.225f * 255.0f)};
    memcpy(config.mean, mean, sizeof(mean));
    memcpy(config.normal, std, sizeof(std));
    
    auto pretreat = MNN::CV::ImageProcess::create(config);
    pretreat->setMatrix(
        0, 0, // no rotation
        m_impl->inputTensor->width(), m_impl->inputTensor->height(),
        width, height);
    
    pretreat->convert(data, width, height, width * 3, inputTensor);
    
    // Copy to session input
    m_impl->inputTensor->copyFromHostTensor(&inputTensor);
    
    // Run inference
    auto start = std::chrono::high_resolution_clock::now();
    m_impl->interpreter->runSession(m_impl->session);
    auto end = std::chrono::high_resolution_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    LOGD("AI inference: %lld ms", ms);
    
    // Get outputs and parse detections
    std::vector<MNN::Tensor*> outputTensors;
    m_impl->interpreter->getSessionOutputAll(m_impl->session, outputTensors);
    
    for (auto* output : outputTensors) {
        // Assume output format: [batch, num_dets, 6] or [batch, 6+num_classes, num_dets]
        // Parse based on common YOLO output layout
        const float* data = output->host<float>();
        int numElements = output->elementSize();
        
        // Parse detections: [x1, y1, x2, y2, conf, class_id] per detection
        // This is model-dependent; adjust for your specific model output format
        int numDets = output->shape()[1];  // Adjust based on actual output shape
        
        for (int i = 0; i < numDets && results.size() < m_impl->maxDetections; ++i) {
            int offset = i * 6;
            if (offset + 5 >= numElements) break;
            
            float x1 = data[offset];
            float y1 = data[offset + 1];
            float x2 = data[offset + 2];
            float y2 = data[offset + 3];
            float conf = data[offset + 4];
            int cls = (int)data[offset + 5];
            
            if (conf < m_impl->confThreshold) continue;
            
            results.emplace_back(x1, y1, x2, y2, conf, cls);
        }
    }
    
    // Apply NMS
    nms(results, m_impl->nmsThreshold, m_impl->maxDetections);
    
    // Unlock buffer
    AHardwareBuffer_unlock(buffer);
    
    #else
    (void)buffer;
    (void)timestamp;
    #endif
    
    return results;
}

void AIDetector::setConfidenceThreshold(float threshold) {
    m_impl->confThreshold = threshold;
}

void AIDetector::setNMSThreshold(float threshold) {
    m_impl->nmsThreshold = threshold;
}

void AIDetector::setMaxDetections(int maxDet) {
    m_impl->maxDetections = maxDet;
}

void AIDetector::requestStop() {
    m_impl->stopRequested = true;
}
