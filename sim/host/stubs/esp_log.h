#pragma once
#include <cstdio>
#define HV_LOG(n, tag, fmt, ...) std::fprintf(stderr, n " (%s) " fmt "\n", tag, ##__VA_ARGS__)
#define ESP_LOGE(tag, fmt, ...) HV_LOG("E", tag, fmt, ##__VA_ARGS__)
#define ESP_LOGW(tag, fmt, ...) HV_LOG("W", tag, fmt, ##__VA_ARGS__)
#define ESP_LOGI(tag, fmt, ...) HV_LOG("I", tag, fmt, ##__VA_ARGS__)
