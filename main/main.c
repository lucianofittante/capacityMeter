#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "tca9548a.h"
#include "ina226.h"
#include "ntc.h"

// ─────────────────────────────────────────────────────────
// CONFIGURACIÓN — ajustá estos valores antes de compilar
// ─────────────────────────────────────────────────────────

// Red WiFi
#define WIFI_SSID           "tu_red_wifi"
#define WIFI_PASS           "tu_contraseña"

// Broker MQTT
#define MQTT_BROKER         "mqtt://192.168.2.XXX"
#define MQTT_TOPIC_DATOS    "mediciones/datos"
#define MQTT_TOPIC_ALARMA   "mediciones/alarma"

// Pines — ESP32-S3-DevKitC-1
#define I2C_SDA_PIN         8    // SDA del TCA9548A e INA226
#define I2C_SCL_PIN         9    // SCL del TCA9548A e INA226
#define RELAY_PIN           10   // GPIO de corte/protección

// I2C
#define I2C_PORT            I2C_NUM_0
#define I2C_FREQ_HZ         100000

// Número de canales INA226
#define NUM_INA_CH          4

// Intervalos
#define MONITOR_MS          1000    // Lectura cada 1 segundo
#define PUBLISH_MS          15000   // Publicación MQTT cada 15 segundos

// Límites de alarma
#define ALARMA_TEMP_MAX     45.0f   // °C máximo
#define ALARMA_VOLT_MAX     14.5f   // V máximo
#define ALARMA_VOLT_MIN     10.0f   // V mínimo
#define ALARMA_CORR_MAX     5.0f    // A máximo

// ─────────────────────────────────────────────────────────

static const char *TAG = "mediciones";
static esp_mqtt_client_handle_t mqtt_client = NULL;
static adc_oneshot_unit_handle_t adc_handle;
static bool sistema_activo = true;

// ── WiFi ────────────────────────────────────────────────

static void wifi_event_handler(void *arg, esp_event_base_t base,
                                int32_t id, void *data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi desconectado, reintentando...");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "IP: " IPSTR, IP2STR(&event->ip_info.ip));
    }
}

static void wifi_init(void) {
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL);
    wifi_config_t wifi_config = {
        .sta = { .ssid = WIFI_SSID, .password = WIFI_PASS },
    };
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
}

// ── I2C ─────────────────────────────────────────────────

static void i2c_init(void) {
    i2c_config_t conf = {
        .mode             = I2C_MODE_MASTER,
        .sda_io_num       = I2C_SDA_PIN,
        .scl_io_num       = I2C_SCL_PIN,
        .sda_pullup_en    = GPIO_PULLUP_ENABLE,
        .scl_pullup_en    = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };
    i2c_param_config(I2C_PORT, &conf);
    i2c_driver_install(I2C_PORT, conf.mode, 0, 0, 0);
}

// ── GPIO ─────────────────────────────────────────────────

static void gpio_init_relay(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << RELAY_PIN),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(RELAY_PIN, 1);  // Arranca con carga activa
}

// ── MQTT ────────────────────────────────────────────────

static void mqtt_event_handler(void *arg, esp_event_base_t base,
                                int32_t id, void *data) {
    if (id == MQTT_EVENT_CONNECTED) {
        ESP_LOGI(TAG, "MQTT conectado");
    } else if (id == MQTT_EVENT_DISCONNECTED) {
        ESP_LOGW(TAG, "MQTT desconectado");
    }
}

static void mqtt_init(void) {
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER,
    };
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);
}

// ── PROTECCIÓN ──────────────────────────────────────────

static void activar_alarma(const char *motivo) {
    if (!sistema_activo) return;

    sistema_activo = false;
    gpio_set_level(RELAY_PIN, 0);  // Corta la carga inmediatamente

    ESP_LOGE(TAG, "ALARMA: %s — carga cortada", motivo);

    char msg[128];
    snprintf(msg, sizeof(msg), "{\"alarma\":true,\"motivo\":\"%s\"}", motivo);
    esp_mqtt_client_publish(mqtt_client, MQTT_TOPIC_ALARMA, msg, 0, 1, 0);
}

