#ifndef API_HANDLER_H
#define API_HANDLER_H

#include <stdbool.h>

/**
 * Send PUT request to update bounding boxes
 * @param camera_ip Camera IP address
 * @param server_ip Server IP address (127.0.0.1)
 * @return 0 on success, -1 on failure
 */
int api_update_boxes(const char* camera_ip, const char* server_ip);

/**
 * Initialize API handler (one-time setup)
 * @return 0 on success, -1 on failure
 */
int api_handler_init(void);

/**
 * Cleanup API handler resources
 */
void api_handler_cleanup(void);

#endif // API_HANDLER_H

