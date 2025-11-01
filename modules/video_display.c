#include "video_display.h"
#include "common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

int video_display_init(VideoDisplay* display, int width, int height, const char* title) {
    if (!display || !title) {
        fprintf(stderr, "ERROR: Invalid parameters for video_display_init\n");
        return -1;
    }

    memset(display, 0, sizeof(VideoDisplay));

    // Initialize SDL
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "ERROR: SDL initialization failed: %s\n", SDL_GetError());
        return -1;
    }

    // Initialize SDL_ttf for text rendering
    if (TTF_Init() < 0) {
        fprintf(stderr, "WARNING: TTF initialization failed: %s (text display disabled)\n", TTF_GetError());
    }

    // Create window
    SDL_Window* window = SDL_CreateWindow(
        title,
        SDL_WINDOWPOS_UNDEFINED,
        SDL_WINDOWPOS_UNDEFINED,
        width, height,
        SDL_WINDOW_RESIZABLE
    );

    if (!window) {
        fprintf(stderr, "ERROR: Failed to create window: %s\n", SDL_GetError());
        SDL_Quit();
        return -1;
    }

    // Create renderer
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }

    if (!renderer) {
        fprintf(stderr, "ERROR: Failed to create renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    // Create texture for frame data
    SDL_Texture* texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING,
        width, height
    );

    if (!texture) {
        fprintf(stderr, "ERROR: Failed to create texture: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    display->window = window;
    display->renderer = renderer;
    display->texture = texture;
    display->initialized = true;

    printf("INFO: Video display initialized (%dx%d)\n", width, height);
    return 0;
}

int video_display_frame(VideoDisplay* display, 
                        const uint8_t* frame_data,
                        const FaceBox* faces,
                        int num_faces) {
    if (!display || !display->initialized || !frame_data) {
        return -1;
    }

    SDL_Renderer* renderer = (SDL_Renderer*)display->renderer;
    SDL_Texture* texture = (SDL_Texture*)display->texture;

    // Create a copy of frame data to draw on
    uint8_t* draw_frame = (uint8_t*)malloc(FRAME_SIZE);
    if (!draw_frame) {
        return -1;
    }
    memcpy(draw_frame, frame_data, FRAME_SIZE);

    // Draw bounding boxes on faces
    for (int i = 0; i < num_faces; i++) {
        int x1 = (int)faces[i].x1;
        int y1 = (int)faces[i].y1;
        int x2 = (int)faces[i].x2;
        int y2 = (int)faces[i].y2;

        // Clamp to frame bounds
        x1 = x1 < 0 ? 0 : (x1 >= FRAME_WIDTH ? FRAME_WIDTH - 1 : x1);
        y1 = y1 < 0 ? 0 : (y1 >= FRAME_HEIGHT ? FRAME_HEIGHT - 1 : y1);
        x2 = x2 < 0 ? 0 : (x2 >= FRAME_WIDTH ? FRAME_WIDTH - 1 : x2);
        y2 = y2 < 0 ? 0 : (y2 >= FRAME_HEIGHT ? FRAME_HEIGHT - 1 : y2);

        if (x2 > x1 && y2 > y1) {
            // Draw rectangle borders (RGB: Green color)
            int thickness = 3;
            // Top edge
            for (int x = x1; x < x2 && x < FRAME_WIDTH; x++) {
                for (int t = 0; t < thickness && (y1 + t) < FRAME_HEIGHT; t++) {
                    int idx = ((y1 + t) * FRAME_WIDTH + x) * 3;
                    draw_frame[idx + 0] = 0;     // R
                    draw_frame[idx + 1] = 255; // G
                    draw_frame[idx + 2] = 0;    // B
                }
            }
            // Bottom edge
            for (int x = x1; x < x2 && x < FRAME_WIDTH; x++) {
                for (int t = 0; t < thickness && (y2 - t) >= 0; t++) {
                    int idx = ((y2 - t) * FRAME_WIDTH + x) * 3;
                    draw_frame[idx + 0] = 0;     // R
                    draw_frame[idx + 1] = 255;   // G
                    draw_frame[idx + 2] = 0;      // B
                }
            }
            // Left edge
            for (int y = y1; y < y2 && y < FRAME_HEIGHT; y++) {
                for (int t = 0; t < thickness && (x1 + t) < FRAME_WIDTH; t++) {
                    int idx = (y * FRAME_WIDTH + (x1 + t)) * 3;
                    draw_frame[idx + 0] = 0;     // R
                    draw_frame[idx + 1] = 255;   // G
                    draw_frame[idx + 2] = 0;      // B
                }
            }
            // Right edge
            for (int y = y1; y < y2 && y < FRAME_HEIGHT; y++) {
                for (int t = 0; t < thickness && (x2 - t) >= 0; t++) {
                    int idx = (y * FRAME_WIDTH + (x2 - t)) * 3;
                    draw_frame[idx + 0] = 0;     // R
                    draw_frame[idx + 1] = 255;   // G
                    draw_frame[idx + 2] = 0;      // B
                }
            }
        }
    }

    // Update texture with frame data
    SDL_UpdateTexture(texture, NULL, draw_frame, FRAME_WIDTH * 3);

    // Clear renderer
    SDL_RenderClear(renderer);

    // Copy texture to renderer
    SDL_RenderCopy(renderer, texture, NULL, NULL);

    // Draw face count text overlay
    char count_text[64];
    snprintf(count_text, sizeof(count_text), "Persons: %d", num_faces);
    
    // Draw semi-transparent black background for text
    SDL_Rect text_bg = {10, 10, 200, 45};
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 180);
    SDL_RenderFillRect(renderer, &text_bg);

    // Draw text border
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawRect(renderer, &text_bg);

    // Simple bitmap font rendering for numbers (7-segment style)
    // Render "Persons: " label
    int base_x = 20;
    int base_y = 20;
    
    // Draw "Persons: " text using simple rectangles
    SDL_SetRenderDrawColor(renderer, 0, 255, 0, 255);
    
    // Draw label background
    SDL_Rect label_bg = {base_x, base_y, 100, 15};
    SDL_SetRenderDrawColor(renderer, 0, 100, 0, 100);
    SDL_RenderFillRect(renderer, &label_bg);
    
    // Draw number using simple bitmap font
    SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);  // Yellow for number
    int num_x = base_x + 110;
    int num_y = base_y;
    
    // Simple digit rendering: draw each digit as filled rectangles
    int num = num_faces;
    if (num > 99) num = 99;  // Cap at 99
    
    // Draw tens digit if >= 10
    if (num >= 10) {
        int tens = num / 10;
        // Draw digit as vertical bars
        for (int i = 0; i < tens && i < 9; i++) {
            SDL_Rect bar = {num_x + i * 6, num_y, 4, 12};
            SDL_RenderFillRect(renderer, &bar);
        }
        num_x += (tens * 6) + 8;
    }
    
    // Draw ones digit
    int ones = num % 10;
    for (int i = 0; i < ones && i < 9; i++) {
        SDL_Rect bar = {num_x + i * 6, num_y, 4, 12};
        SDL_RenderFillRect(renderer, &bar);
    }
    
    // If we have SDL_ttf, use it for better text rendering
    static TTF_Font* font = NULL;
    static int font_initialized = 0;
    
    if (!font_initialized) {
        font_initialized = 1;
        // Try to load a system font
        const char* font_paths[] = {
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
            "/usr/share/fonts/truetype/ttf-dejavu/DejaVuSans-Bold.ttf",
            NULL
        };
        
        for (int i = 0; font_paths[i]; i++) {
            font = TTF_OpenFont(font_paths[i], 24);
            if (font) break;
        }
    }
    
    if (font) {
        SDL_Color text_color = {255, 255, 0, 255};  // Yellow
        SDL_Surface* text_surface = TTF_RenderText_Solid(font, count_text, text_color);
        if (text_surface) {
            SDL_Texture* text_texture = SDL_CreateTextureFromSurface(renderer, text_surface);
            if (text_texture) {
                SDL_Rect text_rect = {base_x, base_y, text_surface->w, text_surface->h};
                SDL_RenderCopy(renderer, text_texture, NULL, &text_rect);
                SDL_DestroyTexture(text_texture);
            }
            SDL_FreeSurface(text_surface);
        }
    }

    // Present renderer
    SDL_RenderPresent(renderer);

    // Handle SDL events (check for window close)
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            free(draw_frame);
            return -2; // Signal to close
        }
    }

    free(draw_frame);
    return 0;
}

bool video_display_should_close(VideoDisplay* display) {
    if (!display || !display->initialized) {
        return true;
    }

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            return true;
        }
    }
    return false;
}

void video_display_cleanup(VideoDisplay* display) {
    if (!display) return;

    if (display->texture) {
        SDL_DestroyTexture((SDL_Texture*)display->texture);
    }

    if (display->renderer) {
        SDL_DestroyRenderer((SDL_Renderer*)display->renderer);
    }

    if (display->window) {
        SDL_DestroyWindow((SDL_Window*)display->window);
    }

    TTF_Quit();
    SDL_Quit();

    display->initialized = false;
    printf("INFO: Video display cleaned up\n");
}

