#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stdbool.h>

// Frame dimensions
#define FRAME_WIDTH 1280
#define FRAME_HEIGHT 720
#define FRAME_CHANNELS 3
#define FRAME_SIZE (FRAME_WIDTH * FRAME_HEIGHT * FRAME_CHANNELS)

// Model input dimensions
#define MODEL_INPUT_SIZE 320
#define MODEL_INPUT_CHANNELS 3
#define MODEL_INPUT_SIZE_BYTES (MODEL_INPUT_SIZE * MODEL_INPUT_SIZE * MODEL_INPUT_CHANNELS)

// Detection thresholds - Optimized for face-only detection
#define FACE_CONFIDENCE_THRESHOLD 0.65f  // Higher confidence to reduce false positives
#define NMS_THRESHOLD 0.45f              // Higher NMS threshold to better separate faces

#define MIN_BOX_SIZE 40.0f               // Increased minimum size for faces
#define MAX_BOX_SIZE 240.0f              // Maximum face size (helps filter out large objects)

// Strict aspect ratio filters for face-like shapes
#define MIN_BOX_ASPECT_RATIO 0.85f       // Faces are roughly square
#define MAX_BOX_ASPECT_RATIO 1.15f       // Tighter range to filter out non-face objects

#define MAX_DETECTIONS_AFTER_NMS 10      // Reduced to focus on clearer detections

// This filter is not currently used in your C code, so it has no effect.
#define RELATIVE_CONFIDENCE_THRESHOLD 0.93f

// Performance tuning
#define MAX_FPS 30
#define FRAME_SKIP 0  // Process every frame (0 = no skip)

#endif // COMMON_H

