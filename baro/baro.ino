#include <Wire.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BMP3XX.h"
#include "Adafruit_SHT31.h"
#include <LiquidCrystal_I2C.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <EEPROM.h>

Adafruit_SHT31 sht31 = Adafruit_SHT31();
Adafruit_BMP3XX bmp;
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int wakeUpPin = 2;
const int wakeUpPinConf = 3;
const int lcdPower = 9;
const int plusPin = 5;
const int minusPin = 6;
const byte LED = 4;
long unsigned conftimer = millis();

const long InternalReferenceVoltage = 1062;  // Adjust to your board's internal bandgap (mV)
const int BATT_LOW = 360;                    // Vcc*100: 360 = 3.6 V

volatile bool dispon = false;
volatile bool confdisplay = false;
volatile unsigned int wdtTicks = 0;
float altcor;
float pressure_vals[13];

byte upup[] = { B00100, B01110, B11111, B00000, B00100, B01110, B11111, B00000 };
byte up[] = { B00000, B00000, B00100, B01110, B11111, B00000, B00000, B00000 };
byte equal[] = { B00000, B00000, B00000, B11111, B11111, B00000, B00000, B00000 };
byte down[] = { B00000, B00000, B00000, B11111, B01110, B00100, B00000, B00000 };
byte downdown[] = { B00000, B11111, B01110, B00100, B00000, B11111, B01110, B00100 };
byte bat1[] = { B00111, B01000, B10011, B10111, B10111, B10011, B01000, B00111 };
byte bat2[] = { B11111, B00000, B11111, B11111, B11111, B11111, B00000, B11111 };
byte bat3[] = { B11100, B00010, B11001, B11101, B11101, B11001, B00010, B11100 };

void from_eeprom(void *ptr, unsigned char dim, unsigned char start_position) {
  for (unsigned char k = 0; k < dim; k++) {
    ((unsigned char*)ptr)[k] = EEPROM.read(start_position + k);
  }
}

void to_eeprom(void *ptr, unsigned char dim, unsigned char start_position) {
  for (unsigned char k = 0; k < dim; k++) {
    EEPROM.write(start_position + k, ((unsigned char*)ptr)[k]);
  }
}

// I2C bus on/off. The LCD backpack is powered by lcdPower (pin 9) and must be
// ON before any sensor access (bus pull-ups live there).
void bus_on() {
  Wire.begin();
  digitalWrite(lcdPower, HIGH);
  delay(200);
}

void bus_off() {
  digitalWrite(lcdPower, LOW);
  TWCR &= ~(bit(TWEN) | bit(TWIE) | bit(TWEA));
  digitalWrite(A4, LOW);
  digitalWrite(A5, LOW);
}

// watchdog interrupt: count 8 s ticks; keep the WDT running as the timebase
ISR(WDT_vect) {
  wdtTicks++;
}

void wakeUp() {
  sleep_disable();
  detachInterrupt(0);
  detachInterrupt(1);
  dispon = true;
}

void wakeUpConf() {
  sleep_disable();
  detachInterrupt(0);
  detachInterrupt(1);
  confdisplay = true;
}

void update_pressure(float val) {
  for (int i = 1; i < 13; i++) {
    pressure_vals[i - 1] = pressure_vals[i];
  }
  pressure_vals[12] = val;
}

int cmpfunc(const void *a, const void *b) {
  float x = *(float*)a, y = *(float*)b;
  return (x > y) - (x < y);
}

float get_trend(int start) {
  float past_vals[3];
  float current_vals[3];
  int n = 0;
  for (int i = start; i < start + 3; i++) {
    past_vals[n++] = pressure_vals[i];
  }
  n = 0;
  for (int i = 10; i < 13; i++) {
    current_vals[n++] = pressure_vals[i];
  }
  qsort(past_vals, 3, sizeof(float), cmpfunc);
  qsort(current_vals, 3, sizeof(float), cmpfunc);
  return current_vals[1] - past_vals[1];
}

const char* get_forecast(float t, float p) {
  if (p < 1009.00) {
    if (t >= 0.0) return "cooler";
    else if (t >= -1.50) return "rain";
    else return "storm";
  } else if (p <= 1022.00) {
    if (t > 1.50) return "clearng";
    else if (t >= -1.50) return "stable";
    else return "rain";
  } else {
    if (t < -1.50) return "change";
    else if (t < 0) return "fair";
    else return "dry";
  }
}

// Code courtesy of "Coding Badly" and "Retrolefty" from the Arduino forum
// results are Vcc * 100 (5V -> 500)
int getBandgap() {
  ADCSRA = bit(ADEN) | bit(ADPS2) | bit(ADPS1) | bit(ADPS0);  // ADC on, prescaler 128
  ADMUX = bit(REFS0) | bit(MUX3) | bit(MUX2) | bit(MUX1);
  delay(2);  // let the reference settle
  for (byte i = 0; i < 2; i++) {  // first conversion is discarded
    ADCSRA |= bit(ADSC);
    while (ADCSRA & bit(ADSC)) { }
  }
  return (((InternalReferenceVoltage * 1024) / ADC) + 5) / 10;
}

void flashBattery() {
  pinMode(LED, OUTPUT);
  for (byte i = 0; i < 10; i++) {
    digitalWrite(LED, HIGH);
    delay(50);
    digitalWrite(LED, LOW);
    delay(50);
  }
  pinMode(LED, INPUT);
}

