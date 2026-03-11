#include "ntc.h"
#include <math.h>
#include "esp_log.h"

static const char *TAG = "ntc";

// Canales ADC de los 4 termistores
static const adc_channel_t ntc_channels[NTC_NUM_CHANNELS] = {
    NTC_ADC_CH0,
    NTC_ADC_CH1,
    NTC_ADC_CH2,
    NTC_ADC_CH3,
};

esp_err_t ntc_init(adc_oneshot_unit_handle_t *handle) {
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = ADC_UNIT_1,
    };
    esp_err_t ret = adc_oneshot_new_unit(&unit_cfg, handle);
    if (ret != ESP_OK) return ret;

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = ADC_ATTEN_DB_12,   // Rango 0-3.3V
        .bitwidth = ADC_BITWIDTH_12,   // 12 bits = 0-4095
    };

    for (int i = 0; i < NTC_NUM_CHANNELS; i++) {
        ret = adc_oneshot_config_channel(*handle, ntc_channels[i], &chan_cfg);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Error configurando canal ADC %d", i);
            return ret;
        }
    }
    return ESP_OK;
}

float ntc_read_celsius(adc_oneshot_unit_handle_t handle, int channel) {
    int raw = 0;
    adc_oneshot_read(handle, ntc_channels[channel], &raw);

    // Convierte ADC a tensión
    float voltage = (raw / 4095.0f) * NTC_VCC;

    // Calcula resistencia del NTC (divisor de tensión: NTC arriba, R_serie abajo)
    if (voltage <= 0.0f || voltage >= NTC_VCC) return -999.0f;
    float resistance = NTC_SERIES_R * (NTC_VCC / voltage - 1.0f);

    // Ecuación de Steinhart-Hart simplificada (Beta)
    float temp_k = 1.0f / (
        (1.0f / (NTC_NOMINAL_T + 273.15f)) +
        (1.0f / NTC_BETA) * log(resistance / NTC_NOMINAL_R)
    );

    return temp_k - 273.15f;  // Kelvin a Celsius
}
