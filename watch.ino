#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include "MAX30105.h"
#include "heartRate.h"
#include <Adafruit_MLX90614.h>

/* -------- WiFi -------- */
const char* ssid = "ASHIKA";
const char* password = "ABC21212";

/* -------- ThingSpeak -------- */
String writeKey = "TGGKX30N80JHCF6X";

/* -------- TalkBack -------- */
String talkbackID  = "56471";
String talkbackKey = "W99EZNNGWZYVN96J";

/* -------- Objects -------- */
TFT_eSPI tft = TFT_eSPI();
MAX30105 hrSensor;
Adafruit_MLX90614 mlx;

/* -------- Variables -------- */
long irValue;
int avgHR = 0;
unsigned long lastBeat = 0;

float temperature = NAN;
unsigned long lastTempRead = 0;

int doctorCode = -1;
unsigned long lastDoctorCheck = 0;

int alertCode = 0;
unsigned long lastUpload = 0;

unsigned long lastDisplay = 0;   // display refresh timer

void setup(){

  Serial.begin(115200);

  Wire.begin(25,26);      // MAX30102
  Wire1.begin(21,22);     // MLX90614

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN);
  tft.setTextSize(2);

  /* HR Sensor */
  if(!hrSensor.begin(Wire, I2C_SPEED_FAST)){
    tft.println("HR Sensor FAIL");
    while(1);
  }

  // Faster sampling
  hrSensor.setup(60,4,2,200,411,4096);
  hrSensor.setPulseAmplitudeRed(0x2F);
  hrSensor.setPulseAmplitudeIR(0x2F);
  hrSensor.setPulseAmplitudeGreen(0);

  /* Temp Sensor */
  if(!mlx.begin(0x5A,&Wire1)){
    tft.println("Temp FAIL");
    while(1);
  }

  /* WiFi */
  tft.println("Connecting WiFi");
  WiFi.begin(ssid,password);

  while(WiFi.status()!=WL_CONNECTED){
    delay(500);
    tft.print(".");
  }

  tft.println("\nWiFi OK");
}

void loop(){

/* -------- HEART RATE -------- */

  irValue = hrSensor.getIR();

  if(irValue > 10000 && checkForBeat(irValue)){
    long delta = millis() - lastBeat;
    lastBeat = millis();

    int bpm = 60000/delta;

    if(bpm > 40 && bpm < 180){
      avgHR = (avgHR*3 + bpm)/4;
    }
  }

  if(irValue < 8000){
    avgHR = 0;
  }

/* -------- TEMPERATURE -------- */

  if(millis()-lastTempRead > 2000){

    float t = mlx.readObjectTempC();

    if(!isnan(t) && t>20 && t<45){
      temperature = t;
    }

    lastTempRead = millis();
  }

/* -------- ALERT LOGIC -------- */
/* -------- ALERT LOGIC (TEST MODE) -------- */
alertCode = 2;   // 🔥 Force Emergency for testing
/* -------- DOCTOR TALKBACK -------- */

  if(WiFi.status()==WL_CONNECTED && millis()-lastDoctorCheck>8000){

    HTTPClient http;

    String url = "http://api.thingspeak.com/talkbacks/" + talkbackID +
                 "/commands/execute.json?api_key=" + talkbackKey;

    http.begin(url);
    int code = http.GET();

    if(code>0){

      String payload = http.getString();

      int start = payload.indexOf("\"command_string\":\"");

      if(start!=-1){

        start += 18;
        int end = payload.indexOf("\"",start);

        String cmd = payload.substring(start,end);

        doctorCode = cmd.toInt();

      }
    }

    http.end();
    lastDoctorCheck = millis();
  }

/* -------- SERIAL DEBUG -------- */

  Serial.print("HR:");
  Serial.print(avgHR);
  Serial.print(" Temp:");
  Serial.print(temperature);
  Serial.print(" Alert:");
  Serial.print(alertCode);
  Serial.print(" Doctor:");
  Serial.println(doctorCode);

/* -------- DISPLAY (refresh every 1 second) -------- */

  if(millis() - lastDisplay > 1000){

    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);

    tft.setCursor(10,5);
    tft.println("Health Watch");

    tft.setCursor(10,35);
    tft.print("HR: ");
    tft.println(avgHR>0 ? String(avgHR)+" bpm" : "--");

    tft.setCursor(10,65);
    tft.print("Temp: ");
    tft.println(!isnan(temperature) ? String(temperature,1)+" C" : "--");

    tft.setCursor(10,95);
    tft.print("Alert: ");

    if(alertCode==0){
      tft.setTextColor(TFT_GREEN, TFT_BLACK);
      tft.println("Normal");
    }
    else if(alertCode==1){
      tft.setTextColor(TFT_YELLOW, TFT_BLACK);
      tft.println("Warning");
    }
    else if(alertCode==2){
      tft.setTextColor(TFT_RED, TFT_BLACK);
      tft.println("Emergency");
    }

    tft.setTextColor(TFT_GREEN, TFT_BLACK);

    tft.setCursor(10,115);
    tft.print("Doctor: ");

    if(doctorCode==0) tft.println("Normal");
    else if(doctorCode==1) tft.println("Call Doctor");
    else if(doctorCode==2) tft.println("ER NOW");
    else tft.println("--");

    lastDisplay = millis();
  }

/* -------- THINGSPEAK UPLOAD -------- */

  if(WiFi.status()==WL_CONNECTED &&
     millis()-lastUpload>16000 &&
     avgHR>0 &&
     !isnan(temperature)){

    HTTPClient http;

    String url="http://api.thingspeak.com/update?api_key="+writeKey+
               "&field1="+String(avgHR)+
               "&field3="+String(temperature,1)+
               "&field4="+String(alertCode);

    http.begin(url);
    http.GET();
    http.end();

    lastUpload = millis();
  }

delay(5);
}