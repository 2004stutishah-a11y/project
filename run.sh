#!/bin/bash
# Run face detection application with default parameters
# This will display the RTSP stream with bounding boxes and face count overlay

MODEL_PATH="models/ultraface_320.onnx"
RTSP_URL="rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264"
CAMERA_IP="RTSP-VSPL-127053-PBRYG.torqueverse.dev"
SERVER_IP="127.0.0.1"
LOG_FILE="face_detection.log"

echo "=========================================="
echo "Face Detection Application"
echo "=========================================="
echo "Model: $MODEL_PATH"
echo "RTSP URL: $RTSP_URL"
echo "Log file: $LOG_FILE"
echo ""
echo "Features:"
echo "  - Live video display with bounding boxes"
echo "  - Face count overlay on video"
echo "  - Real-time logging to file"
echo ""
echo "Controls:"
echo "  - Close window to exit"
echo "  - Press Ctrl+C to stop"
echo "=========================================="
echo ""

./face_detection_app \
    -m "$MODEL_PATH" \
    -u "$RTSP_URL" \
    -c "$CAMERA_IP" \
    -s "$SERVER_IP" \
    -l "$LOG_FILE"

