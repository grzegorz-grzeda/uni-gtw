/* Maps ESP-IDF logging used by components/cosmo onto the gateway logger. */
#pragma once
#include "log.h"
#define ESP_LOGE(tag, fmt, ...)                                                \
  log_msg(LOG_ERROR, "%s: " fmt, tag, ##__VA_ARGS__)
#define ESP_LOGW(tag, fmt, ...)                                                \
  log_msg(LOG_WARN, "%s: " fmt, tag, ##__VA_ARGS__)
#define ESP_LOGI(tag, fmt, ...)                                                \
  log_msg(LOG_DEBUG, "%s: " fmt, tag, ##__VA_ARGS__)
#define ESP_LOGD(tag, fmt, ...)                                                \
  log_msg(LOG_DEBUG, "%s: " fmt, tag, ##__VA_ARGS__)
