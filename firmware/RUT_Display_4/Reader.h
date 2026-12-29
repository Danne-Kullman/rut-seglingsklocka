#pragma once
#include <string.h>
struct RutReader {
  char buf[129]={}, last[129]={};
  unsigned n=0, good=0, bad=0;
  static int hexDigit(char c) {
    if(c>='0' && c<='9') return c-'0';
    if(c>='a' && c<='f') return c-'a'+10;
    if(c>='A' && c<='F') return c-'A'+10;
    return -1;
  }
  bool push(char c) {
    if(c=='$' || c=='!') { n=1; buf[0]=c; return false; }
    if(!n) return false;
    if(c!='\r' && c!='\n') {
      if(n>=128 || c<32 || c>126) { n=0; ++bad; }
      else buf[n++]=c;
      return false;
    }
    unsigned len=n; n=0;
    if(len<10 || buf[6]!=',' || buf[len-3]!='*') { ++bad; return false; }
    unsigned char sum=0;
    for(unsigned i=1;i<len-3;i++) sum^=buf[i];
    if(hexDigit(buf[len-2])!=(sum>>4) || hexDigit(buf[len-1])!=(sum&15)) { ++bad; return false; }
    buf[len]=0; strcpy(last,buf); ++good; return true;
  }
};
