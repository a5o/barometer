#include <Servo.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BMP3XX.h"
#include <LowPower.h>

int turn = 0;
int turn_interval = 1;
float t;
float p;
float tr;
int f;
int prev_f;
float altcor = 0.125*24;

Adafruit_BMP3XX bmp;
Servo servo1;

float pressure_vals[]= {0,0,0,0,0,0,0}; 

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
  for (int i=1; i<7; i++){
    pressure_vals[i-1] = pressure_vals[i];
  }
  pressure_vals[6] = val;
}

void setup() {
  // put your setup code here, to run once:
  //Serial.begin(9600);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(10);
  digitalWrite(LED_BUILTIN, LOW);
  bmp.begin();
  // Set up oversampling and filter initialization
  bmp.setTemperatureOversampling(BMP3_OVERSAMPLING_8X);
  bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
  bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
  //bmp.setOutputDataRate(BMP3_ODR_50_HZ);
  servo1.attach(9);
  servo1.write(178);
}

float cmpfunc (const void * a, const void * b) {
   return ( *(float*)a - *(float*)b );
}

float get_trend (){
  float past_vals[3];
  float current_vals[3];
  for (int i=0;i<3;i++) {
    past_vals[i] = pressure_vals[i];
  }
  int n = 0;
  for (int i=4;i<7;i++) {
    current_vals[n] = pressure_vals[i];
    n++;
  }
  qsort(past_vals,3,sizeof(float),cmpfunc);
  qsort(current_vals,3,sizeof(float),cmpfunc);
  float p = past_vals[1];
  float c = current_vals[1];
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
  LowPower.powerDown(SLEEP_8S, ADC_OFF, BOD_OFF);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(10);
  digitalWrite(LED_BUILTIN, LOW);
  bmp.performReading();
  t = bmp.temperature;
  p = bmp.pressure / 100.0;
  tr = get_trend();
  if (pressure_vals[0] == 0) {
    turn_interval = 1;
  }else{
    turn_interval=225;
  }
  //Serial.print("Interval: ");
  //Serial.println(turn_interval);
  //move_servo(servo1,2.0,178.0,945.0,1085.0,p,false);
  if (turn >= turn_interval) {
    f = get_forecast();
    if (f != prev_f) {
      move_servo(servo1,2.0,178.0, 0.0, 7.0, f, true);
      prev_f = f;
    }
    turn = 0;
  }
  
  //Serial.print("Temperature = ");
  //Serial.print(t);
  //Serial.println(" *C");

  //Serial.print("Pressure = ");
  //Serial.print(p);
  //Serial.println(" hPa");
  //Serial.println();
  
  //Serial.print("Trend: ");
  //Serial.println(tr);
  //Serial.print("Forecast: ");
  //Serial.println(f);

  turn++;
}
