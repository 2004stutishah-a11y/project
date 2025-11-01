#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <stdint.h>

#include "rtsp_handler.h"
#include "face_detection.h"
#include "api_handler.h"
#include "logger.h"
#include "video_display.h"
#include "common.h"

// Global variables for cleanup on signal
static RTSPContext* g_rtsp_ctx = NULL;
static FaceDetectionContext* g_face_ctx = NULL;
static bool g_running = true;

// Signal handler for graceful shutdown
void signal_handler(int sig) {
    printf("\nINFO: Received signal %d, shutting down gracefully...\n", sig);
    g_running = false;
}

// Print usage
void print_usage(const char* program_name) {
    printf("Usage: %s [OPTIONS]\n", program_name);
    printf("\nOptions:\n");
    printf("  -m, --model PATH      Path to ONNX model file (required)\n");
    printf("  -u, --url URL         RTSP stream URL (default: rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264)\n");
    printf("  -c, --camera-ip IP    Camera IP address (default: RTSP-VSPL-127053-PBRYG.torqueverse.dev)\n");
    printf("  -s, --server-ip IP    Server IP address (default: 127.0.0.1)\n");
    printf("  -l, --log PATH        Log file path (default: face_detection.log)\n");
    printf("  -h, --help            Show this help message\n");
    printf("\nExample:\n");
    printf("  %s -m models/ultraface_320.onnx -u rtsp://... -c camera.example.com -s 127.0.0.1\n", program_name);
}

