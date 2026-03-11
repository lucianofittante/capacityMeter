# capacityMeter — Mediciones ESP32-S3

Sistema de monitoreo de baterías con 4 sensores INA226 (voltaje/corriente) y 4 termistores NTC, con protección automática por alarma y publicación MQTT.

---

## Hardware requerido

- ESP32-S3-DevKitC-1
- TCA9548A (multiplexor I2C)
- 4x INA226 (sensor voltaje/corriente)
- 4x NTC 10kΩ (sensor temperatura)
- 4x Resistencia 10kΩ (divisor de tensión para NTC)
- Relay o módulo de corte de carga

---

## Diagrama de conexiones

```
ESP32-S3          Componente
─────────         ──────────
GPIO 8   ──────── SDA (TCA9548A + INA226)
GPIO 9   ──────── SCL (TCA9548A + INA226)
GPIO 1   ──────── NTC canal 0
GPIO 2   ──────── NTC canal 1
GPIO 3   ──────── NTC canal 2
GPIO 4   ──────── NTC canal 3
GPIO 10  ──────── Relay de corte
3.3V     ──────── VCC divisor NTC
GND      ──────── GND general
```

### Conexión divisor de tensión NTC (por canal)

```
3.3V
 │
 R 10kΩ
 │
 ├──── GPIO (lectura ADC)
 │
 NTC 10kΩ
 │
GND
```

### Conexión TCA9548A

```
TCA9548A
├── VCC  → 3.3V
├── GND  → GND
├── SDA  → GPIO 8
├── SCL  → GPIO 9
├── A0   → GND  (dirección 0x70)
├── A1   → GND
├── A2   → GND
├── SD0  → INA226 canal 0 (SDA)
├── SC0  → INA226 canal 0 (SCL)
├── SD1  → INA226 canal 1 (SDA)
├── SC1  → INA226 canal 1 (SCL)
├── SD2  → INA226 canal 2 (SDA)
├── SC2  → INA226 canal 2 (SCL)
├── SD3  → INA226 canal 3 (SDA)
└── SC3  → INA226 canal 3 (SCL)
```

### Conexión INA226 (por canal)

```
INA226
├── VCC  → 3.3V
├── GND  → GND
├── SDA  → canal SDx del TCA9548A
├── SCL  → canal SCx del TCA9548A
├── A0   → GND  (dirección 0x40)
├── A1   → GND
├── IN+  → positivo de la carga (después del shunt)
└── IN-  → negativo de la carga
```

---

## Configuración del firmware

Antes de compilar editá estas líneas en `main/main.c`:

```c
// Red WiFi
#define WIFI_SSID           "tu_red_wifi"
#define WIFI_PASS           "tu_contraseña"

// Broker MQTT
#define MQTT_BROKER         "mqtt://192.168.X.XXX"

// Límites de alarma
#define ALARMA_TEMP_MAX     45.0f   // °C máximo
#define ALARMA_VOLT_MAX     14.5f   // V máximo
#define ALARMA_VOLT_MIN     10.0f   // V mínimo
#define ALARMA_CORR_MAX     5.0f    // A máximo

// Resistencia shunt en ina226.h
#define INA226_RSHUNT_OHMS  0.1f    // ohmios
```

---

## Topics MQTT

| Topic               | Frecuencia   | Descripción                        |
|---------------------|--------------|------------------------------------|
| mediciones/datos    | Cada 15 seg  | JSON con voltaje, corriente y temp |
| mediciones/alarma   | Inmediato    | Alarma con motivo del corte        |

### Formato mensaje `mediciones/datos`

```json
{
  "sistema": "ok",
  "ina": [
    {"ch": 0, "V": 12.01, "I": 0.35},
    {"ch": 1, "V": 11.98, "I": 0.12},
    {"ch": 2, "V": 12.03, "I": 0.28},
    {"ch": 3, "V": 11.95, "I": 0.41}
  ],
  "temp": [
    {"ch": 0, "T": 23.5},
    {"ch": 1, "T": 24.1},
    {"ch": 2, "T": 22.8},
    {"ch": 3, "T": 25.3}
  ]
}
```

### Formato mensaje `mediciones/alarma`

```json
{"alarma": true, "motivo": "Corriente canal 2: 5.32A > 5.00A"}
```

---

## Compilación

Requiere ESP-IDF v5.x. Configurar target antes de compilar:

```bash
idf.py set-target esp32s3
idf.py build
idf.py flash monitor
```

---

## Estructura del proyecto

```
capacityMeter/
├── CMakeLists.txt
└── main/
    ├── CMakeLists.txt
    ├── main.c          ← programa principal, WiFi, MQTT, alarmas
    ├── tca9548a.h/c    ← driver multiplexor I2C
    ├── ina226.h/c      ← driver sensor voltaje/corriente
    └── ntc.h/c         ← driver termistor temperatura
```
