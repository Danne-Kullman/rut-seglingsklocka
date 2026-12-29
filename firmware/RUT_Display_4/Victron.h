#pragma once
#include <NimBLEDevice.h>
#include <mbedtls/aes.h>
#include "VicDecode.h"
#if __has_include("victron_config.h")
#include "victron_config.h"
#else
#include "victron_config.example.h"
#endif
struct VRpacket {char mac[18];int rssi;uint8_t data[26];int n;};
static QueueHandle_t vrQueue;
static bool vrTest=!*bmvMacRut&&!*solarMacRut,vrScan=false;
static uint32_t vrOut=0;
struct VRunit {
 EnergyRut e;
 String address="-",status="Vantar";
 int rssi=0;
 uint32_t count=0,last=0,rx=0;
};
static VRunit vr[3];
class VRscanCB : public NimBLEScanCallbacks{
 void onResult(const NimBLEAdvertisedDevice* dev) override{
   if(!dev->haveManufacturerData())return;
   auto m=dev->getManufacturerData();
   auto p=(const uint8_t*)m.data();
   if(m.size()<10||p[0]!=0xe1||p[1]!=0x02||p[2]!=0x10||(p[6]!=1&&p[6]!=2))return;
   VRpacket pkt={};
   snprintf(pkt.mac,sizeof pkt.mac,"%s",dev->getAddress().toString().c_str());
   pkt.rssi=dev->getRSSI();pkt.n=m.size()>26?26:m.size();
   memcpy(pkt.data,p,pkt.n);xQueueSend(vrQueue,&pkt,0);
 }
};
static VRscanCB scanCBRut;
void startVR(){
 vrQueue=xQueueCreate(12,sizeof(VRpacket));
 if(!vrQueue||!NimBLEDevice::init("RUT-HUB")){eventRut("BLE init fel");return;}
 auto scan=NimBLEDevice::getScan();
 scan->setScanCallbacks(&scanCBRut,true);
 scan->setActiveScan(false);scan->setInterval(160);scan->setWindow(48);
 scan->setMaxResults(0);scan->setDuplicateFilter(false);
 vrScan=scan->start(0);
 eventRut(vrScan?"BLE Victron RX":"BLE scan fel");
}
String vrNum(float n,int places=2){return isfinite(n)?String(n,places):String("");}
void vrSend(String body){
 if(body.length()>76)return;
 uint8_t c=0;for(unsigned i=0;i<body.length();i++)c^=body[i];
 char line[83];snprintf(line,sizeof line,"$%s*%02X",body.c_str(),c);
 forwardRut(line);vrOut++;
}
void vrAccept(int k,const uint8_t *d,int n){
 auto &u=vr[k];EnergyRut val;
 if(!decodeRut(k,d,n,val)){u.status="Datafel";return;}
 u.e=val;u.last=millis();u.count++;u.status=vrTest?"SIM USB":"BLE OK";
 String id=k==2?"000":"001";
 String body=String("IIXDR,U,")+vrNum(val.v)+",V,BATVOLT"+id;
 if(isfinite(val.a))body+=",I,"+vrNum(val.a,3)+",A,BATCURR"+id;
 if(isfinite(val.temp))body+=",C,"+vrNum(val.temp,1)+",C,BATTEMP"+id;
 vrSend(body);
 if(k==2)vrSend(String("PRUTB,")+vrNum(val.soc,1)+","+vrNum(val.ah,1)+","+vrNum(val.minutes,0));
 else vrSend(String("PRUTS,")+vrNum(val.pv,0)+","+vrNum(val.kwh));
}
bool vrHex(const char*s,uint8_t *out,int n){
 if(strlen(s)!=2*n)return false;
 for(int i=0;i<n;i++){
   int a=RutReader::hexDigit(s[i*2]),b=RutReader::hexDigit(s[i*2+1]);
   if(a<0||b<0)return false;
   out[i]=16*a+b;
 }
 return true;
}
void vrUsb(const char*s){
 if(!vrTest||strlen(s)<13||s[8]!=',')return;
 int k=s[7]-'0';if(k!=1&&k!=2)return;
 String h=String(s).substring(9,strlen(s)-3);
 uint8_t buf[16];int n=k==2?15:12;
 if(vrHex(h.c_str(),buf,n))vrAccept(k,buf,n);
}
void pollVR(){
 VRpacket pkt;
 for(int j=0;j<6&&vrQueue&&xQueueReceive(vrQueue,&pkt,0)==pdTRUE;j++){
   uint8_t *p=pkt.data;int k=p[6];auto &u=vr[k];
   const char *mac=k==2?bmvMacRut:solarMacRut,*key=k==2?bmvKeyRut:solarKeyRut;
   if(*mac&&strcasecmp(mac,pkt.mac))continue;
   u.address=pkt.mac;u.rssi=pkt.rssi;u.rx++;
   if(vrTest)continue;
   if(!*mac){u.status="MAC saknas";continue;}
   uint8_t keybuf[16],nonce[16]={p[7],p[8]},stream[16]={},plain[16]={};
   if(!vrHex(key,keybuf,16)||keybuf[0]!=p[9]){u.status="Kontrollera nyckel";continue;}
   size_t offset=0;
   mbedtls_aes_context ctx;mbedtls_aes_init(&ctx);
   int rc=mbedtls_aes_setkey_enc(&ctx,keybuf,128);
   if(!rc)rc=mbedtls_aes_crypt_ctr(&ctx,pkt.n-10,&offset,nonce,stream,p+10,plain);
   mbedtls_aes_free(&ctx);
   if(rc){u.status="AES fel";continue;}
   vrAccept(k,plain,pkt.n-10);
 }
}
