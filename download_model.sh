#!/bin/bash
# Helper script to download and setup UltraFace model

set -e

MODEL_DIR="models"
ULTRAFACE_URL="https://github.com/onnx/models/raw/main/vision/body_analysis/ultraface/models/version-RFB-320.onnx"
MODEL_NAME="ultraface_320.onnx"

echo "UltraFace Model Downloader"
echo "=========================="
echo ""

# Create models directory if it doesn't exist
mkdir -p "$MODEL_DIR"

# Check if model already exists
if [ -f "$MODEL_DIR/$MODEL_NAME" ]; then
    echo "Model already exists: $MODEL_DIR/$MODEL_NAME"
    read -p "Do you want to download again? (y/n) " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        echo "Skipping download."
        exit 0
    fi
fi

echo "Downloading UltraFace model..."
echo "URL: $ULTRAFACE_URL"
echo "Destination: $MODEL_DIR/$MODEL_NAME"
echo ""

# Try wget first, then curl
if command -v wget &> /dev/null; then
    wget -O "$MODEL_DIR/$MODEL_NAME" "$ULTRAFACE_URL" || {
        echo "ERROR: Download failed with wget"
        exit 1
    }
elif command -v curl &> /dev/null; then
    curl -L -o "$MODEL_DIR/$MODEL_NAME" "$ULTRAFACE_URL" || {
        echo "ERROR: Download failed with curl"
        exit 1
    }
else
    echo "ERROR: Neither wget nor curl is available"
    echo "Please download manually from: $ULTRAFACE_URL"
    exit 1
fi

# Check file size
FILE_SIZE=$(stat -f%z "$MODEL_DIR/$MODEL_NAME" 2>/dev/null || stat -c%s "$MODEL_DIR/$MODEL_NAME" 2>/dev/null || echo "0")
if [ "$FILE_SIZE" -lt 1000 ]; then
    echo "WARNING: Downloaded file seems too small ($FILE_SIZE bytes)"
    echo "Please verify the model file manually"
else
    echo "SUCCESS: Model downloaded successfully"
    echo "File size: $FILE_SIZE bytes"
    echo ""
    echo "You can now run the application:"
    echo "./face_detection_app -m $MODEL_DIR/$MODEL_NAME -u <RTSP_URL>"
fi

