cmake_minimum_required(VERSION 3.18.1)
project(esp_native LANGUAGES C CXX)

# =============================================================================
# AimBuddy AI-Enhanced libesp_native.so
# Built with MNN (recommended) or NCNN for on-device AI inference
# =============================================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Android settings
set(ANDROID_ABI arm64-v8a)
set(ANDROID_PLATFORM 30)  # minSdk 30

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# =============================================================================
# MNN Integration (RECOMMENDED - fastest on Android NPU/GPU)
# =============================================================================
# Option 1: Use prebuilt MNN from GitHub Releases
# Download: https://github.com/alibaba/MNN/releases/latest
# Extract to: ${CMAKE_SOURCE_DIR}/third_party/mnn
#
# Option 2: Build MNN from source (more control)
# git clone https://github.com/alibaba/MNN.git third_party/mnn
# cd third_party/mnn && ./schema/generate.sh && mkdir build && cd build
# cmake -DMNN_BUILD_SHARED_LIBS=ON -DMNN_VULKAN=ON -DMNN_OPENCL=ON ..

set(MNN_ROOT "${CMAKE_SOURCE_DIR}/third_party/mnn" CACHE PATH "MNN installation root")
set(MNN_INCLUDE_DIR "${MNN_ROOT}/include")
set(MNN_LIB_DIR "${MNN_ROOT}/lib/${ANDROID_ABI}")

# =============================================================================
# Alternative: NCNN (Tencent) - also excellent, header-only option
# =============================================================================
# set(NCNN_ROOT "${CMAKE_SOURCE_DIR}/third_party/ncnn")
# set(NCNN_INCLUDE_DIR "${NCNN_ROOT}/include")
# set(NCNN_LIB_DIR "${NCNN_ROOT}/lib/${ANDROID_ABI}")

# =============================================================================
# Find libraries
# =============================================================================
find_library(log_lib log)
find_library(android_lib android)
find_library(hardware_buffer_lib hardware_buffer)
find_library(jnigraphics_lib jnigraphics)

# MNN library
if(EXISTS "${MNN_LIB_DIR}/libMNN.so")
    add_library(MNN SHARED IMPORTED)
    set_target_properties(MNN PROPERTIES
        IMPORTED_LOCATION "${MNN_LIB_DIR}/libMNN.so"
        INTERFACE_INCLUDE_DIRECTORIES "${MNN_INCLUDE_DIR}"
    )
    set(HAVE_MNN 1)
    message(STATUS "Found MNN at ${MNN_LIB_DIR}")
else()
    message(WARNING "MNN not found at ${MNN_LIB_DIR}. AI detection will be disabled.")
    set(HAVE_MNN 0)
endif()

# =============================================================================
# Source files
# =============================================================================
set(ESP_NATIVE_SOURCES
    src/main/cpp/NativeBridge.cpp
    src/main/cpp/AIDetector.cpp
    src/main/cpp/AIDetector_MNN.cpp
    src/main/cpp/FrameProcessor.cpp
    src/main/cpp/TouchBackend.cpp
    src/main/cpp/SettingsManager.cpp
    src/main/cpp/Utils.cpp
)

# =============================================================================
# Main library
# =============================================================================
add_library(esp_native SHARED ${ESP_NATIVE_SOURCES})

target_include_directories(esp_native PRIVATE
    src/main/cpp
    ${MNN_INCLUDE_DIR}
)

target_link_libraries(esp_native
    ${log_lib}
    ${android_lib}
    ${hardware_buffer_lib}
    ${jnigraphics_lib}
)

if(HAVE_MNN)
    target_link_libraries(esp_native MNN)
    target_compile_definitions(esp_native PRIVATE HAVE_MNN=1)
endif()

# Compiler flags for performance
target_compile_options(esp_native PRIVATE
    -O3
    -ffast-math
    -funroll-loops
    -fvisibility=hidden
    -DNDEBUG
)

# Linker flags
target_link_options(esp_native PRIVATE
    -Wl,--exclude-libs,ALL
    -Wl,--gc-sections
    -Wl,--strip-all
)

# =============================================================================
# Install (for packaging into APK)
# =============================================================================
install(TARGETS esp_native
    LIBRARY DESTINATION ${ANDROID_ABI}
)

# =============================================================================
# Print summary
# =============================================================================
message(STATUS "=== esp_native build configuration ===")
message(STATUS "  ABI: ${ANDROID_ABI}")
message(STATUS "  Platform: android-${ANDROID_PLATFORM}")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  MNN enabled: ${HAVE_MNN}")
message(STATUS "  Output: libesp_native.so")
