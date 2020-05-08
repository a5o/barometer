#include <Wire.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BMP3XX.h"
//#include <TM1637Display.h>
//#include <LowPower.h>
#include <LiquidCrystal_I2C.h>
#include <SimpleDHT.h>
#include <avr/sleep.h>
#include <avr/wdt.h>


#define DEBUG 1

//#define CLK 12
//#define DIO 11

const int wakeUpPin = 2;

int turn = 0;
bool dispon = false;
float altcor = 0.125*24;
float pressure_vals[13];

Adafruit_BMP3XX bmp;

LiquidCrystal_I2C lcd(0x27, 2, 1, 0, 4, 5, 6, 7, 3, POSITIVE); 

byte upup[] = {
  B00100,
  B01110,
  B11111,
  B00000,
  B00100,
  B01110,
  B11111,
  B00000
};

byte up[] = {
  B00000,
  B00000,
  B00100,
  B01110,
  B11111,
  B00000,
  B00000,
  B00000
};

byte equal[] = {
  B00000,
  B00000,
  B00000,
  B11111,
  B11111,
  B00000,
  B00000,
  B00000
};

byte down[] = {
  B00000,
  B00000,
  B00000,
  B11111,
  B01110,
  B00100,
  B00000,
  B00000
};

byte downdown[] = {
  B00000,  
  B11111,
  B01110,
  B00100,
  B00000,
  B11111,
  B01110,
  B00100
};
 
int pinDHT11 = 4;
SimpleDHT11 dht11(pinDHT11);

// Create display object of type TM1637Display:
//TM1637Display display = TM1637Display(CLK, DIO);

// Create degree Celsius symbol:
//const uint8_t celsius[] = {
//  SEG_A | SEG_B | SEG_F | SEG_G//,  // Circle
  //SEG_A | SEG_D | SEG_E | SEG_F   // C
//};

// watchdog interrupt
ISR (WDT_vect) 
{
   wdt_disable();  // disable watchdog
}  // end of WDT_vect

void wakeUp()
{
  // cancel sleep as a precaution
  sleep_disable();
  // precautionary while we do other stuff
  detachInterrupt (0);
  // Just a handler for the pin interrupt.
  dispon=true;
}

void update_pressure(float (val)) {
  for (int i=1; i<13; i++){
    pressure_vals[i-1] = pressure_vals[i];
  }
  pressure_vals[12] = val;
}

float cmpfunc (const void * a, const void * b) {
   return ( *(float*)a - *(float*)b );
}

