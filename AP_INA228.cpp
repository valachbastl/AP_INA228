#include "AP_INA228.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cmath>

AP_INA228::AP_INA228(i2c_master_bus_handle_t bus, uint8_t address)
    : _bus(bus), _address(address), _dev(nullptr), _currentLsb(0)
{
}

esp_err_t AP_INA228::begin()
{
    // Registrace zarizeni na sbernici (idempotentni).
    if (_dev == nullptr) {
        i2c_device_config_t dev_cfg = {};
        dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        dev_cfg.device_address = _address;
        dev_cfg.scl_speed_hz = 100000;
        esp_err_t add = i2c_master_bus_add_device(_bus, &dev_cfg, &_dev);
        if (add != ESP_OK) {
            _dev = nullptr;
            return add;
        }
    }

    // Overeni identity na kazdem begin() (manufacturer + device ID) - podpora
    // recovery re-begin (po hot-plug navratu cidla).
    return _verify();
}

esp_err_t AP_INA228::configure(float shuntOhm, float maxCurrentA)
{
    if (shuntOhm <= 0.0f || maxCurrentA <= 0.0f) {
        return ESP_ERR_INVALID_ARG;
    }

    // current_lsb = max_current / 2^19 [A/LSB]
    _currentLsb = maxCurrentA / 524288.0f;

    // SHUNT_CAL = 13107.2e6 * shunt_res [Ohm] * current_lsb [A/LSB]
    // (scale = 1 for default ADC range ADCRANGE=0). Registr je 15-bit (1..32767);
    // hodnota mimo rozsah = spatne zadany shunt/max proud -> nahlasit, ne tise oriznout.
    float cal = 13107200000.0f * shuntOhm * _currentLsb;
    if (cal < 1.0f || cal > 32767.0f) {
        return ESP_ERR_INVALID_ARG;
    }

    return _writeReg16(INA228_REG_SHUNT_CAL, (uint16_t)roundf(cal));
}

esp_err_t AP_INA228::setAveraging(Averaging avg)
{
    // AVG = bity 2:0 v ADC_CONFIG. Read-modify-write zachova MODE i conversion times.
    uint16_t cfg;
    esp_err_t ret = _readReg16(INA228_REG_ADC_CONFIG, cfg);
    if (ret != ESP_OK) return ret;

    cfg = (cfg & ~0x0007) | ((uint16_t)avg & 0x0007);
    return _writeReg16(INA228_REG_ADC_CONFIG, cfg);
}

esp_err_t AP_INA228::getBusVoltage(float &voltage)
{
    uint8_t data[3];
    esp_err_t ret = _readReg24(INA228_REG_VBUS, data);
    if (ret != ESP_OK) {
        voltage = _errorValue(ret);
        return ret;
    }

    // Bits 23:4 = unsigned 20-bit value, LSB = 195.3125 uV
    uint32_t raw = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
    voltage = (float)(raw >> 4) * 195.3125e-6f;
    return ESP_OK;
}

esp_err_t AP_INA228::getCurrent(float &current)
{
    uint8_t data[3];
    esp_err_t ret = _readReg24(INA228_REG_CURRENT, data);
    if (ret != ESP_OK) {
        current = _errorValue(ret);
        return ret;
    }

    // Bits 23:4 = signed 20-bit value; sign-extend to int32_t then shift right 4
    uint32_t raw = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
    int32_t signed_val = (int32_t)(raw << 8) >> 12;

    // current_lsb [A/LSB] -> vysledek v mA
    current = (float)signed_val * _currentLsb * 1000.0f;
    return ESP_OK;
}

esp_err_t AP_INA228::getPower(float &power)
{
    uint8_t data[3];
    esp_err_t ret = _readReg24(INA228_REG_POWER, data);
    if (ret != ESP_OK) {
        power = _errorValue(ret);
        return ret;
    }

    // Unsigned 24-bit, LSB = 3.2 * current_lsb [W/LSB]
    uint32_t raw = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
    power = (float)raw * 3.2f * _currentLsb;
    return ESP_OK;
}

esp_err_t AP_INA228::getShuntVoltage(float &voltage)
{
    uint8_t data[3];
    esp_err_t ret = _readReg24(INA228_REG_VSHUNT, data);
    if (ret != ESP_OK) {
        voltage = _errorValue(ret);
        return ret;
    }

    // Bits 23:4 = signed 20-bit, LSB = 312.5 nV (ADCRANGE=0) -> mV
    uint32_t raw = ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
    int32_t signed_val = (int32_t)(raw << 8) >> 12;
    voltage = (float)signed_val * 312.5e-6f;
    return ESP_OK;
}

esp_err_t AP_INA228::getDieTemp(float &temp)
{
    uint16_t raw;
    esp_err_t ret = _readReg16(INA228_REG_DIETEMP, raw);
    if (ret != ESP_OK) {
        temp = _errorValue(ret);
        return ret;
    }

    // Signed 16-bit, LSB = 7.8125 m°C
    temp = (float)(int16_t)raw * 7.8125e-3f;
    return ESP_OK;
}

esp_err_t AP_INA228::readAll(float &voltage, float &current, float &power)
{
    esp_err_t ret = getBusVoltage(voltage);
    if (ret != ESP_OK) {
        current = voltage;
        power   = voltage;
        return ret;
    }

    ret = getCurrent(current);
    if (ret != ESP_OK) {
        power = current;
        return ret;
    }

    return getPower(power);
}

esp_err_t AP_INA228::reset()
{
    // Bit 15 CONFIG = RST
    return _writeReg16(INA228_REG_CONFIG, 0x8000);
}

esp_err_t AP_INA228::_verify()
{
    uint16_t mfr, dev;
    esp_err_t ret = _readReg16(INA228_REG_MANUFACTURER, mfr);
    if (ret != ESP_OK) return ret;

    ret = _readReg16(INA228_REG_DEVICE_ID, dev);
    if (ret != ESP_OK) return ret;

    // Manufacturer = 0x5449 ("TI"), Device ID bits 15:4 = 0x228
    if (mfr != 0x5449 || (dev & 0xFFF0) != 0x2280) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}

// ---- private ----------------------------------------------------------------

esp_err_t AP_INA228::_readReg16(uint8_t reg, uint16_t &value)
{
    if (_dev == nullptr) return ESP_ERR_INVALID_STATE;

    uint8_t data[2];
    esp_err_t ret = i2c_master_transmit_receive(_dev, &reg, 1, data, 2, 100);
    if (ret != ESP_OK) return ret;

    value = ((uint16_t)data[0] << 8) | data[1];
    return ESP_OK;
}

esp_err_t AP_INA228::_writeReg16(uint8_t reg, uint16_t value)
{
    if (_dev == nullptr) return ESP_ERR_INVALID_STATE;

    uint8_t data[3];
    data[0] = reg;
    data[1] = (value >> 8) & 0xFF;
    data[2] = value & 0xFF;

    return i2c_master_transmit(_dev, data, 3, 100);
}

esp_err_t AP_INA228::_readReg24(uint8_t reg, uint8_t out[3])
{
    if (_dev == nullptr) return ESP_ERR_INVALID_STATE;

    return i2c_master_transmit_receive(_dev, &reg, 1, out, 3, 100);
}

float AP_INA228::_errorValue(esp_err_t err)
{
    return (err == ESP_ERR_NOT_FOUND || err == ESP_ERR_TIMEOUT || err == ESP_ERR_INVALID_STATE)
           ? NO_SENSOR : READ_ERROR;
}
