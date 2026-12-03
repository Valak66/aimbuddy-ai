#pragma once

#include <string>
#include <map>

class SettingsManager {
public:
    SettingsManager();
    ~SettingsManager();
    
    void load(const std::string& path);
    void save();
    void reset();
    void set(const std::string& key, const std::string& value);
    std::string snapshot() const;
    
private:
    struct Impl;
    struct Impl* m_impl;
};
