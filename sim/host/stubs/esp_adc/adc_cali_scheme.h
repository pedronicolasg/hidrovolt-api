#pragma once
#include "esp_adc/adc_cali.h"
#define ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED 1
struct adc_cali_line_fitting_config_t { adc_unit_t unit_id; adc_atten_t atten; int bitwidth; };
inline esp_err_t adc_cali_create_scheme_line_fitting(const adc_cali_line_fitting_config_t*, adc_cali_handle_t* out) {
    static int dummy; *out = &dummy; return ESP_OK;
}
inline esp_err_t adc_cali_delete_scheme_line_fitting(adc_cali_handle_t) { return ESP_OK; }
