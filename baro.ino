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
float pressure_vals[]= {0,0,0,0,0,0,0};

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

void update_pressure(float (val)) {
  for (int i=1; i<7; i++){
    pressure_vals[i-1] = pressure_vals[i];
  }
  pressure_vals[6] = val;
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

int float_to_int(float val,int len, int dec){
  char v_s[len+1];
  dtostrf(val,len,dec,v_s);
  char delim[] = ".";
  char *vi = strtok(v_s,delim);
  char *vr = strtok(NULL,delim);
  String vs = String(vi);
  vs.concat(String(vr));
  int result = vs.toInt();
  return result;
}

void setup() {
  Serial.begin(9600);
  //pinMode(LED_BUILTIN, OUTPUT);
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
  float trd = get_trend();
  //char t_s[4];
  //dtostrf(t,3,1,t_s);
  //char delim[] = ".";
  //char *ti = strtok(t_s,delim);
  //char *tr = strtok(NULL,delim);
  //String ts = String(ti);
  //ts.concat(String(tr));
  //int tint = ts.toInt();
  if (dispon == true) {
    int tint = float_to_int(t,3,1);
    display.showNumberDecEx(tint, 0b01000000, true, 3, 0);
    display.setSegments(celsius, 1, 3);
    delay(2000);
    display.showNumberDec(round(p+altcor));
    delay(2000);
    if (trd > -10 && trd < 10) {
      int trdint = float_to_int(trd,3,2);
      display.showNumberDecEx(trdint, 0b01000000, true, 3, 1);
    }else{
      display.showNumberDec(round(trd));
    }
    delay(2000);
    display.clear();
    dispon = false;
  }else{
    //digitalWrite(LED_BUILTIN, HIGH);
    //delay(10);
    //digitalWrite(LED_BUILTIN, LOW); 
    update_pressure(round(p+altcor));
  }
}
