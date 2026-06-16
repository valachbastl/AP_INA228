#pragma once

#include "driver/i2c_master.h"

// INA228 register addresses
#define INA228_REG_CONFIG        0x00  // Configuration (2 bytes)
#define INA228_REG_ADC_CONFIG    0x01  // ADC Configuration (2 bytes)
#define INA228_REG_SHUNT_CAL     0x02  // Shunt Calibration (2 bytes)
#define INA228_REG_SHUNT_TEMPCO  0x03  // Shunt Temperature Coefficient (2 bytes)
#define INA228_REG_VSHUNT        0x04  // Shunt Voltage (3 bytes, signed 20-bit in bits 23:4)
#define INA228_REG_VBUS          0x05  // Bus Voltage (3 bytes, unsigned 20-bit in bits 23:4)
#define INA228_REG_DIETEMP       0x06  // Die Temperature (2 bytes, signed 16-bit)
#define INA228_REG_CURRENT       0x07  // Current (3 bytes, signed 20-bit in bits 23:4)
#define INA228_REG_POWER         0x08  // Power (3 bytes, unsigned 24-bit)
#define INA228_REG_ENERGY        0x09  // Energy (5 bytes, unsigned 40-bit)
#define INA228_REG_CHARGE        0x0A  // Charge (5 bytes, signed 40-bit)
#define INA228_REG_DIAG_ALRT     0x0B  // Diagnostic/Alert (2 bytes)
#define INA228_REG_MANUFACTURER  0xFE  // Manufacturer ID = 0x5449
#define INA228_REG_DEVICE_ID     0xFF  // Device ID, bits 15:4 = 0x228

class AP_INA228
{
public:
    static constexpr float NO_SENSOR  = -126.0f;  // senzor nenalezen na adrese (nepripojeno)
    static constexpr float READ_ERROR = -127.0f;  // senzor nalezen, ale cteni selhalo

    // Pocet vzorku pro hardwarove prumerovani (ADC_CONFIG AVG bity 2:0).
    // Vychozi po startu cipu = SAMPLES_1 (bez prumerovani).
    enum class Averaging : uint8_t {
        SAMPLES_1    = 0,
        SAMPLES_4    = 1,
        SAMPLES_16   = 2,
        SAMPLES_64   = 3,
        SAMPLES_128  = 4,
        SAMPLES_256  = 5,
        SAMPLES_512  = 6,
        SAMPLES_1024 = 7,
    };

    /**
     * @brief Konstruktor – pouze ulozi parametry, nesaha na sbernici
     * @param bus     I2C master bus handle (z i2c_new_master_bus)
     * @param address I2C adresa (0x40 vychozi)
     */
    AP_INA228(i2c_master_bus_handle_t bus, uint8_t address);

    // Vlastni I2C device handle (_dev) -> nekopirovatelne (zabrani dvojimu
    // pouziti / uvolneni stejneho handle).
    AP_INA228(const AP_INA228 &) = delete;
    AP_INA228 &operator=(const AP_INA228 &) = delete;

    /**
     * @brief Zaregistruje zarizeni na I2C sbernici a overi identitu cipu (manufacturer + device ID).
     *        Nutno volat pred prvnim ctenim/configure. Dokud nebyl volan (nebo
     *        selhal), vraci ostatni metody ESP_ERR_INVALID_STATE.
     * @return ESP_OK pri uspechu, ESP_ERR_INVALID_RESPONSE pokud na adrese neni
     *         INA228, jinak chyba z add_device / I2C cteni
     */
    esp_err_t begin();

    /**
     * @brief Konfigurace mereni – kalibruje shunt a nastavi current LSB
     * @param shuntOhm    Hodnota shunt rezistoru [Ohm]
     * @param maxCurrentA Maximalni ocekavany proud [A] (urcuje rozliseni)
     * @return ESP_OK pri uspechu
     */
    esp_err_t configure(float shuntOhm, float maxCurrentA);

    /**
     * @brief Nastavi hardwarove prumerovani vzorku (ADC_CONFIG AVG). Volitelne –
     *        pokud se nezavola, plati power-on default (1 vzorek, bez prumerovani).
     *        Vyssi prumerovani = nizsi sum mereni, pomalejsi obnova. Zachovava
     *        MODE i conversion times (read-modify-write).
     * @param avg Pocet prumerovanych vzorku
     * @return ESP_OK pri uspechu
     */
    esp_err_t setAveraging(Averaging avg);

    /**
     * @brief Precte napeti na sbernici [V]
     * @param voltage Vystupni napeti
     * @return ESP_OK pri uspechu
     */
    esp_err_t getBusVoltage(float &voltage);

    /**
     * @brief Precte proud [mA]
     * @param current Vystupni proud
     * @return ESP_OK pri uspechu
     */
    esp_err_t getCurrent(float &current);

    /**
     * @brief Precte vykon [W]
     * @param power Vystupni vykon
     * @return ESP_OK pri uspechu
     */
    esp_err_t getPower(float &power);

    /**
     * @brief Precte napeti na shuntu [mV]
     * @param voltage Vystupni napeti
     * @return ESP_OK pri uspechu
     */
    esp_err_t getShuntVoltage(float &voltage);

    /**
     * @brief Precte teplotu cipu [°C]
     * @param temp Vystupni teplota
     * @return ESP_OK pri uspechu
     */
    esp_err_t getDieTemp(float &temp);

    /**
     * @brief Precte vsechny hodnoty najednou (voltage, current, power)
     * @param voltage Vystupni napeti [V]
     * @param current Vystupni proud [mA]
     * @param power   Vystupni vykon [W]
     * @return ESP_OK pri uspechu
     */
    esp_err_t readAll(float &voltage, float &current, float &power);

    /**
     * @brief Provede reset zarizeni
     * @return ESP_OK pri uspechu
     */
    esp_err_t reset();

private:
    i2c_master_bus_handle_t _bus;
    uint8_t                 _address;
    i2c_master_dev_handle_t _dev;
    float                   _currentLsb;

    // Overi identitu zarizeni (manufacturer ID 0x5449 + device ID 0x228).
    // Vola se interne z begin(); neni verejne API.
    esp_err_t _verify();

    esp_err_t _readReg16(uint8_t reg, uint16_t &value);
    esp_err_t _writeReg16(uint8_t reg, uint16_t value);
    esp_err_t _readReg24(uint8_t reg, uint8_t out[3]);

    static float _errorValue(esp_err_t err);
};
