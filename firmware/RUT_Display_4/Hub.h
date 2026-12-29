#pragma once
#include <lwip/sockets.h>
#include <unistd.h>
#include <lwip/inet.h>
#include <fcntl.h>
#include <errno.h>
int listener=-1, peers[4]={-1,-1,-1,-1};
uint32_t forwarded=0,drops=0,bytesRut=0;
String eventsRut[4];
void eventRut(String s){
 for(int i=3;i>0;--i)eventsRut[i]=eventsRut[i-1];
 eventsRut[0]=String(millis()/1000)+"s "+s;
 USBSerial.println(eventsRut[0]);
}
int clientsRut(){
 int n=0;for(int fd:peers)if(fd>=0)n++;return n;
}
void dropRut(int &fd){if(fd>=0){close(fd);fd=-1;}}
static char apDiagRut[24]="10111 WAIT";
static unsigned apAcceptRut=0;
#include "ApDebug.h"
void stopHub(){
 stopApRut();strcpy(apDiagRut,"10111 WAIT");
 for(int &fd:peers)dropRut(fd);
 dropRut(listener);
 if(rutMdns)MDNS.end();
 rutMdns=false;
}
bool listenRut(int &fd,uint16_t port){
 auto fail=[&](const char* stage){
   int err=errno;
   char msg[40];snprintf(msg,sizeof msg,"%u %s E%d",unsigned(port),stage,err);
   if(port==10111)snprintf(apDiagRut,sizeof apDiagRut,"%s",msg);
   dropRut(fd);eventRut(msg);
   USBSerial.printf("[TCP] %s: %s\n",msg,strerror(err));
   return false;
 };
 fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
 if(fd<0)return fail("socket");
 int yes=1;
 setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
 sockaddr_in a={};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=htonl(INADDR_ANY);
 if(fcntl(fd,F_SETFL,O_NONBLOCK)<0)return fail("fcntl");
 if(bind(fd,(sockaddr*)&a,sizeof a)<0)return fail("bind");
 if(listen(fd,port==10111?2:4)<0)return fail("listen");
 if(port==10111)strcpy(apDiagRut,"10111 LISTEN");
 return true;
}
void hubRut(){
 static String previous;
 static uint32_t tried=0;
 String ip=WiFi.isConnected()?WiFi.localIP().toString():String("0.0.0.0");
 if(previous!=ip){stopHub();previous=ip;tried=0;eventRut("IP "+ip);}
 if(ip=="0.0.0.0"){
   if(millis()-rutWifiTry>15000){WiFi.reconnect();rutWifiTry=millis();}
   return;
 }
 if(!tried||millis()-tried>5000){
   tried=millis();
   if(listener<0 && listenRut(listener,10110))eventRut("TCP 10110 OK");
   if(apSocketRut<0 && listenRut(apSocketRut,10111))eventRut("AP DEBUG 10111 OK");
   if(!rutMdns){
     rutMdns=MDNS.begin("rut");
     if(rutMdns)MDNS.addService("nmea-0183","tcp",10110);
     eventRut(rutMdns?"mDNS startad":"mDNS fel");
   }
 }
 pollApRut();
 if(listener<0)return;
 for(int &fd:peers)if(fd>=0){
   char data[64];int n=recv(fd,data,sizeof data,MSG_DONTWAIT);
   if(n==0||(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK)){dropRut(fd);eventRut("TCP fran");}
 }
 sockaddr_in remote={};socklen_t len=sizeof remote;
 int next=accept(listener,(sockaddr*)&remote,&len);
 if(next<0)return;
 for(int &fd:peers)if(fd<0){
   fd=next;eventRut(String("TCP + ")+inet_ntoa(remote.sin_addr));return;
 }
 dropRut(next);drops++;eventRut("TCP fullt");
}
void forwardRut(const char *line){
 char msg[132];int n=snprintf(msg,sizeof msg,"%s\r\n",line);
 for(int &fd:peers)if(fd>=0){
   if(send(fd,msg,n,MSG_DONTWAIT)==n)++forwarded;
   else {dropRut(fd);++drops;eventRut("TCP skrivfel");}
 }
}
