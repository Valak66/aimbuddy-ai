#include "TouchBackend.hpp"
#include "Utils.hpp"

#include <android/log.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>

#define LOG_TAG "AimBuddy/TouchBackend"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

struct TouchBackend::Impl {
    int port = 0;
    std::string token;
    int socketFd = -1;
    int clientFd = -1;
    int status = 0;  // 0=disconnected, 1=connecting, 2=connected
    int backendType = 0;  // 0=none, 1=root, 2=shizuku
    bool streamerMode = false;
    bool running = false;
};

TouchBackend::TouchBackend() : m_impl(new Impl()) {}
TouchBackend::~TouchBackend() { stop(); delete m_impl; }

int TouchBackend::connect(int port, const std::string& token) {
    m_impl->port = port;
    m_impl->token = token;
    m_impl->status = 1;
    
    // Connect to the libaimtouch.so helper process via TCP
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        LOGE("Failed to create socket");
        m_impl->status = 0;
        return -1;
    }
    
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    
    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        LOGE("Failed to connect to touch helper on port %d", port);
        close(fd);
        m_impl->status = 0;
        return -1;
    }
    
    // Send auth token
    if (send(fd, token.c_str(), token.size(), 0) < 0) {
        LOGE("Failed to send auth token");
        close(fd);
        m_impl->status = 0;
        return -1;
    }
    
    m_impl->socketFd = fd;
    m_impl->clientFd = fd;
    m_impl->status = 2;
    m_impl->running = true;
    
    LOGD("Touch backend connected on port %d", port);
    return 0;
}

void TouchBackend::disconnect() {
    m_impl->running = false;
    m_impl->status = 0;
    if (m_impl->clientFd >= 0) {
        close(m_impl->clientFd);
        m_impl->clientFd = -1;
    }
    if (m_impl->socketFd >= 0 && m_impl->socketFd != m_impl->clientFd) {
        close(m_impl->socketFd);
        m_impl->socketFd = -1;
    }
}

int TouchBackend::getStatus() const {
    return m_impl->status;
}

int TouchBackend::getBackendType() const {
    return m_impl->backendType;
}

void TouchBackend::setStreamerMode(bool enabled) {
    m_impl->streamerMode = enabled;
}

void TouchBackend::start() {
    m_impl->running = true;
}

void TouchBackend::stop() {
    m_impl->running = false;
    disconnect();
}
