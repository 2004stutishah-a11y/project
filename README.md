# Real-Time Face Detection System

A production-ready, pure C implementation for real-time face detection from RTSP streams using ONNX Runtime.

## Features

- **Pure C Implementation**: No C++ or Python dependencies
- **RTSP/HEVC Support**: Handles HEVC-encoded RTSP streams (1280×720)
- **Ultra-Lightweight Model**: Supports models under 8-10 MB
- **Real-Time Detection**: Face counting with live display and logging
- **API Integration**: Automatic bounding box updates via REST API
- **Edge Device Optimized**: Low latency, minimal memory footprint

## Recommended Model: UltraFace-320

**UltraFace** is recommended for this application because:

- Model size: ~1.2 MB (well under 8 MB requirement)
- Input: 320×320×3 (RGB)
- Output: Separate scores and boxes tensors
- ONNX compatible
- Fast inference (~10-20ms on CPU)
- Good accuracy for face detection

### Download UltraFace Model

1. **Option 1: Convert from PyTorch**
   ```bash
   # Clone UltraFace repository
   git clone https://github.com/onnx/models.git
   cd models/vision/body_analysis/ultraface
   # Follow conversion instructions
   ```

2. **Option 2: Pre-converted ONNX models**
   - Search for "UltraFace ONNX" on GitHub or ONNX Model Zoo
   - Ensure model input is 320×320×3 (RGB, normalized to [0,1])

3. **Option 3: Use CenterFace (already tested)**
   - If you have CenterFace ONNX model, ensure it's properly converted
   - Adjust output parsing in `face_detection.c` if needed

### Model Output Format

The code currently handles two common formats:
- **Format 1**: Combined `[batch, detections, 6]` = `[x1, y1, x2, y2, conf, class]`
- **Format 2**: Separate scores and boxes (requires two inference calls)

For UltraFace, you may need to modify `face_detection_detect()` to handle separate scores/boxes outputs.

## Dependencies

### System Dependencies (Ubuntu/Debian)

```bash
sudo apt-get update
sudo apt-get install -y \
    build-essential \
    gcc \
    pkg-config \
    libavformat-dev \
    libavcodec-dev \
    libavutil-dev \
    libswscale-dev \
    libcurl4-openssl-dev
```

### ONNX Runtime

1. **Download ONNX Runtime**:
   ```bash
   cd /tmp
   wget https://github.com/microsoft/onnxruntime/releases/download/v1.16.0/onnxruntime-linux-x64-1.16.0.tgz
   tar -xzf onnxruntime-linux-x64-1.16.0.tgz
   ```

2. **Install**:
   ```bash
   sudo cp onnxruntime-linux-x64-1.16.0/lib/libonnxruntime.so* /usr/local/lib/
   sudo cp onnxruntime-linux-x64-1.16.0/include/onnxruntime_c_api.h /usr/local/include/
   sudo ldconfig
   ```

3. **Or set custom path**:
   ```bash
   export ONNX_DIR=/path/to/onnxruntime
   make
   ```

## Building

```bash
# Install dependencies
make install-deps

# Build the application
make

# Clean build files
make clean
```

## Usage

### Basic Usage

```bash
./face_detection_app \
    -m models/ultraface_320.onnx \
    -u rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 \
    -c RTSP-VSPL-127053-PBRYG.torqueverse.dev \
    -s 127.0.0.1 \
    -l face_detection.log
```

### Command Line Options

- `-m, --model PATH`: Path to ONNX model file (required)
- `-u, --url URL`: RTSP stream URL (default: provided RTSP URL)
- `-c, --camera-ip IP`: Camera IP address (default: RTSP-VSPL-127053-PBRYG.torqueverse.dev)
- `-s, --server-ip IP`: Server IP address (default: 127.0.0.1)
- `-l, --log PATH`: Log file path (default: face_detection.log)
- `-h, --help`: Show help message

### Example

```bash
./face_detection_app \
    -m models/centerface_320.onnx \
    -u rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 \
    -c RTSP-VSPL-127053-PBRYG.torqueverse.dev \
    -s 127.0.0.1 \
    -l face_detection.log
```

## Output

### Real-Time Display

The application displays face count in real-time:
```
Faces detected: 5
```

### Log File

Logs are written to the specified file (default: `face_detection.log`):
```
[2024-11-01 10:30:45] Frame 1: 3 face(s) detected
[2024-11-01 10:30:45] Frame 2: 3 face(s) detected
[2024-11-01 10:30:46] Frame 3: 5 face(s) detected
```

