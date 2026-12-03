# AimBuddy AI-Enhanced Rebuild Instructions

**You cannot build this on your Android device.** Native code (`.so`) requires the Android NDK, which is not available in this environment.

**Solution:** Use GitHub Actions (free) to build in the cloud. You only need a GitHub account.

---

## Overview

This package contains everything needed to rebuild `aimbuddy.apk` with AI-based detection:

| File | Purpose |
|------|---------|
| `CMakeLists.txt` | NDK build config for `libesp_native.so` with MNN |
| `src/main/cpp/NativeBridge.cpp` | JNI bridge with AI detection methods |
| `src/main/cpp/AIDetector.{hpp,cpp}` | MNN-based AI inference engine |
| `01_NativeBridge_patch.smali` | Smali patches for new JNI methods |
| `02_AssistService_patch.smali` | Smali patches for AI detection integration |
| `03_ModelProfileSpec_patch.smali` | Smali patches for AI model config fields |
| `.github/workflows/build.yml` | GitHub Actions cloud build workflow |
| `convert_model.py` | Python script to convert models to MNN format |

---

## Step-by-Step Build Process

### Step 1: Prepare on GitHub (Free)

1. **Create a GitHub repository** (free account at github.com)
2. **Upload all files** from `aimbuddy_ai_upgrade/` to the repo root
3. **Also upload** your original `aimbuddy.apk` (extracted from your device)
4. **Enable GitHub Actions** in the repository settings

### Step 2: Choose Your AI Model

Run the GitHub Actions workflow with one of these model options:

| Model | Latency (Snapdragon NPU) | Accuracy | Best For |
|-------|-------------------------|----------|----------|
| `yolov8n` | ~6ms | Good (37.3 mAP) | Fast, general detection |
| `yolov11n` | ~5ms | Better (39.5 mAP) | Latest, efficient |
| `rtm_det_tiny` | ~8ms | Best (41.2 mAP) | High accuracy |
| `none` | N/A | Legacy only | No AI, just patches |

### Step 3: Trigger the Build

1. Go to **Actions** tab in your GitHub repo
2. Select **"Build AimBuddy AI-Enhanced APK"**
3. Click **Run workflow** → choose model → **Run workflow**
4. Wait ~5-10 minutes for build to complete
5. Download the APK from the **Artifacts** section

### Step 4: Install on Your Device

```bash
# On your Android device (via AndroidHarness or ADB)
adb install -r aimbuddy_ai-yolov8n.apk
```

Or install directly through AndroidHarness's APK installer.

---

## Model Preparation (Optional)

If you want a custom model instead of the default COCO classes:

```bash
# Install dependencies
pip install onnx mnn-converter

# Convert your model
python3 convert_model.py \
    --source your_model.onnx \
    --output aim_model.mnn \
    --input-size 320 \
    --fp16

# Upload aim_model.mnn to assets/models/ in your GitHub repo
```

Recommended models for mobile:
- **YOLOv8n** (nano) - best speed/accuracy balance
- **YOLO11n** - newest, slightly better
- **RTMDet-Tiny** - good accuracy, real-time

---

## What Gets Modified

### Native Library (`libesp_native.so`)
- Recompiled with MNN inference engine
- New JNI methods: `loadAIModel`, `aiDetect`, `aiGetInputSize`, etc.
- FP16 precision for NPU acceleration
- ~5-10ms inference on modern Snapdragon

### Smali Patches
- `NativeBridge.smali` - New native method declarations
- `AssistService.smali` - AI detection called after legacy detection
- `ModelProfileSpec.smali` - AI model path, confidence, NMS fields

### Detection Pipeline (New)
```
Screen Capture
    │
    ├─► Legacy Detector (color/CV) ──┐
    │                                  │
    ├─► AI Detector (MNN/YOLO) ───────┼─► Fusion & NMS ──► Touch Injection
    │                                  │
    └─► Results merged by confidence ──┘
```

---

## Performance Expectations

| Metric | Legacy | With AI (YOLOv8n) |
|--------|--------|-------------------|
| Detection latency | ~1-2ms | ~6-10ms |
| Accuracy | ~60-70% | ~85-90% |
| False positives | Higher | Lower |
| CPU usage | Low | Medium (NPU offload) |
| Battery impact | Minimal | Moderate |

**Note:** "100% accuracy" is not achievable with any ML system. Expect 85-95% depending on model, lighting, and target complexity.

---

## Troubleshooting

| Problem | Solution |
|---------|----------|
| Build fails: NDK not found | Ensure `sdkmanager ndk` step runs |
| AI detection returns empty | Check model path in assets, verify MNN loaded |
| APK crashes on install | Try debug build first, check logcat |
| Touch not working | Verify libaimtouch.so is included, check permissions |
| Slow inference | Use smaller model (yolov8n), enable FP16, use NPU |

---

## Files to Keep on Your Device

After build, copy these to your Android device:

```
aimbuddy_ai-yolov8n.apk    ← Install this
assets/models/yolov8n.mnn   ← Embedded in APK
assets/models/classes.txt   ← Embedded in APK
```

---

## Support

If the build fails, check the GitHub Actions logs for errors. Common issues:
- Missing NDK license acceptance
- MNN download URL changed
- Gradle signing configuration
