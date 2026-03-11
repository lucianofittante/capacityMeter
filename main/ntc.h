#pragma once
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

// Pines ADC optimizados para ESP32-S3 (ADC1, sin conflicto con WiFi)
#define NTC_ADC_CH0  ADC_CHANNEL_0   // GPIO1
#define NTC_ADC_CH1  ADC_CHANNEL_1   // GPIO2
#define NTC_ADC_CH2  ADC_CHANNEL_2   // GPIO3
#define NTC_ADC_CH3  ADC_CHANNEL_3   // GPIO4

#define NTC_NUM_CHANNELS 4

// Parámetros del NTC 10k
#define NTC_NOMINAL_R    10000.0f   // Resistencia nominal a 25°C (10kΩ)
#define NTC_NOMINAL_T    25.0f      // Temperatura nominal (°C)
#define NTC_BETA         3950.0f    // Coeficiente Beta del NTC
#define NTC_SERIES_R     10000.0f   // Resistencia en serie del divisor de tensión (10kΩ)
#define NTC_VCC          3.3f       // Tensión de referencia

esp_err_t ntc_init(adc_oneshot_unit_handle_t *handle);
float ntc_read_celsius(adc_oneshot_unit_handle_t handle, int channel);
