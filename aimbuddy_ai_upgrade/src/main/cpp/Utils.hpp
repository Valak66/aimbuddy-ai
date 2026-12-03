#pragma once

#include <string>
#include <chrono>
#include <vector>

namespace Utils {

// Get current time in nanoseconds
int64_t nowNs();

// Split string by delimiter
std::vector<std::string> split(const std::string& s, char delim);

// Clamp value to [min, max]
template<typename T>
T clamp(T value, T minVal, T maxVal) {
    return value < minVal ? minVal : (value > maxVal ? maxVal : value);
}

// Read entire file into string
bool readFile(const std::string& path, std::string& out);

// Write string to file
bool writeFile(const std::string& path, const std::string& content);

} // namespace Utils
