#ifndef VIDEO_DISPLAY_H
#define VIDEO_DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include "face_detection.h"

#define DISPLAY_WIDTH 1280
#define DISPLAY_HEIGHT 720

typedef struct {
    void* window;
    void* renderer;
    void* texture;
    bool initialized;
} VideoDisplay;

/**
 * Initialize video display window
 * @param display Video display context pointer
 * @param width Window width
 * @param height Window height
 * @param title Window title
 * @return 0 on success, -1 on failure
 */
int video_display_init(VideoDisplay* display, int width, int height, const char* title);

/**
 * Draw frame with bounding boxes and face count
 * @param display Video display context pointer
 * @param frame_data RGB24 frame data (1280x720)
 * @param faces Array of detected faces
 * @param num_faces Number of faces detected
 * @return 0 on success, -1 on failure
 */
int video_display_frame(VideoDisplay* display, 
                        const uint8_t* frame_data,
                        const FaceBox* faces,
                        int num_faces);

/**
 * Check if window should close (user closed window)
 * @param display Video display context pointer
 * @return true if window should close
 */
bool video_display_should_close(VideoDisplay* display);

/**
 * Cleanup video display resources
 * @param display Video display context pointer
 */
void video_display_cleanup(VideoDisplay* display);

#endif // VIDEO_DISPLAY_H