int main(int argc, char* argv[]) {
    // Default values
    const char* model_path = NULL;
    const char* rtsp_url = "rtsp://admin:@RTSP-VSPL-127053-PBRYG.torqueverse.dev:7053/ch0_0.264";
    const char* camera_ip = "RTSP-VSPL-127053-PBRYG.torqueverse.dev";
    const char* server_ip = "127.0.0.1";
    const char* log_path = "face_detection.log";

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--model") == 0) {
            if (i + 1 < argc) {
                model_path = argv[++i];
            } else {
                fprintf(stderr, "ERROR: -m requires a model path\n");
                print_usage(argv[0]);
                return 1;
            }
        } else if (strcmp(argv[i], "-u") == 0 || strcmp(argv[i], "--url") == 0) {
            if (i + 1 < argc) {
                rtsp_url = argv[++i];
            }
        } else if (strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--camera-ip") == 0) {
            if (i + 1 < argc) {
                camera_ip = argv[++i];
            }
        } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--server-ip") == 0) {
            if (i + 1 < argc) {
                server_ip = argv[++i];
            }
        } else if (strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "--log") == 0) {
            if (i + 1 < argc) {
                log_path = argv[++i];
            }
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        }
    }

    // Validate required parameters
    if (!model_path) {
        fprintf(stderr, "ERROR: Model path is required (-m option)\n");
        print_usage(argv[0]);
        return 1;
    }

    // Set up signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("========================================\n");
    printf("Real-Time Face Detection System\n");
    printf("========================================\n");
    printf("Model: %s\n", model_path);
    printf("RTSP URL: %s\n", rtsp_url);
    printf("Camera IP: %s\n", camera_ip);
    printf("Server IP: %s\n", server_ip);
    printf("Log file: %s\n", log_path);
    printf("========================================\n\n");

    // Initialize modules
    RTSPContext rtsp_ctx;
    FaceDetectionContext face_ctx;
    VideoDisplay video_display;
    g_rtsp_ctx = &rtsp_ctx;
    g_face_ctx = &face_ctx;

    if (logger_init(log_path) < 0) {
        fprintf(stderr, "ERROR: Failed to initialize logger\n");
        return 1;
    }

    if (api_handler_init() < 0) {
        fprintf(stderr, "ERROR: Failed to initialize API handler\n");
        logger_cleanup();
        return 1;
    }

    if (rtsp_init(&rtsp_ctx, rtsp_url) < 0) {
        fprintf(stderr, "ERROR: Failed to initialize RTSP stream\n");
        api_handler_cleanup();
        logger_cleanup();
        return 1;
    }

    if (face_detection_init(&face_ctx, model_path) < 0) {
        fprintf(stderr, "ERROR: Failed to initialize face detection\n");
        rtsp_cleanup(&rtsp_ctx);
        api_handler_cleanup();
        logger_cleanup();
        return 1;
    }

    // Initialize video display
    if (video_display_init(&video_display, FRAME_WIDTH, FRAME_HEIGHT, "Face Detection - RTSP Stream") < 0) {
        fprintf(stderr, "ERROR: Failed to initialize video display\n");
        face_detection_cleanup(&face_ctx);
        rtsp_cleanup(&rtsp_ctx);
        api_handler_cleanup();
        logger_cleanup();
        return 1;
    }

    // Trigger API call to enable bounding boxes (non-critical, continue if it fails)
    printf("\nINFO: Attempting to enable bounding boxes API...\n");
    api_update_boxes(camera_ip, server_ip);  // Result doesn't block execution

    // Frame buffer
    uint8_t* frame_data = (uint8_t*)malloc(FRAME_SIZE);
    if (!frame_data) {
        fprintf(stderr, "ERROR: Failed to allocate frame buffer\n");
        face_detection_cleanup(&face_ctx);
        rtsp_cleanup(&rtsp_ctx);
        api_handler_cleanup();
        logger_cleanup();
        return 1;
    }

    // Face detection buffer
    FaceBox faces[MAX_FACES];

    // Main processing loop
    uint64_t frame_number = 0;
    time_t last_api_call = 0;
    const int API_UPDATE_INTERVAL = 30;  // Update API every 30 seconds

    printf("\nINFO: Starting face detection loop...\n");
    printf("Press Ctrl+C to stop\n\n");

    while (g_running) {
        // Read frame from RTSP stream
        int ret = rtsp_read_frame(&rtsp_ctx, frame_data);
        if (ret < 0) {
            if (ret == -1) {
                fprintf(stderr, "WARNING: End of stream reached, reconnecting...\n");
                rtsp_cleanup(&rtsp_ctx);
                sleep(2);
                if (rtsp_init(&rtsp_ctx, rtsp_url) < 0) {
                    fprintf(stderr, "ERROR: Failed to reconnect to RTSP stream\n");
                    break;
                }
                continue;
            } else {
                fprintf(stderr, "WARNING: Error reading frame, skipping...\n");
                continue;
            }
        }

        frame_number++;

        // Detect faces
        int num_faces = face_detection_detect(&face_ctx, frame_data, faces, MAX_FACES);

        // Display frame with bounding boxes and face count
        int display_ret = video_display_frame(&video_display, frame_data, faces, num_faces);
        if (display_ret == -2) {
            // User closed window
            printf("\nINFO: Video window closed by user\n");
            g_running = false;
            break;
        }

        // Display face count (real-time in terminal)
        logger_display_face_count(num_faces);

        // Log face count to file
        logger_log_face_count(frame_number, num_faces, NULL);

        // Update API periodically (silently fail if API is not available)
        time_t now = time(NULL);
        if (now - last_api_call >= API_UPDATE_INTERVAL) {
            api_update_boxes(camera_ip, server_ip);  // Non-blocking, errors logged but don't stop execution
            last_api_call = now;
        }

        // Small delay to prevent CPU spinning
        usleep(33000);  // ~30 FPS max
    }

    // Cleanup
    printf("\n\nINFO: Cleaning up resources...\n");
    free(frame_data);
    video_display_cleanup(&video_display);
    face_detection_cleanup(&face_ctx);
    rtsp_cleanup(&rtsp_ctx);
    api_handler_cleanup();
    logger_cleanup();

    printf("INFO: Application exited successfully\n");
    return 0;
}

