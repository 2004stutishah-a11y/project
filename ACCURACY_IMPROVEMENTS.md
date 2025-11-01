# Face Detection Accuracy Improvements

## Changes Made

### 1. **Improved Confidence Threshold** (`include/common.h`)
- **Changed**: `FACE_CONFIDENCE_THRESHOLD` from `0.29f` to `0.25f`
- **Reason**: UltraFace outputs raw logits, and after softmax, max confidence is typically 0.30-0.35
- **Result**: Better balance between true positives and false positives

### 2. **Stricter Box Size Filtering**
- **Minimum size**: Increased to 60px (faces are usually at least 60px in 720p)
- **Maximum size**: Limited to 30% of frame width/height (reduces false positives on large objects)
- **Maximum area**: Limited to 12% of frame area (prevents huge boxes on non-faces)

### 3. **Improved Aspect Ratio Filtering**
- **Range**: 0.6 to 1.8 (faces are roughly square)
- **Reason**: Filters out elongated boxes that are likely chairs, plants, etc.

### 4. **Enhanced Post-Processing**
- **Adaptive confidence filtering**: Keeps detections that are at least 80% of max confidence
- **Stricter NMS**: Better merging of overlapping detections
- **Detection cap**: Limited to 15 detections (reasonable for office scenes)

### 5. **Additional Validation**
- Box area validation (min/max area checks)
- Box dimension validation (max 30% of frame)
- Relative confidence filtering (adaptive threshold)

## Recommended Settings

For different scenarios, adjust these values in `include/common.h`:

```c
// For strict detection (fewer false positives)
#define FACE_CONFIDENCE_THRESHOLD 0.28f
#define MIN_BOX_SIZE 70.0f
#define MAX_DETECTIONS_AFTER_NMS 10

// For sensitive detection (more detections, may include false positives)
#define FACE_CONFIDENCE_THRESHOLD 0.22f
#define MIN_BOX_SIZE 50.0f
#define MAX_DETECTIONS_AFTER_NMS 20

// Current balanced settings (recommended)
#define FACE_CONFIDENCE_THRESHOLD 0.25f
#define MIN_BOX_SIZE 60.0f
#define MAX_DETECTIONS_AFTER_NMS 15
```

## Testing

After rebuilding, test with:
```bash
make clean && make
./run.sh
```

Monitor the debug output to see:
- Max confidence values
- Detections before/after NMS
- Final detection count

Adjust thresholds based on your specific scene and requirements.

