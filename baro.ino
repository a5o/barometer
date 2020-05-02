#include <Servo.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BMP3XX.h"
#include <TM1637Display.h>

#define DEBUG 1

#define CLK 12
#define DIO 11

unsigned long prev_measure = millis();
int f;
int prev_f;
long interval;
float altcor = 0.125*24;

Adafruit_BMP3XX bmp;
Servo servo1;

// Create display object of type TM1637Display:
TM1637Display display = TM1637Display(CLK, DIO);

float pressure_vals[]= {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}; 

// Create degree Celsius symbol:
const uint8_t celsius[] = {
  SEG_A | SEG_B | SEG_F | SEG_G,  // Circle
  SEG_A | SEG_D | SEG_E | SEG_F   // C
};

int move_servo(Servo servo,float min_angle,float max_angle, float min_val, float max_val, float value, bool reverse){
   float range_angle = max_angle-min_angle+1;
   float range_vals = max_val-min_val+1;
   int angle = (value-min_val)/range_vals*range_angle+min_angle;
   if (reverse == true) {
    angle = max_angle-angle;
   }
   servo.write(angle);
   return (value);
}

void update_pressure(float (val)) {
  for (int i=1; i<20; i++){
    pressure_vals[i-1] = pressure_vals[i];
  }
  pressure_vals[19] = val;
}

void setup() {
  // put your setup code here, to run once:
  #ifdef DEBUG
  Serial.begin(9600);
  while (!Serial);
  Serial.println("BMP388 test");

  if (!bmp.begin()) {
    Serial.println("Could not find a valid BMP3 sensor, check wiring!");
    while (1);
  }
  #endif
  // Set up oversampling and filter initialization
  bmp.setTemperatureOversampling(BMP3_OVERSAMPLING_8X);
  bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
  bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
  //bmp.setOutputDataRate(BMP3_ODR_50_HZ);
  servo1.attach(9);
  servo1.write(178);
  display.clear();
  display.setBrightness(0);
}

float cmpfunc (const void * a, const void * b) {
   return ( *(float*)a - *(float*)b );
}

float get_trend (){
  float past_vals[5];
  float current_vals[5];
  for (int i=0;i<5;i++) {
    past_vals[i] = pressure_vals[i];
  }
  int n = 0;
  for (int i=15;i<20;i++) {
    current_vals[n] = pressure_vals[i];
    n++;
  }
  qsort(past_vals,5,sizeof(float),cmpfunc);
  qsort(current_vals,5,sizeof(float),cmpfunc);
  float p = past_vals[2];
  float c = current_vals[2];
  return c-p;
}

int get_forecast() {
  float p = bmp.pressure/100.00+altcor;
  int result = -1;
  update_pressure(p);
  float t = get_trend();
  if (p < 1009.00) {
    if (t >= -0.2) {
      result = 2; //clearing or cooler weather;
    }else if (t >= -1.50 && t < -0.2) {
      result = 1; //rain
    }else if (t < 1.5) {
      result = 0; //storm
    }
  }else if (p >= 1009.00 && p <= 1022.00){
    if (t >= -1.50 && t <= 1.50) {
      result = 3; //stable
    }else if (t > 1.50) {
      result = 4; //clearing
    }else if (t < -1.50) {
      result = 1; //rain
    }
  }else if (p > 1022.00){
    if (t <-1.50) {
      result = 5; //change
    }else if (t >= -1.50 && t < 0) {
      result = 6; //fair weather
    }else if (t >= 0) {
      result = 7; //dry weather
    }
  }
  return result;
}

void loop() {
  // put your main code here, to run repeatedly:
  if (! bmp.performReading()) {
    #ifdef DEBUG
    Serial.println("Failed to perform reading :(");
    #endif
    return;
  }
  float t = bmp.temperature;
  float p = bmp.pressure / 100.0;
  float tr = get_trend();
  if (pressure_vals[0] == 0) {
    interval = 10000;
  }else{
    interval=720000;
  }
  #ifdef DEBUG
  Serial.print("Interval: ");
  Serial.println(interval);
  #endif
  if ((millis() - prev_measure) > interval) {
    f = get_forecast();
    if (f != prev_f) {
      move_servo(servo1,2.0,178.0, 0.0, 7.0, f, true);
      prev_f = f;
    }
    prev_measure = millis();
  }
  #ifdef DEBUG
  Serial.print("Temperature = ");
  Serial.print(t);
  Serial.println(" *C");

  Serial.print("Pressure = ");
  
  Serial.print(p);
  Serial.println(" hPa");
  Serial.println();
  #endif 
  
  #ifdef DEBUG
  for (int i=0;i<20;i++) {
    Serial.print(pressure_vals[i]);
    Serial.print("; ");
  }
  Serial.println();
  Serial.print("Trend: ");
  Serial.println(tr);
  Serial.print("Forecast: ");
  Serial.println(f);
  #endif  
  
  display.showNumberDec(round(t), false, 2, 0);
  display.setSegments(celsius, 2, 2);
  delay(2000);
  display.showNumberDec(round(p));
  delay(2000);
  display.showNumberDec(f);
  delay(2000);  
}
