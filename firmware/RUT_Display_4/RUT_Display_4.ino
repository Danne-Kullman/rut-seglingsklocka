#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#if __has_include("wifi_config.h")
#include "wifi_config.h"
#else
#include "wifi_config.example.h"
#endif
#include "Reader.h"
#include "panel_v4.h"


#include "Values.h"
RutReader rutRx;
RutValues rutValues;
bool rutMdns=false, rutLive=false;
uint32_t rutTried=0, rutWifiTry=0, rutLast=0, rutDraw=0, rutByte=0;
String rutState="Vantar pa Wi-Fi";
constexpr bool invertTouch=true;
#include "CanMonitor.h"
#include "Hub.h"
#include "Victron.h"
#include "Screen.h"

void setup() {
  if (!startPanel()) { while(true) delay(1000); }
  rutInit();
  canStartRut();
  eventRut("USB RX 115200");
  gfx->setTextWrap(false);
  rutShow();
  WiFi.persistent(false);
  WiFi.setHostname("rut");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(rutSSID,rutPass);
  rutWifiTry=millis();
  startVR();
}


void loop(){
 static uint32_t poll=0;
 pollVR();
 if(millis()-poll>=30){poll=millis();hubRut();}
 for(int i=0;i<1024 && USBSerial.available();i++){
   int c=USBSerial.read();if(c<0)break;
   bytesRut++;
   if(rutRx.push((char)c)){
     if(!strncmp(rutRx.last,"$PRUTV,",7)){vrUsb(rutRx.last);continue;}
     rutLast=millis();rutValues.parse(rutRx.last,rutLast);
     if(!rutLive)eventRut("USB NMEA OK");
     rutLive=true;forwardRut(rutRx.last);
   }
 }
 if(rutLive&&millis()-rutLast>=5000){rutLive=false;eventRut("USB NMEA saknas");}
 touchRut();
 if(millis()-rutDraw>=250){rutDraw=millis();rutShow();}
 delay(2);
}
