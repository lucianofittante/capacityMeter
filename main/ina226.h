#pragma once
#include "driver/i2c.h"
#include "esp_err.h"

#define INA226_ADDR_DEFAULT  0x40
#define INA226_REG_CONFIG    0x00
#define INA226_REG_SHUNT_V   0x01
#define INA226_REG_BUS_V     0x02
#define INA226_REG_CURRENT   0x04
#define INA226_REG_CALIB     0x05

// ⚠️ Ajusta al valor real de tu shunt (en ohmios)
#define INA226_RSHUNT_OHMS   0.1f
#define INA226_MAX_CURRENT_A 3.0f

typedef struct {
    float voltage_V;
    float current_A;
} ina226_data_t;

esp_err_t ina226_init(i2c_port_t port, uint8_t addr);
esp_err_t ina226_read(i2c_port_t port, uint8_t addr, ina226_data_t *out);
