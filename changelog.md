# Changelog

## [1.1.0] - 2026-06-16

### Changed
- **BREAKING:** `verify()` (overeni identity cipu) uz neni verejna metoda - presunuto do private a vola se automaticky z `begin()`. `begin()` nyni selze s `ESP_ERR_INVALID_RESPONSE`, pokud na adrese neni INA228.
- Trida je nyni nekopirovatelna (`= delete` copy-ctor i operator=) - vlastni I2C handle, zabraneno dvojimu pouziti/uvolneni.

### Added
- ESP-IDF component baleni (`CMakeLists.txt` + `idf_component.yml`) - pouzitelne jako cista ESP-IDF komponenta, nejen pres PlatformIO.

## [1.0.0] - 2026-06-11

### Added
- Inicializace `begin()` – zaregistruje zarizeni na I2C sbernici a vrati `esp_err_t` (konstruktor uz nesaha na hardware ani neabortuje aplikaci pri chybe). Pred `begin()` vraci ostatni metody `ESP_ERR_INVALID_STATE`
- Konfigurace s shunt rezistorem a maximálním proudem `configure()` – current LSB se vypočítá automaticky jako `maxCurrentA / 2^19`, SHUNT_CAL dle datasheetu (`13107.2e6 × current_lsb × R_shunt`) s kontrolou platného rozsahu (1..32767)
- Cteni napeti `getBusVoltage()` [V], proudu `getCurrent()` [mA], vykonu `getPower()` [W], shunt napeti `getShuntVoltage()` [mV]
- Cteni teploty cipu `getDieTemp()` [°C] (interni senzor INA228)
- Hromadne cteni `readAll(voltage, current, power)`
- Volitelne hardwarove prumerovani `setAveraging()` (ADC_CONFIG AVG, read-modify-write). Bez zavolani plati power-on default (1 vzorek) – chovani jako bez teto metody
- Reset zarizeni `reset()`
- Overeni identity `verify()` (manufacturer ID 0x5449 + device ID 0x228)
- Sentinel konstanty `NO_SENSOR = -126.0f` (senzor nenalezen) a `READ_ERROR = -127.0f` (chyba cteni) jako verejne cleny tridy
