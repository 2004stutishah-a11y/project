#include "api_handler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>

static CURL* curl_handle = NULL;
static bool initialized = false;

int api_handler_init(void) {
    if (initialized) {
        return 0;
    }

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl_handle = curl_easy_init();

    if (!curl_handle) {
        fprintf(stderr, "ERROR: Failed to initialize libcurl\n");
        curl_global_cleanup();
        return -1;
    }

    initialized = true;
    printf("INFO: API handler initialized\n");
    return 0;
}

int api_update_boxes(const char* camera_ip, const char* server_ip) {
    if (!initialized || !camera_ip || !server_ip) {
        fprintf(stderr, "ERROR: API handler not initialized or invalid parameters\n");
        return -1;
    }

    // Try multiple possible endpoint paths
    const char* endpoints[] = {
        "/netsdk/v2/R/NK_drawHumanBoxes",
        "/netsdk/v2/R/drawHumanBoxes",
        "/netsdk/v1/R/NK_drawHumanBoxes",
        "/api/v2/drawHumanBoxes",
        NULL
    };

    char url[512];
    char json_data[256];
    snprintf(json_data, sizeof(json_data), "{\"IP\": \"%s\"}", server_ip);

    CURLcode res;
    struct curl_slist* headers = NULL;
    long response_code = 0;
    int success = 0;

    // Set headers
    headers = curl_slist_append(headers, "Content-Type: application/json");

    // Try each endpoint
    for (int i = 0; endpoints[i] != NULL; i++) {
        snprintf(url, sizeof(url), "https://%s%s", camera_ip, endpoints[i]);

        // Configure curl
        curl_easy_reset(curl_handle);
        curl_easy_setopt(curl_handle, CURLOPT_URL, url);
        curl_easy_setopt(curl_handle, CURLOPT_CUSTOMREQUEST, "PUT");
        curl_easy_setopt(curl_handle, CURLOPT_POSTFIELDS, json_data);
        curl_easy_setopt(curl_handle, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl_handle, CURLOPT_SSL_VERIFYPEER, 0L);  // --insecure
        curl_easy_setopt(curl_handle, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl_handle, CURLOPT_USERNAME, "admin");
        curl_easy_setopt(curl_handle, CURLOPT_PASSWORD, "");
        curl_easy_setopt(curl_handle, CURLOPT_HTTPAUTH, CURLAUTH_DIGEST);
        curl_easy_setopt(curl_handle, CURLOPT_TIMEOUT, 5L);  // 5 second timeout
        curl_easy_setopt(curl_handle, CURLOPT_CONNECTTIMEOUT, 5L);

        // Perform request
        res = curl_easy_perform(curl_handle);

        if (res == CURLE_OK) {
            curl_easy_getinfo(curl_handle, CURLINFO_RESPONSE_CODE, &response_code);
            if (response_code == 200 || response_code == 201 || response_code == 204) {
                printf("INFO: Successfully updated bounding boxes API (endpoint: %s)\n", endpoints[i]);
                success = 1;
                break;
            }
        }
    }

    curl_slist_free_all(headers);

    if (!success) {
        if (response_code == 404) {
            fprintf(stderr, "WARNING: API endpoint not found (404). ");
            fprintf(stderr, "The camera may not support bounding box API or endpoint path is incorrect.\n");
            fprintf(stderr, "INFO: Face detection will continue, but bounding boxes won't be updated on the camera.\n");
        } else if (response_code == 401 || response_code == 403) {
            fprintf(stderr, "WARNING: API authentication failed (status: %ld). ", response_code);
            fprintf(stderr, "Check camera credentials.\n");
        } else if (response_code > 0) {
            fprintf(stderr, "WARNING: API returned status code: %ld\n", response_code);
        } else if (res != CURLE_OK) {
            fprintf(stderr, "WARNING: API request failed: %s\n", curl_easy_strerror(res));
        }
        return -1;
    }

    return 0;
}

void api_handler_cleanup(void) {
    if (curl_handle) {
        curl_easy_cleanup(curl_handle);
        curl_handle = NULL;
    }
    curl_global_cleanup();
    initialized = false;
    printf("INFO: API handler cleaned up\n");
}

