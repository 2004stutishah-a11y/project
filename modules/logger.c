#include "logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>

static FILE* log_file = NULL;
static char log_file_path[512] = {0};
static bool initialized = false;

int logger_init(const char* log_file_path_input) {
    if (initialized && log_file) {
        return 0;
    }

    if (!log_file_path_input) {
        fprintf(stderr, "ERROR: Invalid log file path\n");
        return -1;
    }

    strncpy(log_file_path, log_file_path_input, sizeof(log_file_path) - 1);

    log_file = fopen(log_file_path, "a");
    if (!log_file) {
        fprintf(stderr, "ERROR: Failed to open log file: %s\n", log_file_path);
        return -1;
    }

    initialized = true;
    printf("INFO: Logger initialized, logging to: %s\n", log_file_path);
    return 0;
}

int logger_log_face_count(uint64_t frame_number, int face_count, const char* timestamp) {
    if (!initialized || !log_file) {
        return -1;
    }

    char time_str[64];
    if (timestamp) {
        strncpy(time_str, timestamp, sizeof(time_str) - 1);
    } else {
        time_t now = time(NULL);
        struct tm* tm_info = localtime(&now);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);
    }

    fprintf(log_file, "[%s] Frame %lu: %d face(s) detected\n", 
            time_str, (unsigned long)frame_number, face_count);
    fflush(log_file);  // Ensure immediate write

    return 0;
}

void logger_display_face_count(int face_count) {
    // Real-time display - clear line and update
    printf("\r\033[K");  // Clear line
    printf("Faces detected: %d", face_count);
    fflush(stdout);
}

void logger_cleanup(void) {
    if (log_file) {
        fprintf(log_file, "\n--- Session ended ---\n");
        fclose(log_file);
        log_file = NULL;
    }
    initialized = false;
    printf("\nINFO: Logger cleaned up\n");
}