float get_trend (int start){
  float past_vals[3];
  float current_vals[3];
  int n = 0;
  for (int i=start;i<start+3;i++) {
    past_vals[n] = pressure_vals[i];
    n++;
  }
  n = 0;
  for (int i=10;i<13;i++) {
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

void setup_bmp(){
    bmp.begin();
  // Set up oversampling and filter initialization
  bmp.setTemperatureOversampling(BMP3_OVERSAMPLING_8X);
  bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
  bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
  //bmp.setOutputDataRate(BMP3_ODR_50_HZ);
  bmp.performReading();
}

void setup_lcd(){
  lcd.begin(16, 2); 
  lcd.createChar(0, downdown);
  lcd.createChar(1, down);
  lcd.createChar(2, equal);
  lcd.createChar(3, up);
  lcd.createChar(4, upup);
  lcd.clear();
  lcd.setBacklight(LOW);  
}

void setup() {
  //Serial.begin(9600);
  //pinMode(LED_BUILTIN, OUTPUT);
  pinMode(wakeUpPin, INPUT_PULLUP); 
  setup_bmp();
  setup_lcd();
  delay(1000);
  bmp.performReading();
  for (int i = 0; i<13; i++) {
    pressure_vals[i] == bmp.pressure / 100.0;
  }
  //display.clear();
  //display.setBrightness(0);
}

void loop() {
  //attachInterrupt(0, wakeUp, LOW);
  //LowPower.powerDown(SLEEP_8S, ADC_OFF, BOD_OFF);
  //detachInterrupt(0);
  //for (int i = 0;i < 13;i++) {
    //Serial.print(pressure_vals[i]);
    //Serial.print(";");
  //}
  //Serial.println();
  //Serial.print(trd);
  if (dispon == true) {
    bmp.performReading();
    float t = bmp.temperature;
    float p = bmp.pressure / 100.0;
    float trd = get_trend(0);
    float trd2 = get_trend(6);
    //int tint = float_to_int(t,3,1);
    byte temperature = 0;
    byte humidity = 0;
    int err = SimpleDHTErrSuccess;
    lcd.setBacklight(HIGH);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(t);
    lcd.print("\337C");
    if ((err = dht11.read(&temperature, &humidity, NULL)) == SimpleDHTErrSuccess) {
      lcd.setCursor( 8, 0 );
      lcd.print((int)humidity);
      lcd.print("%H");
    }
    lcd.setCursor( 0, 1 );
    lcd.print(p+altcor);
    lcd.print("hPa [");
    if (trd <= -1.5) {
      lcd.write((byte)0);
    }else if (trd > -1.5 && trd < -0.1) {
      lcd.write((byte)1);
    }else if (trd >= -0.1 && trd <= 0.1) {
      lcd.write((byte)2);
    }else if (trd > 0.1 && trd <1.5) {
      lcd.write((byte)3);
    }else if (trd >= 1.5) {
      lcd.write((byte)4);
    }
    //lcd.print(" 3:");
    if (trd2 <= -1.5) {
      lcd.write((byte)0);
    }else if (trd2 > -1.5 && trd2 < -0.1) {
      lcd.write((byte)1);
    }else if (trd2 >= -0.1 && trd2 <= 0.1) {
      lcd.write((byte)2);
    }else if (trd2 > 0.1 && trd2 <1.5) {
      lcd.write((byte)3);
    }else if (trd2 >= 1.5) {
      lcd.write((byte)4);
    }
    lcd.print("]");

    //lcd.print(trd2);
    //lcd.setCursor( 8, 1 );
    //lcd.print(trd); 
    //display.showNumberDecEx(tint, 0b11100000, true, 3, 0);
    //display.setSegments(celsius, 1, 3);
    //delay(2000);
    //display.showNumberDec(round(p+altcor));
    //delay(2000);
    //if (trd > -10 && trd < 10) {
    //  int trdint = float_to_int(trd,3,2);
    //  display.clear();
    //  display.showNumberDecEx(trdint, 0b11100000, true, 3, 1);
    //}else{
      //display.clear();
      //display.showNumberDec(round(trd));
    //}
    delay(5000);
    //display.clear();
    lcd.setBacklight(LOW);
    lcd.clear();
    dispon = false;
  }else{
    if (turn >= 225) { //8s x 225 = 30 minutes
      digitalWrite(LED_BUILTIN, HIGH);
      delay(10);
      digitalWrite(LED_BUILTIN, LOW); 
      bmp.performReading();
      float p = bmp.pressure / 100.0;
      update_pressure(p+altcor);
      turn = 0;
    }
    turn++;
   
    // disable ADC
    ADCSRA = 0;  

    // clear various "reset" flags
    MCUSR = 0;     
    // allow changes, disable reset
    WDTCSR = bit (WDCE) | bit (WDE);
    // set interrupt mode and an interval 
    WDTCSR = bit (WDIE) | bit (WDP3) | bit (WDP0);    // set WDIE, and 8 seconds delay
    wdt_reset();  // pat the dog
  
    set_sleep_mode (SLEEP_MODE_PWR_DOWN);  
    sleep_enable();

    noInterrupts ();           // timed sequence follows

    // will be called when pin D2 goes low  
    attachInterrupt (0, wakeUp, FALLING);
    EIFR = bit (INTF0);  // clear flag for interrupt 0
 
    // turn off brown-out enable in software
    MCUCR = bit (BODS) | bit (BODSE);
    MCUCR = bit (BODS); 
    interrupts ();             // guarantees next instruction executed
    sleep_cpu ();  
  
    // cancel sleep as a precaution
    sleep_disable();    
  }
}
