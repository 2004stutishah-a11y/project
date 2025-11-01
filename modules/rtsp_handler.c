#include "rtsp_handler.h"
#include "common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

// FFmpeg includes
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>

int rtsp_init(RTSPContext* ctx, const char* url) {
    if (!ctx || !url) {
        fprintf(stderr, "ERROR: Invalid parameters for rtsp_init\n");
        return -1;
    }

    memset(ctx, 0, sizeof(RTSPContext));
    strncpy(ctx->rtsp_url, url, MAX_URL_LENGTH - 1);

    // Initialize FFmpeg network (av_register_all() deprecated in newer versions)
    avformat_network_init();

    // Allocate format context
    AVFormatContext* format_ctx = avformat_alloc_context();
    if (!format_ctx) {
        fprintf(stderr, "ERROR: Failed to allocate format context\n");
        return -1;
    }

    // Set RTSP options
    AVDictionary* opts = NULL;
    av_dict_set(&opts, "rtsp_transport", "tcp", 0);
    av_dict_set(&opts, "stimeout", "5000000", 0);  // 5 second timeout
    av_dict_set(&opts, "max_delay", "500000", 0);

    // Open RTSP stream
    if (avformat_open_input(&format_ctx, url, NULL, &opts) < 0) {
        fprintf(stderr, "ERROR: Could not open RTSP stream: %s\n", url);
        avformat_free_context(format_ctx);
        av_dict_free(&opts);
        return -1;
    }

    av_dict_free(&opts);

    // Find stream info
    if (avformat_find_stream_info(format_ctx, NULL) < 0) {
        fprintf(stderr, "ERROR: Could not find stream info\n");
        avformat_close_input(&format_ctx);
        return -1;
    }

    // Find video stream
    int video_stream_idx = -1;
    AVCodec* codec = NULL;
    AVCodecContext* codec_ctx = NULL;

    for (unsigned int i = 0; i < format_ctx->nb_streams; i++) {
        if (format_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            video_stream_idx = i;
            codec = avcodec_find_decoder(format_ctx->streams[i]->codecpar->codec_id);
            if (!codec) {
                fprintf(stderr, "ERROR: Unsupported codec\n");
                avformat_close_input(&format_ctx);
                return -1;
            }
            break;
        }
    }

    if (video_stream_idx == -1) {
        fprintf(stderr, "ERROR: No video stream found\n");
        avformat_close_input(&format_ctx);
        return -1;
    }

    // Allocate codec context
    codec_ctx = avcodec_alloc_context3(codec);
    if (!codec_ctx) {
        fprintf(stderr, "ERROR: Failed to allocate codec context\n");
        avformat_close_input(&format_ctx);
        return -1;
    }

    // Copy codec parameters
    if (avcodec_parameters_to_context(codec_ctx, format_ctx->streams[video_stream_idx]->codecpar) < 0) {
        fprintf(stderr, "ERROR: Failed to copy codec parameters\n");
        avcodec_free_context(&codec_ctx);
        avformat_close_input(&format_ctx);
        return -1;
    }

    // Open codec
    if (avcodec_open2(codec_ctx, codec, NULL) < 0) {
        fprintf(stderr, "ERROR: Failed to open codec\n");
        avcodec_free_context(&codec_ctx);
        avformat_close_input(&format_ctx);
        return -1;
    }

    // Allocate frame and packet
    AVFrame* frame = av_frame_alloc();
    AVPacket* packet = av_packet_alloc();

    if (!frame || !packet) {
        fprintf(stderr, "ERROR: Failed to allocate frame/packet\n");
        if (frame) av_frame_free(&frame);
        if (packet) av_packet_free(&packet);
        avcodec_free_context(&codec_ctx);
        avformat_close_input(&format_ctx);
        return -1;
    }

    ctx->av_format_ctx = format_ctx;
    ctx->av_codec_ctx = codec_ctx;
    ctx->av_frame = frame;
    ctx->av_packet = packet;
    ctx->video_stream_idx = video_stream_idx;
    ctx->initialized = true;

    printf("INFO: RTSP stream initialized successfully\n");
    printf("INFO: Codec: %s, Resolution: %dx%d\n", 
           codec->name, codec_ctx->width, codec_ctx->height);

    return 0;
}

int rtsp_read_frame(RTSPContext* ctx, uint8_t* frame_data) {
    if (!ctx || !ctx->initialized || !frame_data) {
        return -2;
    }

    AVFormatContext* format_ctx = (AVFormatContext*)ctx->av_format_ctx;
    AVCodecContext* codec_ctx = (AVCodecContext*)ctx->av_codec_ctx;
    AVFrame* frame = (AVFrame*)ctx->av_frame;
    AVPacket* packet = (AVPacket*)ctx->av_packet;
    int video_stream_idx = ctx->video_stream_idx;

    // Read packets until we get a video frame
    while (av_read_frame(format_ctx, packet) >= 0) {
        if (packet->stream_index == video_stream_idx) {
            // Send packet to decoder
            int ret = avcodec_send_packet(codec_ctx, packet);
            if (ret < 0) {
                av_packet_unref(packet);
                continue;
            }

            // Receive decoded frame
            ret = avcodec_receive_frame(codec_ctx, frame);
            if (ret == 0) {
                // Convert frame to RGB24
                struct SwsContext* sws_ctx = sws_getContext(
                    codec_ctx->width, codec_ctx->height, codec_ctx->pix_fmt,
                    FRAME_WIDTH, FRAME_HEIGHT, AV_PIX_FMT_RGB24,
                    SWS_BILINEAR, NULL, NULL, NULL
                );

                if (!sws_ctx) {
                    av_packet_unref(packet);
                    return -2;
                }

                uint8_t* dst_data[4] = {frame_data, NULL, NULL, NULL};
                int dst_linesize[4] = {FRAME_WIDTH * 3, 0, 0, 0};

                sws_scale(sws_ctx,
                         (const uint8_t* const*)frame->data, frame->linesize,
                         0, codec_ctx->height,
                         dst_data, dst_linesize);

                sws_freeContext(sws_ctx);
                av_packet_unref(packet);
                return 0;
            } else if (ret == AVERROR(EAGAIN)) {
                // Need more packets
                av_packet_unref(packet);
                continue;
            } else {
                av_packet_unref(packet);
                continue;
            }
        }
        av_packet_unref(packet);
    }

    return -1;  // EOF
}

void rtsp_cleanup(RTSPContext* ctx) {
    if (!ctx) return;

    if (ctx->av_packet) {
        av_packet_free((AVPacket**)&ctx->av_packet);
    }

    if (ctx->av_frame) {
        av_frame_free((AVFrame**)&ctx->av_frame);
    }

    if (ctx->av_codec_ctx) {
        avcodec_free_context((AVCodecContext**)&ctx->av_codec_ctx);
    }

    if (ctx->av_format_ctx) {
        avformat_close_input((AVFormatContext**)&ctx->av_format_ctx);
    }

    avformat_network_deinit();
    ctx->initialized = false;
    printf("INFO: RTSP handler cleaned up\n");
}