### API Calls

The application automatically triggers the bounding box API every 30 seconds:
```
curl -X PUT "https://<Camera IP>/netsdk/v2/R/NK_drawHumanBoxes" \
 --digest -u admin: \
 -H "Content-Type: application/json" \
 --data '{"IP": "127.0.0.1"}' \
 --insecure
```

## Project Structure

```
.
├── include/           # Header files
│   ├── rtsp_handler.h
│   ├── face_detection.h
│   ├── api_handler.h
│   ├── logger.h
│   └── common.h
├── modules/          # Implementation files
│   ├── rtsp_handler.c
│   ├── face_detection.c
│   ├── api_handler.c
│   └── logger.c
├── src/              # Main application
│   └── main.c
├── models/           # ONNX model files (place your model here)
├── Makefile
└── README.md
```

## Configuration

Edit `include/common.h` to adjust:

- **Detection thresholds**: `FACE_CONFIDENCE_THRESHOLD` (default: 0.7)
- **NMS threshold**: `NMS_THRESHOLD` (default: 0.4)
- **Model input size**: `MODEL_INPUT_SIZE` (default: 320)
- **Frame dimensions**: `FRAME_WIDTH`, `FRAME_HEIGHT` (1280×720)
- **Max faces**: `MAX_FACES` (default: 100)

## Troubleshooting

### Model Loading Issues

1. **Check model path**: Ensure ONNX model file exists and is readable
2. **Check ONNX Runtime**: Verify installation and library paths
3. **Model format**: Ensure model input is 320×320×3 (RGB, normalized [0,1])

### RTSP Connection Issues

1. **Network connectivity**: Verify RTSP URL is accessible
2. **Codec support**: Ensure FFmpeg supports HEVC/H.265
3. **Timeouts**: Increase timeout in `rtsp_handler.c` if needed

### API Call Failures

1. **Network**: Ensure camera IP is reachable
2. **Credentials**: Verify admin credentials (currently empty password)
3. **SSL**: `--insecure` flag is used (no SSL verification)

### Performance Issues

1. **Thread count**: Adjust in `face_detection_init()` (currently 1 thread)
2. **Frame skipping**: Add frame skip logic in `main.c` if needed
3. **Model size**: Use smaller input size (e.g., 256×256) if supported

## Model Output Format Adaptation

If your model uses a different output format, modify `face_detection_detect()` in `modules/face_detection.c`:

### UltraFace Format (Separate Scores/Boxes)

```c
// Get scores output
OrtValue* scores_tensor = NULL;
OrtRun(ctx->ort_session, NULL, input_names, &input_tensor, 1,
       (const char*[]){"scores"}, 1, &scores_tensor);

// Get boxes output
OrtValue* boxes_tensor = NULL;
OrtRun(ctx->ort_session, NULL, input_names, &input_tensor, 1,
       (const char*[]){"boxes"}, 1, &boxes_tensor);

// Parse scores and boxes separately
float* scores_data = NULL;
float* boxes_data = NULL;
OrtGetTensorMutableData(scores_tensor, (void**)&scores_data);
OrtGetTensorMutableData(boxes_tensor, (void**)&boxes_data);

// Combine scores and boxes
for (int i = 0; i < num_candidates; i++) {
    float conf = scores_data[i * 2 + 1];  // Face class score
    if (conf > FACE_CONFIDENCE_THRESHOLD) {
        faces[num_detections].x1 = boxes_data[i * 4 + 0];
        faces[num_detections].y1 = boxes_data[i * 4 + 1];
        faces[num_detections].x2 = boxes_data[i * 4 + 2];
        faces[num_detections].y2 = boxes_data[i * 4 + 3];
        faces[num_detections].confidence = conf;
        num_detections++;
    }
}
```

## Performance Benchmarks

Expected performance on a modern CPU (Intel i5/i7 or equivalent):

- **Frame processing**: ~30-50 ms per frame
- **Throughput**: ~20-30 FPS
- **Memory usage**: ~50-100 MB (excluding model)
- **CPU usage**: ~30-50% on single core

## License

This implementation is provided as-is for embedded AI applications.

## References

- [ONNX Runtime C API](https://onnxruntime.ai/docs/api/c/)
- [FFmpeg Documentation](https://ffmpeg.org/documentation.html)
- [UltraFace Paper](https://arxiv.org/abs/1907.05047)
- [CenterFace Repository](https://github.com/Star-Clouds/CenterFace)

