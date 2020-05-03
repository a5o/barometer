#include <Wire.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BMP3XX.h"
#include <TM1637Display.h>
#include <LowPower.h>

#define DEBUG 1

#define CLK 12
#define DIO 11

const int wakeUpPin = 2;

bool dispon = false;
float altcor = 0.125*24;

Adafruit_BMP3XX bmp;

// Create display object of type TM1637Display:
TM1637Display display = TM1637Display(CLK, DIO);

// Create degree Celsius symbol:
const uint8_t celsius[] = {
  SEG_A | SEG_B | SEG_F | SEG_G//,  // Circle
  //SEG_A | SEG_D | SEG_E | SEG_F   // C
};

void wakeUp()
{
    // Just a handler for the pin interrupt.
    dispon=true;
}

void setup() {
  Serial.begin(9600);
  pinMode(wakeUpPin, INPUT_PULLUP); 
  bmp.begin();
  // Set up oversampling and filter initialization
  bmp.setTemperatureOversampling(BMP3_OVERSAMPLING_8X);
  bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
  bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
  //bmp.setOutputDataRate(BMP3_ODR_50_HZ);
  display.clear();
  display.setBrightness(0);
}

void loop() {
  attachInterrupt(0, wakeUp, LOW);
  LowPower.powerDown(SLEEP_8S, ADC_OFF, BOD_OFF);
  detachInterrupt(0); 
  Serial.println("on");
  bmp.performReading();
  float t = bmp.temperature;
  float p = bmp.pressure / 100.0;
  char t_s[4];
  dtostrf(t,3,1,t_s);
  char delim[] = ".";
  char *ti = strtok(t_s,delim);
  char *tr = strtok(NULL,delim);
  String ts = String(ti);
  ts.concat(String(tr));
  int tint = ts.toInt();
  Serial.println(ti);
  Serial.println(tr);
  Serial.println(ts);
  if (dispon == true) {
    display.showNumberDecEx(tint, 0b01000000, true, 3, 0);
    display.setSegments(celsius, 1, 3);
    delay(2000);
    display.showNumberDec(round(p+altcor));
    delay(2000);
    display.clear();
    dispon = false;
  }
}
