#pragma once

#include <string>
#include <memory>
#include <mutex>

class FrameProcessor {
public:
    FrameProcessor();
    ~FrameProcessor();
    
    FrameProcessor(const FrameProcessor&) = delete;
    FrameProcessor& operator=(const FrameProcessor&) = delete;
    
    bool start();
    void stop();
    bool isRunning() const;
    
    bool loadModel(const std::string& modelPath, const std::string& paramPath,
                   const std::string& roles, bool endToEnd, int inputSize);
    
    void processFrame(void* buffer, int64_t timestamp);
    void setRateLimit(float fps);
    bool usesColourDetection() const;
    void requestStop();
    
    static bool canReadModel(const std::string& modelPath, const std::string& paramPath);
    static void configureDisplay(int w, int h, int orientation, int rotation,
                                 int density, int fps, int format);
    
private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    mutable std::mutex m_mutex;
};
