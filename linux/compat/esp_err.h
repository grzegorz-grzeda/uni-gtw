/* Minimal ESP-IDF esp_err.h stand-in so upstream components/cosmo builds on
 * Linux without HOST_TEST (which would print to stdout). */
#pragma once
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL (-1)
