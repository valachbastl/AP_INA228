# AP_INA228

INA228 85V, 20-bit voltage/current/power/temperature monitor driver for ESP-IDF new I2C master API.

## Features

- Configurable shunt resistance and maximum current (auto-calculates 20-bit current LSB)
- Bus voltage, current, power and shunt voltage readings
- Built-in die temperature sensor
- Bulk read (voltage + current + power in one call)
- Optional hardware sample averaging (lower noise) — default off, behaves identically if unused
- Device identity verification (manufacturer ID + device ID)
- Hardware reset
- Non-blocking init (`begin()` returns `esp_err_t`, never aborts the app)
- Sentinel values: `-126.0f` = sensor not found, `-127.0f` = read error

## Installation

### PlatformIO

Add to `platformio.ini`:

```ini
lib_deps =
    https://github.com/valachbastl/AP_INA228.git
```

Or with specific version:

```ini
lib_deps =
    https://github.com/valachbastl/AP_INA228.git#v1.0.0
```

## Usage

### Basic Setup

```cpp
#include "AP_INA228.h"

// i2c_bus from i2c_new_master_bus()
AP_INA228 ina(i2c_bus, 0x40);

// Register the device on the bus (call once before configure/read).
// Returns esp_err_t instead of aborting on failure.
if (ina.begin() != ESP_OK) {
    // bus add failed (OOM / invalid args) — handle gracefully
}

// Configure: shunt 0.01 Ohm, max current 10 A
// current LSB = 10 / 2^19 = 19.07 uA
ina.configure(0.01f, 10.0f);

// Optional: enable hardware averaging for lower noise.
// If you skip this, the chip default (1 sample, no averaging) applies.
ina.setAveraging(AP_INA228::Averaging::SAMPLES_64);
```

### Reading Values

```cpp
float voltage, current, power;

// Read all at once
esp_err_t ret = ina.readAll(voltage, current, power);
if (ret == ESP_OK) {
    printf("V: %.3f V  I: %.1f mA  P: %.3f W\n", voltage, current, power);
}

// Or individually
ina.getBusVoltage(voltage);    // [V]
ina.getCurrent(current);       // [mA]
ina.getPower(power);           // [W]
ina.getShuntVoltage(voltage);  // [mV]
```

### Die Temperature

```cpp
float temp;
esp_err_t ret = ina.getDieTemp(temp);
if (ret == ESP_OK) {
    printf("Die temp: %.2f °C\n", temp);
}
```

### Error Handling

```cpp
float voltage, current, power;
esp_err_t ret = ina.readAll(voltage, current, power);

if (ret != ESP_OK) {
    if (voltage == AP_INA228::NO_SENSOR) {
        // Sensor not found at address (disconnected or wrong address)
    } else {
        // I2C read error
    }
}
```

### Device Verification

```cpp
if (ina.verify() == ESP_OK) {
    printf("INA228 detected\n");
}
```

## API Reference

| Method | Description |
|--------|-------------|
| `AP_INA228(bus, address)` | Constructor (address 0x40 default), stores params only |
| `begin()` | Register device on I2C bus; call once before other methods |
| `configure(shuntOhm, maxCurrentA)` | Set shunt and max current, writes SHUNT_CAL register |
| `setAveraging(avg)` | Optional: set hardware sample averaging (default 1 = off) |
| `getBusVoltage(voltage)` | Read bus voltage [V] |
| `getCurrent(current)` | Read current [mA] |
| `getPower(power)` | Read power [W] |
| `getShuntVoltage(voltage)` | Read shunt voltage [mV] |
| `getDieTemp(temp)` | Read die temperature [°C] |
| `readAll(voltage, current, power)` | Read V, I, P at once |
| `reset()` | Hardware reset |
| `verify()` | Verify device identity (TI INA228) |

## Sentinel Values

| Value | Constant | Meaning |
|-------|----------|---------|
| `-126.0f` | `NO_SENSOR` | Sensor not found at I2C address |
| `-127.0f` | `READ_ERROR` | I2C read error |

## Configuration Parameters

| Parameter | Description | Example |
|-----------|-------------|---------|
| `shuntOhm` | Shunt resistor value [Ohm] | `0.01` |
| `maxCurrentA` | Maximum expected current [A] | `10.0` |

Current LSB is derived automatically: `maxCurrentA / 2^19`. Smaller `maxCurrentA` gives finer resolution.

## Notes

- Shunt voltage range ±163.84 mV (ADCRANGE=0, default)
- On ESP32-P4, I2C NACK is reported as `ESP_ERR_INVALID_STATE`
- Before `begin()` (or if it fails) all methods return `ESP_ERR_INVALID_STATE`
- A registered device survives hot-plug: pulling the sensor returns read errors, re-inserting recovers automatically (no re-`begin()` needed)

## Author

Petr Adámek

## License

MIT — see [LICENSE](LICENSE).