bool setup_bmp() {
  bool ok = bmp.begin_I2C();          // 0x77
  if (!ok) ok = bmp.begin_I2C(0x76);  // alternative address
  if (!ok) return false;
  bmp.setTemperatureOversampling(BMP3_OVERSAMPLING_8X);
  bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
  bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
  bmp.performReading();
  delay(200);
  return bmp.performReading();
}

void setup_lcd() {
  lcd.init();
  lcd.backlight();
  lcd.createChar(0, downdown);
  lcd.createChar(1, down);
  lcd.createChar(2, equal);
  lcd.createChar(3, up);
  lcd.createChar(4, upup);
  lcd.createChar(5, bat1);
  lcd.createChar(6, bat2);
  lcd.createChar(7, bat3);
  lcd.clear();
}

void battery_sym() {
  int b = getBandgap();
  lcd.setCursor(13, 0);
  if (b > 360) lcd.write((byte)5);
  if (b > 375) lcd.write((byte)6);
  if (b > 400) lcd.write((byte)7);
}

void print_trend(float trd) {
  if (trd <= -1.5) lcd.write((byte)0);
  else if (trd < -0.1) lcd.write((byte)1);
  else if (trd <= 0.1) lcd.write((byte)2);
  else if (trd < 1.5) lcd.write((byte)3);
  else lcd.write((byte)4);
}

// Arm the WDT once: interrupt mode, 8 s. It keeps running during sleep and
// during display/config, so button wakes do not reset the sampling schedule.
void wdtStart() {
  noInterrupts();
  MCUSR = 0;
  WDTCSR = bit(WDCE) | bit(WDE);
  WDTCSR = bit(WDIE) | bit(WDP3) | bit(WDP0);  // interrupt mode, 8 s
  wdt_reset();
  interrupts();
}

unsigned int readTicks() {
  noInterrupts();
  unsigned int t = wdtTicks;
  interrupts();
  return t;
}

void sleepUntilWake() {
  ADCSRA = 0;  // disable ADC
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();

  noInterrupts();
  attachInterrupt(0, wakeUp, FALLING);
  attachInterrupt(1, wakeUpConf, FALLING);
  EIFR = bit(INTF0);
  EIFR = bit(INTF1);

  // turn off brown-out detection during sleep
  MCUCR = bit(BODS) | bit(BODSE);
  MCUCR = bit(BODS);
  interrupts();
  sleep_cpu();

  sleep_disable();
}

void show_corr(float v) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Pressure corr.");
  lcd.setCursor(0, 1);
  lcd.print(v);
}

void configure() {
  float newaltcor = altcor;
  conftimer = millis();
  show_corr(newaltcor);
  while (true) {
    long unsigned current_time = millis();
    if ((current_time - conftimer) > 5000) {
      if (newaltcor != altcor) {
        altcor = newaltcor;
        to_eeprom(&altcor, 4, 0x00);
      }
      return;
    }
    if ((current_time - conftimer) > 250) {
      if (digitalRead(plusPin) == LOW) {
        newaltcor += 0.125;
        show_corr(newaltcor);
        conftimer = millis();
      } else if (digitalRead(minusPin) == LOW) {
        newaltcor -= 0.125;
        if (newaltcor < 0) newaltcor = 0;
        show_corr(newaltcor);
        conftimer = millis();
      }
    }
  }
}

void setup() {
  pinMode(wakeUpPin, INPUT_PULLUP);
  pinMode(wakeUpPinConf, INPUT_PULLUP);
  pinMode(lcdPower, OUTPUT);
  pinMode(plusPin, INPUT_PULLUP);
  pinMode(minusPin, INPUT_PULLUP);

  from_eeprom(&altcor, 4, 0x00);
  if (isnan(altcor) || altcor < 0 || altcor > 100) altcor = 0;  // blank EEPROM

  bus_on();
  float p = 1013.0;
  if (setup_bmp()) p = bmp.pressure / 100.0;
  for (int i = 0; i < 13; i++) pressure_vals[i] = p + altcor;
  bus_off();

  wdtStart();
}

void loop() {
  if (readTicks() >= 225) {  // 8 s x 225 = 30 minutes
    bus_on();
    if (setup_bmp()) {
      update_pressure(bmp.pressure / 100.0 + altcor);
    }
    bus_off();
    noInterrupts();
    wdtTicks -= 225;  // keep any ticks that occurred during the sample
    interrupts();
  }

  if (dispon) {
    bus_on();
    bool shtOk = sht31.begin(0x44);
    float humidity = shtOk ? sht31.readHumidity() : NAN;
    bool bmpOk = setup_bmp();
    setup_lcd();

    lcd.clear();
    lcd.setCursor(0, 0);
    if (bmpOk) {
      float t = bmp.temperature;
      float p = bmp.pressure / 100.0;
      float trd = get_trend(0);
      float trd2 = get_trend(6);

      lcd.print(t);
      lcd.print("\337C");
      if (!isnan(humidity)) {
        lcd.setCursor(8, 0);
        lcd.print((int)round(humidity));
        lcd.print("%H");
      }
      battery_sym();
      lcd.setCursor(0, 1);
      lcd.print((int)round(p + altcor));
      lcd.print("h ");
      print_trend(trd);
      print_trend(trd2);
      lcd.print(" ");
      lcd.print(get_forecast(trd2, p + altcor));
    } else {
      lcd.print("BMP error");
      battery_sym();
    }
    delay(8000);
    bus_off();
    dispon = false;
  } else if (confdisplay) {
    bus_on();
    setup_lcd();
    configure();
    bus_off();
    confdisplay = false;
  }
  if (getBandgap() < BATT_LOW) {
    flashBattery();
  }
  sleepUntilWake();
}