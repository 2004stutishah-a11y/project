#include "face_detection.h"
#include "common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// ONNX Runtime C API
#include <onnxruntime/onnxruntime_c_api.h>

// Global OrtApi pointer
static const OrtApi* g_ort = NULL;

// Letterboxing metadata
typedef struct {
    float scale;
    float pad_x;
    float pad_y;
} LetterboxInfo;

// Anchor box structure (priors)
typedef struct {
    float center_x;
    float center_y;
    float width;
    float height;
} AnchorBox;

// UltraFace 320x240 anchor box configuration
// Based on typical SSD architecture with 6 feature map scales
// Feature maps: 40x30, 20x15, 10x8, 5x4, 3x2, 2x1 (rectangular for 4:3 aspect ratio)
// Total anchors: 40*30*2 + 20*15*2 + 10*8*2 + 5*4*2 + 3*2*2 + 2*1*2 = 3216
#define NUM_ANCHORS 3216  // Correct number for 320x240 (4:3) model
#define NUM_FEATURE_MAPS 6
#define NUM_ASPECT_RATIOS 2  // 1:1 and 2:1

// Variance values for SSD decoding (typically [0.1, 0.2])
static const float VARIANCE[2] = {0.1f, 0.2f};

// Generate anchor boxes (priors) for UltraFace 320x240
static void generate_anchor_boxes(AnchorBox* anchors, int model_width, int model_height) {
    // Feature map sizes and configurations for 320x240 (4:3) input
    const int feature_map_widths[NUM_FEATURE_MAPS]  = {40, 20, 10, 5, 3, 2};
    const int feature_map_heights[NUM_FEATURE_MAPS] = {30, 15, 8,  4, 2, 1};
    
    const float min_sizes[NUM_FEATURE_MAPS] = {10.0f, 24.0f, 48.0f, 96.0f, 153.0f, 192.0f};
    const float steps_w[NUM_FEATURE_MAPS]   = {8.0f, 16.0f, 32.0f, 64.0f, 107.0f, 160.0f};
    const float steps_h[NUM_FEATURE_MAPS]   = {8.0f, 16.0f, 32.0f, 64.0f, 107.0f, 240.0f};
    
    const float aspect_ratios[NUM_ASPECT_RATIOS] = {1.0f, 2.0f};
    
    int anchor_idx = 0;
    
    for (int f = 0; f < NUM_FEATURE_MAPS && anchor_idx < NUM_ANCHORS; f++) {
        int fm_w = feature_map_widths[f];
        int fm_h = feature_map_heights[f];
        float step_w = steps_w[f];
        float step_h = steps_h[f];
        float min_size = min_sizes[f];
        
        // Loop over feature map height
        for (int i = 0; i < fm_h && anchor_idx < NUM_ANCHORS; i++) {
            // Loop over feature map width
            for (int j = 0; j < fm_w && anchor_idx < NUM_ANCHORS; j++) {
                for (int ar = 0; ar < NUM_ASPECT_RATIOS && anchor_idx < NUM_ANCHORS; ar++) {
                    
                    // Calculate center coordinates
                    float center_x = (j + 0.5f) * step_w;
                    float center_y = (i + 0.5f) * step_h;
                    
                    // Calculate width and height based on aspect ratio
                    float width, height;
                    if (aspect_ratios[ar] == 1.0f) {
                        width = min_size;
                        height = min_size;
                    } else {
                        width = min_size * sqrtf(aspect_ratios[ar]);
                        height = min_size / sqrtf(aspect_ratios[ar]);
                    }
                    
                    // Normalize coordinates to [0, 1] range
                    anchors[anchor_idx].center_x = center_x / (float)model_width;
                    anchors[anchor_idx].center_y = center_y / (float)model_height;
                    anchors[anchor_idx].width = width / (float)model_width;
                    anchors[anchor_idx].height = height / (float)model_height;
                    
                    anchor_idx++;
                }
            }
        }
    }
    
    // Ensure we generated the correct number
    if (anchor_idx != NUM_ANCHORS) {
        fprintf(stderr, "WARNING: Anchor generation mismatch. Expected %d, got %d\n", NUM_ANCHORS, anchor_idx);
    }
}

