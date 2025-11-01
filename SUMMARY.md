# Project Summary

## ✅ Completed Components

### Core Modules
1. **RTSP Handler** (`modules/rtsp_handler.c`)
   - FFmpeg-based RTSP stream reading
   - HEVC/H.265 codec support
   - Frame decoding to RGB24 format
   - Automatic reconnection on stream errors

2. **Face Detection** (`modules/face_detection.c`)
   - ONNX Runtime C API integration
   - Frame preprocessing (resize + normalize)
   - Model inference
   - Non-Maximum Suppression (NMS)
   - Bounding box scaling to original frame size

3. **API Handler** (`modules/api_handler.c`)
   - libcurl-based HTTP PUT requests
   - Digest authentication
   - SSL/TLS support (with insecure flag)
   - Periodic bounding box API updates

4. **Logger** (`modules/logger.c`)
   - Real-time face count display (stdout)
   - File logging with timestamps
   - Frame-by-frame logging

5. **Main Application** (`src/main.c`)
   - Command-line argument parsing
   - Module integration
   - Signal handling for graceful shutdown
   - Main processing loop

### Build System
- **Makefile**: Complete build configuration
- Automatic dependency detection (pkg-config)
- Support for custom ONNX Runtime paths

### Documentation
- **README.md**: Complete project documentation
- **QUICKSTART.md**: Quick start guide
- **MODEL_FORMAT.md**: Model format specifications

### Utilities
- **download_model.sh**: Model download helper script
- **.gitignore**: Git ignore rules

## 📋 Model Recommendations

### Primary Recommendation: UltraFace-320
- **Size**: ~1.2 MB ✅
- **Input**: 320×320×3
- **Speed**: ~10-20ms inference
- **Compatibility**: ONNX Runtime
- **Note**: May need output format adaptation (separate scores/boxes)

### Alternative: CenterFace
- **Size**: ~1.5 MB ✅
- **Input**: 320×320×3
- **Speed**: ~15-25ms inference
- **Compatibility**: Already tested by user
- **Output**: Combined format (easier to parse)

## 🔧 Configuration Points

### Detection Parameters (`include/common.h`)
- `FACE_CONFIDENCE_THRESHOLD`: 0.7 (adjust for accuracy/precision balance)
- `NMS_THRESHOLD`: 0.4 (lower = fewer overlapping detections)
- `MODEL_INPUT_SIZE`: 320 (model input resolution)
- `MAX_FACES`: 100 (maximum detections per frame)

### RTSP Settings (`modules/rtsp_handler.c`)
- Timeout: 5 seconds
- Transport: TCP (reliable)
- Codec: Auto-detected (supports HEVC/H.265)

### API Settings (`modules/api_handler.c`)
- Update interval: 30 seconds
- Authentication: Digest (admin:empty password)
- SSL verification: Disabled (--insecure)

## 🚀 Build & Run

```bash
# Install dependencies
make install-deps

# Download model
./download_model.sh

# Build
make

# Run
./face_detection_app -m models/ultraface_320.onnx \
    -u rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 \
    -c RTSP-VSPL-127053-PBRYG.torqueverse.dev \
    -s 127.0.0.1
```

## ⚠️ Known Limitations & Adaptations Needed

### 1. ONNX Runtime API Compatibility
Different versions of ONNX Runtime may have slightly different APIs. If you encounter compilation errors:

- **Check version**: `strings /usr/local/lib/libonnxruntime.so | grep version`
- **Common differences**:
  - Function signatures may vary
  - Error handling may differ
  - Memory management APIs may change

**Solution**: Adjust function calls in `modules/face_detection.c` based on your ONNX Runtime version.

### 2. Model Output Format
The code currently handles:
- Combined format: `[batch, detections, 5 or 6]`
- Separate format: Scores only (simplified)

**For UltraFace** (separate scores + boxes):
- You may need to modify `face_detection_detect()` to fetch both outputs
- See README.md section "Model Output Format Adaptation"

### 3. Coordinate System
Models may output coordinates in different formats:
- Normalized [0.0, 1.0]
- Absolute pixels [0, 320]
- Center + width/height format

**Solution**: Adjust scaling logic in `face_detection_detect()` based on your model.

### 4. FFmpeg API Changes
- Removed deprecated `av_register_all()` (not needed in newer FFmpeg)
- Uses modern FFmpeg APIs

## 📊 Expected Performance

- **Frame Processing**: 30-50ms per frame
- **Throughput**: 20-30 FPS
- **Memory**: 50-100 MB (excluding model)
- **CPU**: 30-50% single core

## 🔍 Testing Checklist

- [ ] RTSP stream connects successfully
- [ ] Frames are decoded correctly
- [ ] Model loads without errors
- [ ] Face detection produces reasonable results
- [ ] Face count is displayed correctly
- [ ] Log file is created and updated
- [ ] API calls execute successfully
- [ ] Application handles Ctrl+C gracefully

## 📝 Next Steps

1. **Download and test model**: Use `./download_model.sh` or place your ONNX model
2. **Build**: Run `make` to compile
3. **Test**: Run with your RTSP stream
4. **Adapt**: Adjust model output parsing if needed
5. **Tune**: Modify thresholds in `common.h` for optimal results

## 🆘 Troubleshooting

See `QUICKSTART.md` for common issues and solutions.

## 📚 References

- ONNX Runtime C API: https://onnxruntime.ai/docs/api/c/
- FFmpeg Documentation: https://ffmpeg.org/documentation.html
- UltraFace Paper: https://arxiv.org/abs/1907.05047

