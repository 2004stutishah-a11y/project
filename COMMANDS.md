# Face Detection Commands

## Run Face Detection Application with Video Display

**The application now displays the RTSP stream with:**
- ✅ Live video feed from RTSP stream
- ✅ Green bounding boxes around detected faces
- ✅ Face count overlay ("Persons: X") on video
- ✅ Real-time logging to file

### Option 1: Using the run script (Recommended)
```bash
./run.sh
```

### Option 2: Direct command
```bash
./face_detection_app \
    -m models/ultraface_320.onnx \
    -u rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 \
    -c RTSP-VSPL-127053-PBRYG.torqueverse.dev \
    -s 127.0.0.1 \
    -l face_detection.log
```

**Note:** A video window will open showing the stream with bounding boxes and face count.

### Option 3: Run in background (without display)
```bash
# Set DISPLAY variable if needed, or run without GUI
DISPLAY=:0 ./face_detection_app \
    -m models/ultraface_320.onnx \
    -u rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 \
    -c RTSP-VSPL-127053-PBRYG.torqueverse.dev \
    -s 127.0.0.1 \
    -l face_detection.log
```

## Watch Raw RTSP Stream (without detection)

### Using ffplay (FFmpeg)
```bash
ffplay rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264
```

### Using VLC
```bash
vlc rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264
```

### Using GStreamer
```bash
gst-launch-1.0 rtspsrc location=rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264 ! rtph265depay ! h265parse ! avdec_h265 ! videoconvert ! autovideosink
```

## Monitor Face Detection Logs

### Watch log file in real-time
```bash
tail -f face_detection.log
```

### Count faces in last 10 frames
```bash
tail -10 face_detection.log | grep -o "[0-9]\+ face(s)" | tail -1
```

### View recent detections
```bash
tail -20 face_detection.log
```

## Run Both: Detection + Stream View

### Terminal 1: Run face detection
```bash
./run.sh
```

### Terminal 2: Watch stream
```bash
ffplay rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264
```

### Terminal 3: Monitor logs
```bash
tail -f face_detection.log
```

## Check Application Status

```bash
# Check if running
ps aux | grep face_detection_app | grep -v grep

# Check log file size
ls -lh face_detection.log

# View last 50 lines
tail -50 face_detection.log
```