static void verificar_limites(ina226_data_t *ina, float *temp) {
    char motivo[64];
    for (int ch = 0; ch < NUM_INA_CH; ch++) {
        if (temp[ch] > ALARMA_TEMP_MAX) {
            snprintf(motivo, sizeof(motivo), "Temp canal %d: %.1f C > %.1f C", ch, temp[ch], ALARMA_TEMP_MAX);
            activar_alarma(motivo);
            return;
        }
        if (ina[ch].voltage_V > ALARMA_VOLT_MAX) {
            snprintf(motivo, sizeof(motivo), "Voltaje canal %d: %.2fV > %.2fV", ch, ina[ch].voltage_V, ALARMA_VOLT_MAX);
            activar_alarma(motivo);
            return;
        }
        if (ina[ch].voltage_V < ALARMA_VOLT_MIN && ina[ch].voltage_V > 0) {
            snprintf(motivo, sizeof(motivo), "Voltaje canal %d: %.2fV < %.2fV", ch, ina[ch].voltage_V, ALARMA_VOLT_MIN);
            activar_alarma(motivo);
            return;
        }
        if (ina[ch].current_A > ALARMA_CORR_MAX) {
            snprintf(motivo, sizeof(motivo), "Corriente canal %d: %.2fA > %.2fA", ch, ina[ch].current_A, ALARMA_CORR_MAX);
            activar_alarma(motivo);
            return;
        }
    }
}

// ── TAREA PRINCIPAL ─────────────────────────────────────

static void mediciones_task(void *pvParameter) {
    char json[512];
    int contador = 0;

    while (1) {
        ina226_data_t ina[NUM_INA_CH];
        float temp[NTC_NUM_CHANNELS];

        // Lee los 4 INA226 via TCA9548A
        for (int ch = 0; ch < NUM_INA_CH; ch++) {
            tca9548a_select_channel(I2C_PORT, ch);
            esp_err_t err = ina226_read(I2C_PORT, INA226_ADDR_DEFAULT, &ina[ch]);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "INA226 canal %d: error", ch);
                ina[ch].voltage_V = -1.0f;
                ina[ch].current_A = -1.0f;
            }
        }

        // Lee los 4 termistores NTC
        for (int ch = 0; ch < NTC_NUM_CHANNELS; ch++) {
            temp[ch] = ntc_read_celsius(adc_handle, ch);
        }

        // Verifica límites cada segundo
        if (sistema_activo) {
            verificar_limites(ina, temp);
        }

        // Publica datos completos cada 15 segundos
        contador++;
        if (contador >= (PUBLISH_MS / MONITOR_MS)) {
            contador = 0;

            int len = snprintf(json, sizeof(json),
                "{"
                "\"sistema\":\"%s\","
                "\"ina\":["
                "{\"ch\":0,\"V\":%.3f,\"I\":%.4f},"
                "{\"ch\":1,\"V\":%.3f,\"I\":%.4f},"
                "{\"ch\":2,\"V\":%.3f,\"I\":%.4f},"
                "{\"ch\":3,\"V\":%.3f,\"I\":%.4f}"
                "],"
                "\"temp\":["
                "{\"ch\":0,\"T\":%.2f},"
                "{\"ch\":1,\"T\":%.2f},"
                "{\"ch\":2,\"T\":%.2f},"
                "{\"ch\":3,\"T\":%.2f}"
                "]"
                "}",
                sistema_activo ? "ok" : "alarma",
                ina[0].voltage_V, ina[0].current_A,
                ina[1].voltage_V, ina[1].current_A,
                ina[2].voltage_V, ina[2].current_A,
                ina[3].voltage_V, ina[3].current_A,
                temp[0], temp[1], temp[2], temp[3]
            );

            ESP_LOGI(TAG, "Publicando: %s", json);
            esp_mqtt_client_publish(mqtt_client, MQTT_TOPIC_DATOS, json, len, 0, 0);
        }

        vTaskDelay(pdMS_TO_TICKS(MONITOR_MS));
    }
}

// ── MAIN ────────────────────────────────────────────────

void app_main(void) {
    nvs_flash_init();
    i2c_init();
    gpio_init_relay();
    ntc_init(&adc_handle);

    for (int ch = 0; ch < NUM_INA_CH; ch++) {
        tca9548a_select_channel(I2C_PORT, ch);
        ina226_init(I2C_PORT, INA226_ADDR_DEFAULT);
    }

    wifi_init();
    vTaskDelay(pdMS_TO_TICKS(3000));
    mqtt_init();
    vTaskDelay(pdMS_TO_TICKS(1000));

    xTaskCreate(mediciones_task, "mediciones", 4096, NULL, 5, NULL);
}
