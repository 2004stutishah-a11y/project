#ifndef RTSP_HANDLER_H
#define RTSP_HANDLER_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_URL_LENGTH 512
#define FRAME_WIDTH 1280
#define FRAME_HEIGHT 720

typedef struct {
    void* av_format_ctx;
    void* av_codec_ctx;
    void* av_frame;
    void* av_packet;
    int video_stream_idx;
    bool initialized;
    char rtsp_url[MAX_URL_LENGTH];
} RTSPContext;

/**
 * Initialize RTSP stream handler
 * @param ctx RTSP context pointer
 * @param url RTSP stream URL
 * @return 0 on success, -1 on failure
 */
int rtsp_init(RTSPContext* ctx, const char* url);

/**
 * Read next frame from RTSP stream
 * @param ctx RTSP context pointer
 * @param frame_data Output buffer (RGB24 format, 1280x720)
 * @return 0 on success, -1 on EOF, -2 on error
 */
int rtsp_read_frame(RTSPContext* ctx, uint8_t* frame_data);

/**
 * Cleanup RTSP resources
 * @param ctx RTSP context pointer
 */
void rtsp_cleanup(RTSPContext* ctx);

#endif // RTSP_HANDLER_H

