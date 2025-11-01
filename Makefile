CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11 -pthread
LDFLAGS = -pthread

# Directories
SRC_DIR = src
MODULES_DIR = modules
INCLUDE_DIR = include
BUILD_DIR = build
TARGET = face_detection_app

# Source files
SOURCES = $(SRC_DIR)/main.c \
          $(MODULES_DIR)/rtsp_handler.c \
          $(MODULES_DIR)/face_detection.c \
          $(MODULES_DIR)/api_handler.c \
          $(MODULES_DIR)/logger.c \
          $(MODULES_DIR)/video_display.c

# Object files
OBJECTS = $(SOURCES:%.c=$(BUILD_DIR)/%.o)

# Include paths
INCLUDES = -I$(INCLUDE_DIR)

# Library paths and libraries
# FFmpeg
FFMPEG_CFLAGS = $(shell pkg-config --cflags libavformat libavcodec libavutil libswscale)
FFMPEG_LIBS = $(shell pkg-config --libs libavformat libavcodec libavutil libswscale)

# ONNX Runtime
ONNX_DIR ?= /usr/local
ONNX_INCLUDE = -I$(ONNX_DIR)/include
ONNX_LIB = -L$(ONNX_DIR)/lib -lonnxruntime
# Check if header exists in subdirectory
ifneq ($(wildcard $(ONNX_DIR)/include/onnxruntime/onnxruntime_c_api.h),)
    ONNX_INCLUDE += -I$(ONNX_DIR)/include/onnxruntime
endif

# libcurl
CURL_CFLAGS = $(shell pkg-config --cflags libcurl)
CURL_LIBS = $(shell pkg-config --libs libcurl)

# SDL2
SDL2_CFLAGS = $(shell pkg-config --cflags sdl2 SDL2_ttf 2>/dev/null || echo "-I/usr/include/SDL2")
SDL2_LIBS = $(shell pkg-config --libs sdl2 SDL2_ttf 2>/dev/null || echo "-lSDL2 -lSDL2_ttf")

# Combined flags
CFLAGS += $(INCLUDES) $(FFMPEG_CFLAGS) $(ONNX_INCLUDE) $(CURL_CFLAGS) $(SDL2_CFLAGS)
LIBS = $(FFMPEG_LIBS) $(ONNX_LIB) $(CURL_LIBS) $(SDL2_LIBS) -lm

# Default target
all: $(BUILD_DIR) $(TARGET)

# Create build directory
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)/$(SRC_DIR)
	mkdir -p $(BUILD_DIR)/$(MODULES_DIR)

# Build target
$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $(TARGET) $(LDFLAGS) $(LIBS) -Wl,-rpath,$(ONNX_DIR)/lib
	@echo "Build complete: $(TARGET)"

# Compile source files
$(BUILD_DIR)/%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Clean
clean:
	rm -rf $(BUILD_DIR) $(TARGET)

# Install dependencies (Ubuntu/Debian)
install-deps:
	@echo "Installing dependencies..."
	sudo apt-get update
	sudo apt-get install -y \
		build-essential \
		gcc \
		pkg-config \
		libavformat-dev \
		libavcodec-dev \
		libavutil-dev \
		libswscale-dev \
		libcurl4-openssl-dev \
		libsdl2-dev \
		libsdl2-ttf-dev
	@echo ""
	@echo "ONNX Runtime installation:"
	@echo "1. Download ONNX Runtime from: https://github.com/microsoft/onnxruntime/releases"
	@echo "2. Extract and place libonnxruntime.so in /usr/local/lib"
	@echo "3. Place onnxruntime_c_api.h in /usr/local/include"
	@echo "   Or set ONNX_DIR environment variable: export ONNX_DIR=/path/to/onnxruntime"

# Help
help:
	@echo "Available targets:"
	@echo "  make          - Build the application"
	@echo "  make clean    - Remove build files"
	@echo "  make install-deps - Install system dependencies"
	@echo "  make help     - Show this help message"

.PHONY: all clean install-deps help

