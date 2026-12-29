#pragma once
// Local simulator only. No calls to TWAI, navigation output or actuators.
static int apSocketRut=-1;
static bool apSimOnRut=false,apSimWindRut=false;
struct RutApPeer {
  int fd=-1;
  uint32_t started=0;
  char input[81]={}, reply[64]={};
  unsigned used=0, sent=0;
};
static RutApPeer apPeersRut[3];

static void stopApRut(){
  for(auto &p:apPeersRut)dropRut(p.fd);
  dropRut(apSocketRut);
  apSimOnRut=apSimWindRut=false;
}

static void apLineRut(RutApPeer& p){
  p.input[p.used]=0;
  char norm[81]={};
  unsigned n=0;
  bool space=false;
  for(unsigned i=0;i<p.used;i++){
    unsigned char c=p.input[i];
    if(c==' '||(c>=9&&c<=13)){space=n>0;continue;}
    if(space)norm[n++]=' ';
    space=false;
    norm[n++]=(c>=33&&c<=126)?c:'?';
  }
  const char* const allowed[]={
    "COURSE +1","COURSE -1","TACK PORT","TACK STARBOARD",
    "ENGAGE","STANDBY","MODE COMPASS","MODE WIND","STATUS"
  };
  bool live=!strncmp(norm,"AP ",3);
  const char* body=live?norm+3:(!strncmp(norm,"AP_DEBUG ",9)?norm+9:nullptr);
  int cmd=0;
  if(body)while(cmd<9 && strcmp(body,allowed[cmd]))++cmd;
  if(!body)strcpy(p.reply,"ERR SYNTAX");
  else if(cmd==9)strcpy(p.reply,"ERR UNKNOWN");
  else if(live&&cmd!=8)strcpy(p.reply,"ERR NOT_LIVE");
  else {
    if(cmd==4||cmd==5)apSimOnRut=cmd==4;
    if(cmd==6||cmd==7)apSimWindRut=cmd==7;
    snprintf(p.reply,sizeof p.reply,"OK %s ON=%d MODE=%d",
      cmd==8?"STATUS":"LOGGED",int(apSimOnRut),int(apSimWindRut));
  }
  char brief[35];snprintf(brief,sizeof brief,"SIM %.29s",norm);eventRut(brief);
  USBSerial.printf("[AP DEBUG] %s -> %s\n",norm,p.reply);
  strcat(p.reply,"\n");
}

static void pollApRut(){
  if(apSocketRut<0)return;
  for(auto &p:apPeersRut){
    if(p.fd<0){
      sockaddr_in addr={};socklen_t len=sizeof addr;
      int fd=accept(apSocketRut,(sockaddr*)&addr,&len);
      if(fd<0){
        int err=errno;
        if(err==EAGAIN||err==EWOULDBLOCK||err==EINTR||err==ECONNABORTED)continue;
        snprintf(apDiagRut,sizeof apDiagRut,"10111 accept E%d",err);
        eventRut(apDiagRut);dropRut(apSocketRut);return;
      }
      ++apAcceptRut;
      USBSerial.printf("[AP] TCP 10111 client %s\n",inet_ntoa(addr.sin_addr));
      p=RutApPeer{};p.fd=fd;p.started=millis();
    }
    if(uint32_t(millis()-p.started)>2000){dropRut(p.fd);continue;}
    if(!p.reply[0]){
      char buf[64];
      int n=recv(p.fd,buf,sizeof buf,MSG_DONTWAIT);
      if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK))continue;
      if(n<0){dropRut(p.fd);continue;}
      if(n==0)apLineRut(p);
      for(int i=0;i<n;++i){
        unsigned char c=buf[i];
        if(c=='\n'){apLineRut(p);break;}
        p.input[p.used++]=c;
        if(p.used==80){apLineRut(p);break;}
      }
    }
    if(p.reply[0]){
      unsigned len=strlen(p.reply);
      int n=send(p.fd,p.reply+p.sent,len-p.sent,MSG_DONTWAIT);
      if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK))continue;
      if(n<=0||(p.sent+=n)==len)dropRut(p.fd);
    }
  }
}
