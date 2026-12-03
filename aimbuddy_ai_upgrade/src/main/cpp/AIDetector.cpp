/**
 * AIDetector.cpp - MNN-based AI detector for AimBuddy
 * Simplified for broad MNN version compatibility.
 */

#include "AIDetector.hpp"
#include "Utils.hpp"

#include <MNN/Interpreter.hpp>
#include <MNN/Session.hpp>
#include <MNN/Tensor.hpp>
#include <MNN/ImageProcess.hpp>

#include <android/hardware_buffer.h>
#include <android/log.h>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <fstream>

#define LOG_TAG "AimBuddy/AIDetector"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

struct AIDetector::Impl {
    std::shared_ptr<MNN::Interpreter> interpreter;
    MNN::Session* session = nullptr;
    MNN::Tensor* inputTensor = nullptr;
    std::shared_ptr<MNN::CV::ImageProcess> pretreat;

    int inputSize = 320;
    int numClasses = 80;
    float confThreshold = 0.5f;
    float nmsThreshold = 0.45f;
    int maxDetections = 100;
    std::vector<std::string> classNames;
    bool stopRequested = false;
};

// IoU for NMS
static float iou(float x1, float y1, float x2, float y2,
                 float x1b, float y1b, float x2b, float y2b) {
    float ix1 = std::max(x1, x1b), iy1 = std::max(y1, y1b);
    float ix2 = std::min(x2, x2b), iy2 = std::min(y2, y2b);
    float iw = std::max(0.0f, ix2 - ix1), ih = std::max(0.0f, iy2 - iy1);
    float inter = iw * ih;
    float a1 = (x2 - x1) * (y2 - y1), a2 = (x2b - x1b) * (y2b - y1b);
    float uni = a1 + a2 - inter;
    return uni > 0 ? inter / uni : 0.0f;
}

static void applyNMS(std::vector<Detection>& dets, float iouThresh, int maxDet) {
    std::sort(dets.begin(), dets.end(),
              [](const Detection& a, const Detection& b) {
                  return a.confidence > b.confidence;
              });
    std::vector<Detection> out;
    std::vector<bool> sup(dets.size(), false);
    for (size_t i = 0; i < dets.size(); ++i) {
        if (sup[i]) continue;
        out.push_back(dets[i]);
        if ((int)out.size() >= maxDet) break;
        for (size_t j = i + 1; j < dets.size(); ++j) {
            if (sup[j] || dets[i].classId != dets[j].classId) continue;
            if (iou(dets[i].x1, dets[i].y1, dets[i].x2, dets[i].y2,
                    dets[j].x1, dets[j].y1, dets[j].x2, dets[j].y2) > iouThresh)
                sup[j] = true;
        }
    }
    dets = out;
}

AIDetector::AIDetector() : m_impl(std::make_unique<Impl>()) {}
AIDetector::~AIDetector() { m_impl->stopRequested = true; }

bool AIDetector::loadModel(const std::string& modelPath,
                           const std::string& paramPath,
                           int inputSize) {
    m_impl->inputSize = inputSize;

    #ifdef HAVE_MNN
    if (!paramPath.empty()) {
        std::ifstream f(paramPath);
        std::string line;
        while (std::getline(f, line))
            if (!line.empty()) m_impl->classNames.push_back(line);
        if (!m_impl->classNames.empty())
            m_impl->numClasses = (int)m_impl->classNames.size();
    }

    m_impl->interpreter = MNN::Interpreter::createFromFile(modelPath.c_str());
    if (!m_impl->interpreter) {
        LOGE("Failed to create interpreter: %s", modelPath.c_str());
        return false;
    }

    MNN::ScheduleConfig cfg;
    cfg.type = MNN_FORWARD_AUTO;
    m_impl->session = m_impl->interpreter->createSession(cfg);
    if (!m_impl->session) {
        LOGE("Failed to create session");
        return false;
    }

    m_impl->inputTensor = m_impl->interpreter->getSessionInput(m_impl->session, nullptr);
    if (!m_impl->inputTensor) {
        LOGE("Failed to get input tensor");
        return false;
    }

    MNN::CV::ImageProcess::Config pc;
    pc.filterType = MNN::CV::BILINEAR;
    pc.wrap = MNN::CV::ZERO;
    pc.sourceFormat = MNN::CV::RGB;
    pc.destFormat = MNN::CV::RGB;
    const float mean[3] = {0.485f*255, 0.456f*255, 0.406f*255};
    const float norm[3] = {1/(0.229f*255), 1/(0.224f*255), 1/(0.225f*255)};
    memcpy(pc.mean, mean, sizeof(mean));
    memcpy(pc.normal, norm, sizeof(norm));
    m_impl->pretreat = MNN::CV::ImageProcess::create(pc);

    LOGD("AI model loaded: input=%d classes=%d", inputSize, m_impl->numClasses);
    return true;
    #else
    LOGE("MNN not available");
    return false;
    #endif
}

std::vector<Detection> AIDetector::detect(AHardwareBuffer* buffer, int64_t timestamp) {
    std::vector<Detection> results;
    if (m_impl->stopRequested) return results;

    #ifdef HAVE_MNN
    if (!m_impl->interpreter || !m_impl->session || !m_impl->inputTensor || !m_impl->pretreat)
        return results;

    AHardwareBuffer_Desc desc;
    AHardwareBuffer_describe(buffer, &desc);

    void* data = nullptr;
    if (AHardwareBuffer_lock(buffer, AHARDWAREBUFFER_USAGE_CPU_READ, -1, nullptr, &data) != 0) {
        LOGE("Failed to lock buffer");
        return results;
    }

    // Preprocess and run
    MNN::Tensor input(m_impl->inputTensor->getShape(),
                      m_impl->inputTensor->getType(),
                      m_impl->inputTensor->getDimensionType());
    m_impl->pretreat->setMatrix(0, 0,
        m_impl->inputTensor->width(), m_impl->inputTensor->height(),
        desc.width, desc.height);
    m_impl->pretreat->convert(data, desc.width, desc.height, desc.width * 3, input);
    m_impl->inputTensor->copyFromHostTensor(&input);
    m_impl->interpreter->runSession(m_impl->session);

    // Parse outputs
    std::vector<MNN::Tensor*> outputs;
    m_impl->interpreter->getSessionOutputAll(m_impl->session, outputs);
    for (auto* out : outputs) {
        const float* d = out->host<float>();
        int n = out->elementSize();
        int numDets = out->shape()[1];
        for (int i = 0; i < numDets && (int)results.size() < m_impl->maxDetections; ++i) {
            int off = i * 6;
            if (off + 5 >= n) break;
            float conf = d[off + 4];
            if (conf < m_impl->confThreshold) continue;
            results.emplace_back(d[off], d[off+1], d[off+2], d[off+3], conf, (int)d[off+5]);
        }
    }

    applyNMS(results, m_impl->nmsThreshold, m_impl->maxDetections);
    AHardwareBuffer_unlock(buffer);
    (void)timestamp;
    #else
    (void)buffer; (void)timestamp;
    #endif

    return results;
}

void AIDetector::setConfidenceThreshold(float t) { m_impl->confThreshold = t; }
void AIDetector::setNMSThreshold(float t) { m_impl->nmsThreshold = t; }
void AIDetector::setMaxDetections(int n) { m_impl->maxDetections = n; }
void AIDetector::requestStop() { m_impl->stopRequested = true; }
