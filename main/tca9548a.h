#pragma once
#include "driver/i2c.h"
#include "esp_err.h"

#define TCA9548A_ADDR         0x70
#define TCA9548A_CHANNEL_NONE 0x00

esp_err_t tca9548a_select_channel(i2c_port_t port, uint8_t channel);
