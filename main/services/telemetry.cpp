#include "services/telemetry.hpp"

#include <algorithm>
#include <cinttypes>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "services/system.hpp"

namespace hidrovolt::services {
namespace {

constexpr const char* TAG = "telemetry";

constexpr uint32_t kSamplerStack = 3072;

struct SamplerContext {
    TelemetryStore* store;
    std::unique_ptr<domain::SensorPort> sensor;
    uint32_t interval_ms;
};

void sampler_task(void* param) {
    std::unique_ptr<SamplerContext> context(static_cast<SamplerContext*>(param));

    ESP_LOGI(TAG, "amostragem iniciada a cada %" PRIu32 " ms", context->interval_ms);

    const TickType_t interval_ticks = pdMS_TO_TICKS(context->interval_ms);
    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        const auto reading = context->sensor->sample(system::uptime_ms());
        if (reading.has_value()) {
            context->store->record(*reading);
        } else {
            ESP_LOGW(TAG, "amostra descartada: o sensor nao respondeu");
        }

        vTaskDelayUntil(&last_wake, interval_ticks);
    }
}

}  // namespace

TelemetryStore::TelemetryStore(std::size_t capacity)
    : buffer_(capacity == 0 ? 1 : capacity), capacity_(capacity == 0 ? 1 : capacity) {}

void TelemetryStore::record(const domain::Reading& reading) {
    std::lock_guard<std::mutex> lock(mutex_);

    buffer_[next_] = reading;
    next_ = (next_ + 1) % capacity_;
    count_ = std::min(count_ + 1, capacity_);
}

std::optional<domain::Reading> TelemetryStore::latest() const {
    std::lock_guard<std::mutex> lock(mutex_);

    if (count_ == 0) {
        return std::nullopt;
    }

    const std::size_t last = (next_ + capacity_ - 1) % capacity_;
    return buffer_[last];
}

std::vector<domain::Reading> TelemetryStore::history(std::size_t limit) const {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::size_t wanted = std::min(limit, count_);

    std::vector<domain::Reading> result;
    result.reserve(wanted);

    const std::size_t start = (next_ + capacity_ - wanted) % capacity_;
    for (std::size_t i = 0; i < wanted; ++i) {
        result.push_back(buffer_[(start + i) % capacity_]);
    }

    return result;
}

std::size_t TelemetryStore::sample_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return count_;
}

bool start_sampler(TelemetryStore& store, std::unique_ptr<domain::SensorPort> sensor,
                   uint32_t interval_ms) {
    auto context = std::make_unique<SamplerContext>();
    context->store = &store;
    context->sensor = std::move(sensor);
    context->interval_ms = interval_ms;

    const BaseType_t created = xTaskCreate(sampler_task, "telemetry", kSamplerStack, context.get(),
                                           tskIDLE_PRIORITY + 2, nullptr);
    if (created != pdPASS) {
        ESP_LOGE(TAG, "nao foi possivel criar a task de amostragem");
        return false;
    }

    context.release();
    return true;
}

}  // namespace hidrovolt::services
