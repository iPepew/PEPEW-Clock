#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
// Fixed QR Model 2 version 3-L, byte mode, mask 0. One RS block: 55 data + 15 ECC.
// No dynamic allocation. Maximum byte payload 53. Render with four-module quiet zone.
namespace PepewQR {
constexpr int N=29;
struct Code {
  uint8_t m[N][N], f[N][N];
  void set(int x,int y,bool v){if(x>=0&&y>=0&&x<N&&y<N){m[y][x]=v;f[y][x]=1;}}
  void finder(int cx,int cy){for(int y=-4;y<=4;y++)for(int x=-4;x<=4;x++){int a=x<0?-x:x,b=y<0?-y:y,d=a>b?a:b;set(cx+x,cy+y,d!=2&&d!=4);}}
  void format(){const uint16_t bits=0x77c4;for(int i=0;i<=5;i++)set(8,i,(bits>>i)&1);set(8,7,(bits>>6)&1);set(8,8,(bits>>7)&1);set(7,8,(bits>>8)&1);for(int i=9;i<15;i++)set(14-i,8,(bits>>i)&1);for(int i=0;i<8;i++)set(N-1-i,8,(bits>>i)&1);for(int i=8;i<15;i++)set(8,N-15+i,(bits>>i)&1);set(8,N-8,true);}
};
inline uint8_t mul(uint8_t a,uint8_t b){uint8_t z=0;while(b){if(b&1)z^=a;bool hi=a&128;a<<=1;if(hi)a^=0x1d;b>>=1;}return z;}
inline void append(uint8_t *data,int &pos,unsigned val,int count){for(int i=count-1;i>=0;i--){if((val>>i)&1)data[pos>>3]|=1<<(7-(pos&7));++pos;}}
inline bool encode(const char *s,Code &q){
  const size_t len=strlen(s);if(len>53)return false;
  memset(&q,0,sizeof(q));uint8_t data[70]={};int pos=0;
  append(data,pos,4,4);append(data,pos,len,8);for(size_t i=0;i<len;i++)append(data,pos,(uint8_t)s[i],8);
  append(data,pos,0,4);while(pos&7)append(data,pos,0,1);for(int i=pos/8;i<55;i++)data[i]=(i-pos/8)%2?0x11:0xec;
  uint8_t gen[15]={};gen[14]=1;uint8_t root=1;
  for(int i=0;i<15;i++){for(int j=0;j<15;j++){gen[j]=mul(gen[j],root);if(j<14)gen[j]^=gen[j+1];}root=mul(root,2);}
  for(int i=0;i<55;i++){uint8_t factor=data[i]^data[55];for(int j=0;j<14;j++)data[55+j]=data[56+j]^mul(gen[j],factor);data[69]=mul(gen[14],factor);}
  for(int i=0;i<N;i++){q.set(6,i,i%2==0);q.set(i,6,i%2==0);}
  q.finder(3,3);q.finder(N-4,3);q.finder(3,N-4);
  for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){int a=x<0?-x:x,b=y<0?-y:y,d=a>b?a:b;q.set(22+x,22+y,d!=1);}
  q.format();int bit=0;
  for(int right=N-1;right>=1;right-=2){if(right==6)right=5;for(int v=0;v<N;v++){int y=((right+1)&2)==0?N-1-v:v;for(int j=0;j<2;j++){int x=right-j;if(q.f[y][x])continue;bool b=bit<560&&((data[bit>>3]>>(7-(bit&7)))&1);q.m[y][x]=b^((x+y)%2==0);++bit;}}}
  return bit==567;
}
}