// Comparison function for NMS
static int compare_boxes(const void* a, const void* b) {
    const FaceBox* fa = (const FaceBox*)a;
    const FaceBox* fb = (const FaceBox*)b;
    if (fa->confidence > fb->confidence) return -1;
    if (fa->confidence < fb->confidence) return 1;
    return 0;
}

// Calculate IoU (Intersection over Union)
static float calculate_iou(const FaceBox* a, const FaceBox* b) {
    float x1 = fmaxf(a->x1, b->x1);
    float y1 = fmaxf(a->y1, b->y1);
    float x2 = fminf(a->x2, b->x2);
    float y2 = fminf(a->y2, b->y2);

    if (x2 <= x1 || y2 <= y1) return 0.0f;

    float intersection = (x2 - x1) * (y2 - y1);
    float area_a = (a->x2 - a->x1) * (a->y2 - a->y1);
    float area_b = (b->x2 - b->x1) * (b->y2 - b->y1);
    float union_area = area_a + area_b - intersection;

    return union_area > 0 ? intersection / union_area : 0.0f;
}

// Non-Maximum Suppression
static int apply_nms(FaceBox* faces, int num_faces, float nms_threshold) {
    if (num_faces == 0) return 0;

    // Sort by confidence
    qsort(faces, num_faces, sizeof(FaceBox), compare_boxes);

    bool* keep = (bool*)calloc(num_faces, sizeof(bool));
    if (!keep) return num_faces;
    
    // Initialize all as keep
    for (int i = 0; i < num_faces; i++) {
        keep[i] = true;
    }

    // Apply NMS
    for (int i = 0; i < num_faces; i++) {
        if (!keep[i]) continue;
        
        for (int j = i + 1; j < num_faces; j++) {
            if (keep[j]) {
                float iou = calculate_iou(&faces[i], &faces[j]);
                if (iou > nms_threshold) {
                    keep[j] = false;  // Remove lower confidence duplicate
                }
            }
        }
    }

    // Compact array
    int write_idx = 0;
    for (int i = 0; i < num_faces; i++) {
        if (keep[i]) {
            if (write_idx != i) {
                faces[write_idx] = faces[i];
            }
            write_idx++;
        }
    }

    free(keep);
    return write_idx;
}

// Letterbox preprocessing: resize maintaining aspect ratio with padding
static LetterboxInfo preprocess_frame_letterbox(const uint8_t* src, float* dst, 
                                                 int src_w, int src_h, int dst_w, int dst_h) {
    LetterboxInfo info = {0};
    
    // Calculate scale to fit image into destination while maintaining aspect ratio
    float scale_w = (float)dst_w / src_w;
    float scale_h = (float)dst_h / src_h;
    info.scale = fminf(scale_w, scale_h);  // Use smaller scale to fit entirely
    
    // Calculate resized dimensions
    int resized_w = (int)(src_w * info.scale);
    int resized_h = (int)(src_h * info.scale);
    
    // Calculate padding to center the image
    info.pad_x = (dst_w - resized_w) / 2.0f;
    info.pad_y = (dst_h - resized_h) / 2.0f;
    
    // Initialize destination buffer to black (padding)
    memset(dst, 0, dst_w * dst_h * MODEL_INPUT_CHANNELS * sizeof(float));
    
    // Resize and copy image to center of destination buffer
    for (int y = 0; y < resized_h; y++) {
        for (int x = 0; x < resized_w; x++) {
            // Calculate source coordinates
            int src_x = (int)(x / info.scale);
            int src_y = (int)(y / info.scale);
            src_x = src_x < src_w ? src_x : src_w - 1;
            src_y = src_y < src_h ? src_y : src_h - 1;
            
            // Calculate destination coordinates (centered)
            int dst_x = (int)(x + info.pad_x);
            int dst_y = (int)(y + info.pad_y);
            
            if (dst_x >= 0 && dst_x < dst_w && dst_y >= 0 && dst_y < dst_h) {
                int src_idx = (src_y * src_w + src_x) * 3;
                int dst_idx = (dst_y * dst_w + dst_x) * 3;
                
                // Normalize to [-1, 1] range
                dst[dst_idx + 0] = (src[src_idx + 0] - 127.5f) / 128.0f;  // R
                dst[dst_idx + 1] = (src[src_idx + 1] - 127.5f) / 128.0f;  // G
                dst[dst_idx + 2] = (src[src_idx + 2] - 127.5f) / 128.0f;  // B
            }
        }
    }
    
    return info;
}

