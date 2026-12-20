# AGENTS.md

## Project
- Small Arduino/AVR sketch project (no build system, CI, or tests in repo).
- Main code: `baro/baro.ino` (single sketch; keep sketch folder/name aligned: `baro/baro.ino`).
- Hardware schematic: `baro_scheme.fzz` (Fritzing, repo root).

## What the sketch does
- Battery-powered barometer/weather display on AVR (`avr/sleep.h`/watchdog sleep, INT0/INT1 wake on pins 2/3).
- Sensors/UI: BMP3XX pressure/temp (`Adafruit_BMP3XX`), SHT31 humidity (`Adafruit_SHT31`), 16x2 I2C LCD at `0x27` (`LiquidCrystal_I2C`).
- `bus_on()`/`bus_off()` in `baro/baro.ino` power the I2C/LCD rail via `lcdPower` (pin 9) and toggle `Wire`/A4/A5; call `bus_on()` before any I2C sensor/LCD access and `bus_off()` after.
- BMP init tries `0x77` then `0x76` (`setup_bmp()`); SHT31 uses `0x44`.

## Behavior/constraints to preserve
- Normal cycle: `wdtStart()` arms the WDT once (interrupt mode, 8 s) and leaves it running; `WDT_vect` increments `wdtTicks`. Every 225 ticks (~30 min) a pressure sample is stored into `pressure_vals[13]`, and SHT31 humidity plus BMP temperature are also read for min/max tracking. Button/config wakes don't shift the tick schedule.
- Display/button behavior:
  - Pin 2 wakes the screen to the current page (temperature, humidity, pressure, trend, forecast). Further pin-2 presses toggle between the current page and the min/max page (max/min temperature and humidity).
  - On the min/max page, pin 3 resets min/max temperature and humidity to the latest current readings. Pin 3 in config is unchanged (no in-config action); pins 5/6 adjust pressure correction (+/-0.125).
  - Pin 3 wake from sleep still enters config directly, as before; config is not reachable from the pin-2 page toggle.
  - Min/max temperature (BMP3XX) and humidity (SHT31) are updated on every valid sensor read (boot BMP read, 30-min sample including SHT31, display wake) and kept in RAM only, so they reset on reboot.
  - The display stays on for 8 s after the last button action; config auto-saves and exits after 5 s idle.
- Pressure correction `altcor` (hPa offset) is persisted in EEPROM (4 bytes at address `0x00`); blank/invalid EEPROM defaults to `0`. Config mode (`configure()`) changes by +/-0.125, auto-saves on 5s idle.
- Battery level is measured via internal bandgap (`getBandgap()`, Vcc*100). Low battery threshold is `BATT_LOW` (360 = 3.6V); below it `flashBattery()` blinks LED on pin 4.
- Keep power/save behavior intact: ADC/WDT/sleep/brown-out settings in `wdtStart()`/`sleepUntilWake()` and the bus power gating are intentional.

## Dev notes
- No repo-defined build/upload/test/lint commands or board config. Verify against the actual target board/core and installed Arduino libraries before changing pin/interrupt/power assumptions.
- Libraries referenced by includes: `Adafruit_Sensor`, `Adafruit_BMP3XX`, `Adafruit_SHT31`, `LiquidCrystal_I2C` (plus AVR/EEPROM/Wire core libs).
- When changing behavior, preserve graceful sensor-failure handling (`BMP error` path, `shtOk`/`isnan` humidity handling).
