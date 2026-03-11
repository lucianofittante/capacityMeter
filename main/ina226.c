#include "ina226.h"

#define CURRENT_LSB  (INA226_MAX_CURRENT_A / 32768.0f)
#define CALIB_VALUE  (uint16_t)(0.00512f / (CURRENT_LSB * INA226_RSHUNT_OHMS))

static esp_err_t i2c_write_reg16(i2c_port_t port, uint8_t addr, uint8_t reg, uint16_t value) {
    uint8_t buf[3] = { reg, (value >> 8) & 0xFF, value & 0xFF };
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, buf, 3, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t i2c_read_reg16(i2c_port_t port, uint8_t addr, uint8_t reg, uint16_t *value) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    if (ret != ESP_OK) return ret;

    uint8_t buf[2];
    cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, buf, 2, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    ret = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    *value = (buf[0] << 8) | buf[1];
    return ret;
}

esp_err_t ina226_init(i2c_port_t port, uint8_t addr) {
    esp_err_t ret = i2c_write_reg16(port, addr, INA226_REG_CONFIG, 0x4527);
    if (ret != ESP_OK) return ret;
    return i2c_write_reg16(port, addr, INA226_REG_CALIB, CALIB_VALUE);
}

esp_err_t ina226_read(i2c_port_t port, uint8_t addr, ina226_data_t *out) {
    uint16_t raw_v, raw_c;
    esp_err_t ret = i2c_read_reg16(port, addr, INA226_REG_BUS_V, &raw_v);
    if (ret != ESP_OK) return ret;
    ret = i2c_read_reg16(port, addr, INA226_REG_CURRENT, &raw_c);
    if (ret != ESP_OK) return ret;
    out->voltage_V = raw_v * 1.25e-3f;
    out->current_A = (int16_t)raw_c * CURRENT_LSB;
    return ESP_OK;
}