int face_detection_init(FaceDetectionContext* ctx, const char* model_path) {
    if (!ctx || !model_path) {
        fprintf(stderr, "ERROR: Invalid parameters for face_detection_init\n");
        return -1;
    }

    memset(ctx, 0, sizeof(FaceDetectionContext));
    strncpy(ctx->model_path, model_path, sizeof(ctx->model_path) - 1);
    ctx->input_width = MODEL_INPUT_SIZE;
    ctx->input_height = MODEL_INPUT_SIZE;

    // Get ONNX Runtime API (v15/v16 uses function pointers)
    if (!g_ort) {
        const OrtApiBase* api_base = OrtGetApiBase();
        if (!api_base) {
            fprintf(stderr, "ERROR: Failed to get ONNX Runtime API base\n");
            return -1;
        }
        // Try API version 15 first (for ONNX Runtime 1.15.x), then fall back to 16
        g_ort = api_base->GetApi(15);
        if (!g_ort) {
            g_ort = api_base->GetApi(ORT_API_VERSION);
        }
        if (!g_ort) {
            fprintf(stderr, "ERROR: Failed to get ONNX Runtime API. Supported versions: ");
            const OrtApiBase* base = OrtGetApiBase();
            if (base) {
                fprintf(stderr, "%s\n", base->GetVersionString());
            }
            return -1;
        }
    }

    // Initialize ONNX Runtime environment
    OrtStatusPtr status = g_ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "FaceDetection", (OrtEnv**)&ctx->ort_env);
    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Failed to create ONNX Runtime environment: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        return -1;
    }

    // Create session options
    OrtSessionOptions* session_options = NULL;
    status = g_ort->CreateSessionOptions(&session_options);
    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Failed to create session options: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
        return -1;
    }

    // Set thread count (optimize for edge device)
    // Note: These functions may have different names in v16 API
    // For now, skip thread settings (use defaults)

    // Create allocator
    status = g_ort->GetAllocatorWithDefaultOptions((OrtAllocator**)&ctx->ort_allocator);
    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Failed to get allocator: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        g_ort->ReleaseSessionOptions(session_options);
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
        return -1;
    }

    // Create session
    status = g_ort->CreateSession((OrtEnv*)ctx->ort_env, model_path, session_options, (OrtSession**)&ctx->ort_session);
    g_ort->ReleaseSessionOptions(session_options);

    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Failed to create ONNX session for model: %s\n", model_path);
        fprintf(stderr, "Error: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
        return -1;
    }

    // Get input/output names and shapes
    size_t num_input_nodes, num_output_nodes;
    OrtStatusPtr status1 = g_ort->SessionGetInputCount((OrtSession*)ctx->ort_session, &num_input_nodes);
    OrtStatusPtr status2 = g_ort->SessionGetOutputCount((OrtSession*)ctx->ort_session, &num_output_nodes);

    if (status1) {
        const char* msg = g_ort->GetErrorMessage(status1);
        fprintf(stderr, "ERROR: Failed to get input count: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status1);
        g_ort->ReleaseSession((OrtSession*)ctx->ort_session);
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
        return -1;
    }
    if (status2) {
        const char* msg = g_ort->GetErrorMessage(status2);
        fprintf(stderr, "ERROR: Failed to get output count: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status2);
        g_ort->ReleaseSession((OrtSession*)ctx->ort_session);
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
        return -1;
    }

    // Get input shape info
    OrtTypeInfo* input_type_info = NULL;
    OrtTensorTypeAndShapeInfo* input_shape_info = NULL;
    if (num_input_nodes > 0) {
        OrtStatusPtr status_shape = g_ort->SessionGetInputTypeInfo((OrtSession*)ctx->ort_session, 0, &input_type_info);
        if (!status_shape) {
            g_ort->CastTypeInfoToTensorInfo(input_type_info, &input_shape_info);
            size_t input_dims = 0;
            g_ort->GetDimensionsCount(input_shape_info, &input_dims);
            if (input_dims > 0) {
                int64_t* input_dims_arr = (int64_t*)malloc(input_dims * sizeof(int64_t));
                g_ort->GetDimensions(input_shape_info, input_dims_arr, input_dims);
                printf("INFO: Model input shape: [");
                for (size_t i = 0; i < input_dims; i++) {
                    printf("%ld", input_dims_arr[i]);
                    if (i < input_dims - 1) printf(", ");
                }
                printf("]\n");
                // Update model input size from actual model
                // ONNX models typically use NCHW format: [batch, channels, height, width]
                if (input_dims >= 4) {
                    ctx->input_height = (int)input_dims_arr[2];  // height
                    ctx->input_width = (int)input_dims_arr[3];    // width
                    printf("INFO: Using model input size: %dx%d (WxH)\n", ctx->input_width, ctx->input_height);
                }
                free(input_dims_arr);
            }
            g_ort->ReleaseTypeInfo(input_type_info);
        }
    }

    // Generate anchor boxes (priors) for UltraFace
    ctx->num_anchors = NUM_ANCHORS;
    ctx->anchor_boxes = malloc(NUM_ANCHORS * sizeof(AnchorBox));
    if (!ctx->anchor_boxes) {
        fprintf(stderr, "ERROR: Failed to allocate memory for anchor boxes\n");
        g_ort->ReleaseSession((OrtSession*)ctx->ort_session);
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
        return -1;
    }
    generate_anchor_boxes((AnchorBox*)ctx->anchor_boxes, ctx->input_width, ctx->input_height);
    printf("INFO: Generated %d anchor boxes\n", NUM_ANCHORS);

    printf("INFO: Face detection model loaded successfully\n");
    printf("INFO: Model: %s\n", model_path);
    printf("INFO: Input nodes: %zu, Output nodes: %zu\n", num_input_nodes, num_output_nodes);

    ctx->initialized = true;
    return 0;
}

// Decode anchor box offsets using SSD decoding formula
static void decode_anchor_box(const AnchorBox* anchor, const float* offsets, 
                               float* x1, float* y1, float* x2, float* y2) {
    // offsets = [tx, ty, tw, th] - these are the model's predictions
    float tx = offsets[0];
    float ty = offsets[1];
    float tw = offsets[2];
    float th = offsets[3];
    
    // SSD decoding formula:
    // final_center_x = anchor_center_x + tx * variance[0] * anchor_width
    // final_center_y = anchor_center_y + ty * variance[0] * anchor_height
    // final_width = anchor_width * exp(tw * variance[1])
    // final_height = anchor_height * exp(th * variance[1])
    
    float final_center_x = anchor->center_x + tx * VARIANCE[0] * anchor->width;
    float final_center_y = anchor->center_y + ty * VARIANCE[0] * anchor->height;
    float final_width = anchor->width * expf(tw * VARIANCE[1]);
    float final_height = anchor->height * expf(th * VARIANCE[1]);
    
    // Convert center+size to corner coordinates [x1, y1, x2, y2]
    *x1 = final_center_x - final_width / 2.0f;
    *y1 = final_center_y - final_height / 2.0f;
    *x2 = final_center_x + final_width / 2.0f;
    *y2 = final_center_y + final_height / 2.0f;
    
    // Clamp to [0, 1] range (coordinates are normalized)
    *x1 = fmaxf(0.0f, fminf(1.0f, *x1));
    *y1 = fmaxf(0.0f, fminf(1.0f, *y1));
    *x2 = fmaxf(0.0f, fminf(1.0f, *x2));
    *y2 = fmaxf(0.0f, fminf(1.0f, *y2));
}

// Reverse letterboxing transformation: convert coordinates from model input space back to original image space
static void reverse_letterbox(const LetterboxInfo* info, float* x1, float* y1, float* x2, float* y2,
                              int model_w, int model_h, int orig_w, int orig_h) {
    // Coordinates are in [0, 1] range relative to model input (320x320)
    // First convert to pixels in model input space
    float mx1 = *x1 * model_w;
    float my1 = *y1 * model_h;
    float mx2 = *x2 * model_w;
    float my2 = *y2 * model_h;
    
    // Remove padding (shift coordinates back to valid image area)
    mx1 -= info->pad_x;
    my1 -= info->pad_y;
    mx2 -= info->pad_x;
    my2 -= info->pad_y;
    
    // Clamp coordinates to valid image area in model space before scaling
    // This ensures we don't transform padding area coordinates
    float resized_w = orig_w * info->scale;
    float resized_h = orig_h * info->scale;
    mx1 = fmaxf(0.0f, fminf(resized_w, mx1));
    my1 = fmaxf(0.0f, fminf(resized_h, my1));
    mx2 = fmaxf(0.0f, fminf(resized_w, mx2));
    my2 = fmaxf(0.0f, fminf(resized_h, my2));
    
    // Scale back to original image size
    *x1 = mx1 / info->scale;
    *y1 = my1 / info->scale;
    *x2 = mx2 / info->scale;
    *y2 = my2 / info->scale;
    
    // Final clamp to original image bounds (safety check)
    *x1 = fmaxf(0.0f, fminf(orig_w, *x1));
    *y1 = fmaxf(0.0f, fminf(orig_h, *y1));
    *x2 = fmaxf(0.0f, fminf(orig_w, *x2));
    *y2 = fmaxf(0.0f, fminf(orig_h, *y2));
}

int face_detection_detect(FaceDetectionContext* ctx, 
                          const uint8_t* frame_data,
                          FaceBox* faces, 
                          int max_faces) {
    if (!ctx || !ctx->initialized || !frame_data || !faces || max_faces <= 0 || !g_ort) {
        return 0;
    }

    // Preprocess frame - use actual model input dimensions
    int input_width = ctx->input_width > 0 ? ctx->input_width : MODEL_INPUT_SIZE;
    int input_height = ctx->input_height > 0 ? ctx->input_height : MODEL_INPUT_SIZE;
    size_t input_buffer_size = input_width * input_height * MODEL_INPUT_CHANNELS;
    float* input_data = (float*)malloc(input_buffer_size * sizeof(float));
    if (!input_data) {
        fprintf(stderr, "ERROR: Failed to allocate input buffer\n");
        return 0;
    }

    // Preprocess with letterboxing (maintain aspect ratio with padding)
    LetterboxInfo letterbox_info = preprocess_frame_letterbox(
        frame_data, input_data, FRAME_WIDTH, FRAME_HEIGHT, input_width, input_height);

    // Create input tensor - use actual model input size [batch, channels, height, width]
    int64_t input_shape[] = {1, 3, input_height, input_width};
    size_t input_shape_len = sizeof(input_shape) / sizeof(input_shape[0]);
    size_t input_data_size = input_width * input_height * MODEL_INPUT_CHANNELS * sizeof(float);

    OrtValue* input_tensor = NULL;
    OrtMemoryInfo* memory_info = NULL;
    OrtStatusPtr status = g_ort->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &memory_info);
    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Failed to create memory info: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        free(input_data);
        return 0;
    }

    status = g_ort->CreateTensorWithDataAsOrtValue(
        memory_info,
        input_data,
        input_data_size,
        input_shape, input_shape_len,
        ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,
        &input_tensor
    );
    
    g_ort->ReleaseMemoryInfo(memory_info);

    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Failed to create input tensor: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        free(input_data);
        return 0;
    }

    // Get input/output names (query from model)
    char* input_name = NULL;
    char* scores_name = NULL;
    char* boxes_name = NULL;
    
    OrtStatusPtr status1 = g_ort->SessionGetInputName((OrtSession*)ctx->ort_session, 0, (OrtAllocator*)ctx->ort_allocator, &input_name);
    OrtStatusPtr status2 = g_ort->SessionGetOutputName((OrtSession*)ctx->ort_session, 0, (OrtAllocator*)ctx->ort_allocator, &scores_name);
    OrtStatusPtr status3 = g_ort->SessionGetOutputName((OrtSession*)ctx->ort_session, 1, (OrtAllocator*)ctx->ort_allocator, &boxes_name);

    // Fallback to default names if query fails (UltraFace uses 'scores' and 'boxes')
    const char* input_name_final = "input";
    const char* scores_name_final = "scores";
    const char* boxes_name_final = "boxes";
    bool free_input_name = false;
    bool free_scores_name = false;
    bool free_boxes_name = false;

    if (status1 == NULL && input_name) {
        input_name_final = input_name;
        free_input_name = true;
    } else if (status1 != NULL) {
        g_ort->ReleaseStatus(status1);
    }
    
    if (status2 == NULL && scores_name) {
        scores_name_final = scores_name;
        free_scores_name = true;
    } else if (status2 != NULL) {
        g_ort->ReleaseStatus(status2);
    }

    if (status3 == NULL && boxes_name) {
        boxes_name_final = boxes_name;
        free_boxes_name = true;
    } else if (status3 != NULL) {
        g_ort->ReleaseStatus(status3);
    }

    // UltraFace model has 2 outputs: scores [1, 4420, 2] and boxes [1, 4420, 4]
    const char* input_names[] = {input_name_final};
    const OrtValue* input_tensors[] = {input_tensor};
    const char* output_names[] = {scores_name_final, boxes_name_final};
    OrtValue* output_tensors[2] = {NULL, NULL};

    // Run inference - get both scores and boxes
    status = g_ort->Run((OrtSession*)ctx->ort_session, NULL,
                        input_names, input_tensors, 1,
                        output_names, 2, output_tensors);

    if (status) {
        const char* msg = g_ort->GetErrorMessage(status);
        fprintf(stderr, "ERROR: Inference failed: %s\n", msg ? msg : "Unknown error");
        g_ort->ReleaseStatus(status);
        g_ort->ReleaseValue(input_tensor);
        if (free_input_name) g_ort->AllocatorFree((OrtAllocator*)ctx->ort_allocator, (void*)input_name);
        if (free_scores_name) g_ort->AllocatorFree((OrtAllocator*)ctx->ort_allocator, (void*)scores_name);
        if (free_boxes_name) g_ort->AllocatorFree((OrtAllocator*)ctx->ort_allocator, (void*)boxes_name);
        free(input_data);
        return 0;
    }

    // Get scores tensor data [1, 4420, 2] - 2 classes: [background, face]
    float* scores_data = NULL;
    g_ort->GetTensorMutableData(output_tensors[0], (void**)&scores_data);

    // Get boxes tensor data [1, 4420, 4] - these are OFFSETS, not coordinates!
    // Format: [tx, ty, tw, th] - offsets relative to anchor boxes
    float* boxes_data = NULL;
    g_ort->GetTensorMutableData(output_tensors[1], (void**)&boxes_data);

    // Parse UltraFace outputs with proper anchor box decoding
    // scores: [1, 4420, 2] - scores_data[i*2 + 0] = background, scores_data[i*2 + 1] = face
    // boxes: [1, 4420, 4] - boxes_data[i*4 + 0] = tx, boxes_data[i*4 + 1] = ty,
    //                        boxes_data[i*4 + 2] = tw, boxes_data[i*4 + 3] = th (offsets)
    int num_detections = 0;
    float max_conf = 0.0f;
    int max_conf_idx = -1;

    // Process all anchors with proper decoding
    for (int i = 0; i < ctx->num_anchors && num_detections < max_faces; i++) {
        // Get raw scores (background and face)
        float bg_score = scores_data[i * 2 + 0];
        float face_score = scores_data[i * 2 + 1];
        
        // Apply softmax to get probability
        float max_score = fmaxf(bg_score, face_score);
        float exp_bg = expf(bg_score - max_score);
        float exp_face = expf(face_score - max_score);
        float face_conf = exp_face / (exp_bg + exp_face);
        
        // Track max confidence for debugging
        if (face_conf > max_conf) {
            max_conf = face_conf;
            max_conf_idx = i;
        }
        
        // Apply confidence threshold
        if (face_conf > FACE_CONFIDENCE_THRESHOLD) {
            // Get the anchor box (prior) for this detection
            AnchorBox* anchors = (AnchorBox*)ctx->anchor_boxes;
            const AnchorBox* anchor = &anchors[i];
            
            // Get the model's predicted offsets [tx, ty, tw, th]
            const float* offsets = &boxes_data[i * 4];
            
            // Decode the bounding box using SSD decoding formula
            float x1, y1, x2, y2;
            decode_anchor_box(anchor, offsets, &x1, &y1, &x2, &y2);
            
            // Validate decoded box
            if (x2 > x1 && y2 > y1 && x1 >= 0.0f && y1 >= 0.0f && 
                x1 <= 1.0f && y1 <= 1.0f && x2 <= 1.0f && y2 <= 1.0f) {
                
                // Reverse letterboxing transformation: convert from model input space to original image space
                reverse_letterbox(&letterbox_info, &x1, &y1, &x2, &y2,
                                   input_width, input_height, FRAME_WIDTH, FRAME_HEIGHT);
                
                // Basic validation: ensure box is valid after transformation
                float box_width = x2 - x1;
                float box_height = y2 - y1;
                
                // More lenient boundary check - allow slight overflow due to rounding
                bool valid_bounds = (x1 >= -5.0f && y1 >= -5.0f && 
                                     x2 <= FRAME_WIDTH + 5.0f && y2 <= FRAME_HEIGHT + 5.0f &&
                                     x1 < x2 && y1 < y2);
                
                if (box_width > 0 && box_height > 0 && 
                    box_width >= MIN_BOX_SIZE && box_height >= MIN_BOX_SIZE &&
                    valid_bounds) {
                    
                    // Filter by aspect ratio: faces are roughly square, objects are often wide/tall rectangles
                    float aspect_ratio = box_width / box_height;
                    if (aspect_ratio >= MIN_BOX_ASPECT_RATIO && 
                        aspect_ratio <= MAX_BOX_ASPECT_RATIO) {
                        
                        // Clamp coordinates to valid bounds before storing
                        float clamped_x1 = fmaxf(0.0f, fminf(FRAME_WIDTH, x1));
                        float clamped_y1 = fmaxf(0.0f, fminf(FRAME_HEIGHT, y1));
                        float clamped_x2 = fmaxf(0.0f, fminf(FRAME_WIDTH, x2));
                        float clamped_y2 = fmaxf(0.0f, fminf(FRAME_HEIGHT, y2));
                        
                        // Ensure box is still valid after clamping
                        if (clamped_x2 > clamped_x1 && clamped_y2 > clamped_y1) {
                            // Store detection
                            faces[num_detections].x1 = clamped_x1;
                            faces[num_detections].y1 = clamped_y1;
                            faces[num_detections].x2 = clamped_x2;
                            faces[num_detections].y2 = clamped_y2;
                            faces[num_detections].confidence = face_conf;
                            num_detections++;
                        }
                    }
                }
            }
        }
    }

    // Debug output (only first time or when max confidence changes significantly)
    static float last_max_conf = 0.0f;
    static int debug_count = 0;
    int detections_before_nms = num_detections;
    if (debug_count < 5 || (max_conf > 0.1f && max_conf != last_max_conf)) {
        fprintf(stderr, "DEBUG: Max confidence: %.4f at anchor %d, detections before NMS: %d\n", 
                max_conf, max_conf_idx, detections_before_nms);
        if (max_conf_idx >= 0) {
            // Show decoded coordinates for debugging
            AnchorBox* anchors = (AnchorBox*)ctx->anchor_boxes;
            const AnchorBox* anchor = &anchors[max_conf_idx];
            const float* offsets = &boxes_data[max_conf_idx * 4];
            float dbg_x1, dbg_y1, dbg_x2, dbg_y2;
            decode_anchor_box(anchor, offsets, &dbg_x1, &dbg_y1, &dbg_x2, &dbg_y2);
            reverse_letterbox(&letterbox_info, &dbg_x1, &dbg_y1, &dbg_x2, &dbg_y2,
                              input_width, input_height, FRAME_WIDTH, FRAME_HEIGHT);
            fprintf(stderr, "DEBUG: Sample decoded box (original frame): [%.1f, %.1f, %.1f, %.1f]\n",
                    dbg_x1, dbg_y1, dbg_x2, dbg_y2);
        }
        debug_count++;
        last_max_conf = max_conf;
    }

    // Sort by confidence before NMS (keep highest confidence detections)
    qsort(faces, num_detections, sizeof(FaceBox), compare_boxes);
    
    // Apply NMS
    num_detections = apply_nms(faces, num_detections, NMS_THRESHOLD);
    
    // Cap maximum detections (take top N by confidence)
    if (num_detections > MAX_DETECTIONS_AFTER_NMS) {
        num_detections = MAX_DETECTIONS_AFTER_NMS;
    }
    
    // Debug: Show NMS effect
    static int nms_debug_count = 0;
    if (nms_debug_count < 5 && detections_before_nms > 0) {
        fprintf(stderr, "DEBUG: After NMS: %d detections (was %d)\n", num_detections, detections_before_nms);
        if (num_detections > 0) {
            fprintf(stderr, "DEBUG: First detection: conf=%.3f, box=[%.1f,%.1f,%.1f,%.1f]\n",
                    faces[0].confidence, faces[0].x1, faces[0].y1, faces[0].x2, faces[0].y2);
        }
        nms_debug_count++;
    }

    // Cleanup
    g_ort->ReleaseValue(input_tensor);
    g_ort->ReleaseValue(output_tensors[0]);
    g_ort->ReleaseValue(output_tensors[1]);
    if (free_input_name) g_ort->AllocatorFree((OrtAllocator*)ctx->ort_allocator, (void*)input_name);
    if (free_scores_name) g_ort->AllocatorFree((OrtAllocator*)ctx->ort_allocator, (void*)scores_name);
    if (free_boxes_name) g_ort->AllocatorFree((OrtAllocator*)ctx->ort_allocator, (void*)boxes_name);
    free(input_data);

    return num_detections;
}

void face_detection_cleanup(FaceDetectionContext* ctx) {
    if (!ctx || !g_ort) return;

    if (ctx->anchor_boxes) {
        free(ctx->anchor_boxes);
        ctx->anchor_boxes = NULL;
    }

    if (ctx->ort_session) {
        g_ort->ReleaseSession((OrtSession*)ctx->ort_session);
    }

    if (ctx->ort_env) {
        g_ort->ReleaseEnv((OrtEnv*)ctx->ort_env);
    }

    ctx->initialized = false;
    printf("INFO: Face detection cleaned up\n");
}
