#include "SettingsManager.hpp"
#include "Utils.hpp"

#include <android/log.h>
#include <fstream>
#include <sstream>

#define LOG_TAG "AimBuddy/SettingsManager"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

struct SettingsManager::Impl {
    std::string path;
    std::map<std::string, std::string> settings;
};

SettingsManager::SettingsManager() : m_impl(new Impl()) {}
SettingsManager::~SettingsManager() { save(); delete m_impl; }

void SettingsManager::load(const std::string& path) {
    m_impl->path = path;
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    while (std::getline(f, line)) {
        auto pos = line.find('=');
        if (pos != std::string::npos) {
            m_impl->settings[line.substr(0, pos)] = line.substr(pos + 1);
        }
    }
    LOGD("Settings loaded: %d entries", (int)m_impl->settings.size());
}

void SettingsManager::save() {
    if (m_impl->path.empty()) return;
    std::ofstream f(m_impl->path);
    for (const auto& [k, v] : m_impl->settings) {
        f << k << "=" << v << "\n";
    }
}

void SettingsManager::reset() {
    m_impl->settings.clear();
}

void SettingsManager::set(const std::string& key, const std::string& value) {
    m_impl->settings[key] = value;
}

std::string SettingsManager::snapshot() const {
    std::ostringstream oss;
    oss << "{";
    bool first = true;
    for (const auto& [k, v] : m_impl->settings) {
        if (!first) oss << ",";
        oss << "\"" << k << "\":\"" << v << "\"";
        first = false;
    }
    oss << "}";
    return oss.str();
}
