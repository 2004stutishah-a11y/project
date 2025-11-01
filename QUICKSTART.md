# Quick Start Guide

## Prerequisites

1. **Install system dependencies**:
   ```bash
   sudo apt-get install -y build-essential gcc pkg-config \
       libavformat-dev libavcodec-dev libavutil-dev libswscale-dev \
       libcurl4-openssl-dev
   ```

2. **Install ONNX Runtime**:
   ```bash
   # Download ONNX Runtime (Linux x64)
   cd /tmp
   wget https://github.com/microsoft/onnxruntime/releases/download/v1.16.0/onnxruntime-linux-x64-1.16.0.tgz
   tar -xzf onnxruntime-linux-x64-1.16.0.tgz
   
   # Install libraries and headers
   sudo cp onnxruntime-linux-x64-1.16.0/lib/libonnxruntime.so* /usr/local/lib/
   sudo cp onnxruntime-linux-x64-1.16.0/include/onnxruntime_c_api.h /usr/local/include/
   sudo ldconfig
   ```

3. **Download face detection model**:
   ```bash
   ./download_model.sh
   ```
   Or manually place your ONNX model in the `models/` directory.

## Build

```bash
make
```

## Run

```bash
./face_detection_app \
    -m models/ultraface_320.onnx \
    -u rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 \
    -c RTSP-VSPL-127053-PBRYG.torqueverse.dev \
    -s 127.0.0.1 \
    -l face_detection.log
```

## Verify Output

1. **Real-time display**: Watch terminal for "Faces detected: X"
2. **Log file**: Check `face_detection.log` for frame-by-frame logs
3. **API calls**: Application automatically calls bounding box API every 30 seconds

## Troubleshooting

### ONNX Runtime API Compatibility

If you encounter errors related to ONNX Runtime API functions, you may need to adjust the function calls in `modules/face_detection.c`. Different versions of ONNX Runtime may have slightly different APIs:

- **v1.15+**: Uses `OrtSessionGetInputName` / `OrtSessionGetOutputName`
- **v1.14 and below**: May use `OrtSessionGetInputName` with different signature

If you get compilation errors, check your ONNX Runtime version:
```bash
strings /usr/local/lib/libonnxruntime.so | grep -i version
```

### Model Format Issues

If detection doesn't work, your model may use a different output format. Common formats:

1. **Single output**: `[batch, detections, 6]` = `[x1, y1, x2, y2, conf, class]`
2. **Separate outputs**: `scores [batch, detections, 2]` + `boxes [batch, detections, 4]`

Modify `face_detection_detect()` in `modules/face_detection.c` to match your model's output format.

### RTSP Connection Issues

- Check network connectivity: `ping RTSP-VSPL-127053-PBRYG.torqueverse.dev`
- Test RTSP stream: `ffplay rtsp://...`
- Increase timeout in `modules/rtsp_handler.c` if needed

## Performance Tuning

Edit `include/common.h` to adjust:

- **Confidence threshold**: Lower = more detections (but more false positives)
- **NMS threshold**: Lower = fewer overlapping boxes
- **Model input size**: Smaller = faster but less accurate

For edge devices, consider:
- Using smaller model (256×256 instead of 320×320)
- Processing every 2nd or 3rd frame
- Reducing thread count (already set to 1)

