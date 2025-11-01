# Final Filtering Improvements

## Summary of Changes

To eliminate false positives on chairs, plants, and other objects:

### 1. **Very High Confidence Threshold**
- **Threshold**: `0.295f` (very close to max ~0.31-0.32)
- **Effect**: Only keeps detections with confidence near maximum

### 2. **Strict Relative Confidence Filter**
- **Threshold**: `90%` of max confidence
- **Effect**: Ensures all detections are close to the best detection

### 3. **Positional Filtering**
- **Bottom 25% excluded**: Filters boxes in bottom quarter (chairs are usually at bottom)
- **Effect**: Removes most chair detections

### 4. **Very Strict Aspect Ratio**
- **Range**: `0.7-1.5` (faces are roughly square)
- **Width/Height ratio**: `0.8-1.3` (stricter than overall aspect ratio)
- **Effect**: Filters elongated objects (chairs, plants)

### 5. **Size Constraints**
- **Minimum**: 70px × 70px
- **Maximum**: 25% of frame width/height
- **Area**: 0.5% to 8% of frame area
- **Effect**: Filters very small noise and very large furniture

### 6. **Detection Cap**
- **Maximum**: 10 detections after NMS
- **Effect**: Limits total detections even if some false positives pass

## Current Settings

```c
#define FACE_CONFIDENCE_THRESHOLD 0.295f
#define RELATIVE_CONFIDENCE_THRESHOLD 0.90f
#define MIN_BOX_SIZE 70.0f
#define MIN_BOX_ASPECT_RATIO 0.7f
#define MAX_BOX_ASPECT_RATIO 1.5f
#define MAX_DETECTIONS_AFTER_NMS 10
```

## Expected Results

- **5-8 face detections** in typical office scene
- **No boxes on chairs** (filtered by position and aspect ratio)
- **No boxes on plants** (filtered by aspect ratio and size)
- **Accurate face count** matching actual number of people

## If Still Seeing False Positives

If you still see false positives, try:

1. **Increase confidence threshold** to `0.30f`:
   ```c
   #define FACE_CONFIDENCE_THRESHOLD 0.30f
   ```

2. **Increase relative threshold** to `95%`:
   ```c
   #define RELATIVE_CONFIDENCE_THRESHOLD 0.95f
   ```

3. **Reduce detection cap** to `5`:
   ```c
   #define MAX_DETECTIONS_AFTER_NMS 5
   ```

4. **Make aspect ratio stricter**:
   ```c
   #define MIN_BOX_ASPECT_RATIO 0.8f
   #define MAX_BOX_ASPECT_RATIO 1.3f
   ```

## Testing

Rebuild and test:
```bash
make clean && make
./run.sh
```

Monitor the video window - you should see only boxes around actual faces, with accurate count.

