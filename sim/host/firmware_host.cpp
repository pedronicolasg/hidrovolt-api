// Executa no PC o código de main/ sem alterações; só o ADC é emulado.
//   entrada:  <mV no pino de tensão> <mV no pino de corrente> <uptime_ms>
//   saída:    1ª linha = saúde do hardware; depois, uma leitura JSON por linha
#include <cmath>
#include <cstdio>
#include <random>

#include "services/sensors.hpp"

namespace {
float g_pin_mv[48];           
int g_channel_gpio[2][10];
std::mt19937 g_rng(42);
std::normal_distribution<float> g_noise(0.0f, 4.0f);

// GPIO de cada canal no ESP32 clássico.
constexpr int kAdc1[] = {36, 37, 38, 39, 32, 33, 34, 35};
constexpr int kAdc2[] = {4, 0, 2, 15, 13, 12, 14, 27, 25, 26};
}  // namespace

esp_err_t adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t* cfg, adc_oneshot_unit_handle_t* out) {
    *out = new adc_oneshot_unit_ctx_t{cfg->unit_id};
    return ESP_OK;
}
esp_err_t adc_oneshot_config_channel(adc_oneshot_unit_handle_t, adc_channel_t, const adc_oneshot_chan_cfg_t*) {
    return ESP_OK;
}
esp_err_t adc_oneshot_io_to_channel(int gpio, adc_unit_t* unit, adc_channel_t* channel) {
    for (int u = 0; u < 2; ++u) {
        const int* map = u == 0 ? kAdc1 : kAdc2;
        const int n = u == 0 ? 8 : 10;
        for (int c = 0; c < n; ++c) {
            if (map[c] == gpio) {
                *unit = static_cast<adc_unit_t>(u);
                *channel = static_cast<adc_channel_t>(c);
                g_channel_gpio[u][c] = gpio;
                return ESP_OK;
            }
        }
    }
    return ESP_FAIL;
}
esp_err_t adc_oneshot_read(adc_oneshot_unit_handle_t h, adc_channel_t channel, int* raw) {
    const float mv = g_pin_mv[g_channel_gpio[h->unit][channel]] + g_noise(g_rng);
    // Faixa útil de ~0 a 3100 mV em 12 bits.
    const float clipped = std::fmin(std::fmax(mv, 0.0f), 3100.0f);
    *raw = static_cast<int>(std::lround(clipped / 3100.0f * 4095.0f));
    return ESP_OK;
}
esp_err_t adc_cali_raw_to_voltage(adc_cali_handle_t, int raw, int* mv) {
    *mv = static_cast<int>(std::lround(raw * 3100.0f / 4095.0f));
    return ESP_OK;
}

int main() {
    using namespace hidrovolt;

    float v_mv = 0, i_mv = 0;
    unsigned long long uptime = 0;
    if (std::scanf("%f %f %llu", &v_mv, &i_mv, &uptime) != 3) return 1;

    const hal::HardwareConfig cfg;
    g_pin_mv[cfg.voltage.gpio] = v_mv;
    g_pin_mv[cfg.current.gpio] = i_mv;  // lido pelo auto-zero do boot

    services::PowerPlant plant(cfg);
    plant.begin();

    std::printf("[");
    const char* sep = "";
    for (const auto& c : plant.health()) {
        std::printf("%s{\"name\":\"%s\",\"ready\":%s,\"status\":\"%s\",\"gpio\":", sep, c.name.c_str(),
                    c.ready ? "true" : "false", c.status.c_str());
        c.gpio >= 0 ? std::printf("%d", c.gpio) : std::printf("null");
        std::printf(",\"adc_unit\":");
        c.adc_unit > 0 ? std::printf("%d}", c.adc_unit) : std::printf("null}");
        sep = ",";
    }
    std::printf("]\n");
    std::fflush(stdout);

    auto num = [](const char* key, bool valid, float v) {
        valid && std::isfinite(v) ? std::printf("\"%s\":%.3f,", key, v) : std::printf("\"%s\":null,", key);
    };

    while (std::scanf("%f %f %llu", &v_mv, &i_mv, &uptime) == 3) {
        g_pin_mv[cfg.voltage.gpio] = v_mv;
        g_pin_mv[cfg.current.gpio] = i_mv;
        const auto r = plant.sample(uptime);
        std::printf("{\"uptime_ms\":%llu,", uptime);
        num("battery_voltage_v", r->voltage_valid, r->battery_voltage_v);
        num("battery_soc_pct", r->voltage_valid, r->battery_soc_pct);
        num("solar_current_a", r->current_valid, r->solar_current_a);
        num("solar_power_w", r->current_valid, r->solar_power_w);
        num("autonomy_h", true, r->autonomy_h);
        std::printf("\"charging\":%s,\"charge_stage\":\"%s\",\"voltage_valid\":%s,\"current_valid\":%s}\n",
                    r->charging ? "true" : "false", domain::to_string(r->charge_stage),
                    r->voltage_valid ? "true" : "false", r->current_valid ? "true" : "false");
        std::fflush(stdout);
    }
}
