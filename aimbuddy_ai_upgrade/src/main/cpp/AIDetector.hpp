/**
 * AIDetector.hpp - AI Detection interface for AimBuddy
 * Supports MNN backend for ultra-low latency inference
 */

#pragma once

#include <vector>
#include <string>
#include <memory>
#include <android/hardware_buffer.h>

struct Detection {
    float x1, y1, x2, y2;  // Normalized 0.0-1.0
    float confidence;
    int classId;
    
    Detection() = default;
    Detection(float x1_, float y1_, float x2_, float y2_, float conf_, int cls_)
        : x1(x1_), y1(y1_), x2(x2_), y2(y2_), confidence(conf_), classId(cls_) {}
};

class AIDetector {
public:
    AIDetector();
    ~AIDetector();
    
    // Non-copyable, movable
    AIDetector(const AIDetector&) = delete;
    AIDetector& operator=(const AIDetector&) = delete;
    AIDetector(AIDetector&&) noexcept = default;
    AIDetector& operator=(AIDetector&&) noexcept = default;
    
    // Load model from .mnn file (and optional param/metadata file)
    // inputSize: model input resolution (e.g., 320, 416, 640)
    bool loadModel(const std::string& modelPath, const std::string& paramPath, int inputSize);
    
    // Run detection on hardware buffer
    // Returns vector of detections (normalized coordinates)
    std::vector<Detection> detect(AHardwareBuffer* buffer, int64_t timestamp);
    
    // Configuration
    void setConfidenceThreshold(float threshold);
    void setNMSThreshold(float threshold);
    void setMaxDetections(int maxDet);
    
    // Queries
    bool isReady() const { return m_session != nullptr; }
    int getInputSize() const { return m_inputSize; }
    int getNumClasses() const { return m_numClasses; }
    const std::vector<std::string>& getClassNames() const { return m_classNames; }
    
    // Control
    void requestStop();
    
private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    
    int m_inputSize = 320;
    int m_numClasses = 80;
    float m_confThreshold = 0.5f;
    float m_nmsThreshold = 0.45f;
    int m_maxDetections = 100;
    std::vector<std::string> m_classNames;
    bool m_stopRequested = false;
};
