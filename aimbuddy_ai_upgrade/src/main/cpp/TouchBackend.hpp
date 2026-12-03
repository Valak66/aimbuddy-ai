#pragma once

#include <string>

class TouchBackend {
public:
    TouchBackend();
    ~TouchBackend();
    
    TouchBackend(const TouchBackend&) = delete;
    TouchBackend& operator=(const TouchBackend&) = delete;
    
    int connect(int port, const std::string& token);
    void disconnect();
    int getStatus() const;
    int getBackendType() const;
    void setStreamerMode(bool enabled);
    void start();
    void stop();
    
private:
    struct Impl;
    struct Impl* m_impl;
};
