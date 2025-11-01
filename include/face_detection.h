#ifndef FACE_DETECTION_H
#define FACE_DETECTION_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_FACES 100
#define MODEL_INPUT_SIZE 320  // UltraFace 320x320 input

typedef struct {
    float x1, y1, x2, y2;  // Bounding box coordinates
    float confidence;      // Detection confidence
} FaceBox;

typedef struct {
    void* ort_env;
    void* ort_session;
    void* ort_allocator;
    void* input_tensor;
    void* output_tensor;
    int input_width;
    int input_height;
    bool initialized;
    char model_path[256];
    void* anchor_boxes;  // Pre-computed anchor boxes (priors) - internal structure
    int num_anchors;     // Number of anchor boxes (should be 4420)
} FaceDetectionContext;

/**
 * Initialize face detection model
 * @param ctx Face detection context pointer
 * @param model_path Path to ONNX model file
 * @return 0 on success, -1 on failure
 */
int face_detection_init(FaceDetectionContext* ctx, const char* model_path);

/**
 * Detect faces in frame
 * @param ctx Face detection context pointer
 * @param frame_data Input frame (RGB24, 1280x720)
 * @param faces Output array of detected faces
 * @param max_faces Maximum number of faces to return
 * @return Number of faces detected
 */
int face_detection_detect(FaceDetectionContext* ctx, 
                          const uint8_t* frame_data,
                          FaceBox* faces, 
                          int max_faces);

/**
 * Cleanup face detection resources
 * @param ctx Face detection context pointer
 */
void face_detection_cleanup(FaceDetectionContext* ctx);

#endif // FACE_DETECTION_H

