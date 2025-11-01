#ifndef LOGGER_H
#define LOGGER_H

#include <stdint.h>
#include <stdbool.h>

/**
 * Initialize logger
 * @param log_file_path Path to log file
 * @return 0 on success, -1 on failure
 */
int logger_init(const char* log_file_path);

/**
 * Log face count for current frame
 * @param frame_number Frame number
 * @param face_count Number of faces detected
 * @param timestamp Timestamp (optional, can be NULL)
 * @return 0 on success, -1 on failure
 */
int logger_log_face_count(uint64_t frame_number, int face_count, const char* timestamp);

/**
 * Print face count to stdout (real-time display)
 * @param face_count Number of faces detected
 */
void logger_display_face_count(int face_count);

/**
 * Cleanup logger resources
 */
void logger_cleanup(void);

#endif // LOGGER_H

