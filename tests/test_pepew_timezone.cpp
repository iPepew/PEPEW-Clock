#include "../PEPEWMiner/pepew_timezone.h"
#include <assert.h>
#include <stdlib.h>
#include <time.h>
#include <stdio.h>
static void check(const char *zone,time_t stamp,int hour,int minute){
  char rule[96];assert(PepewTimezone::resolveAt(zone,rule,sizeof(rule),stamp));
  assert(setenv("TZ",rule,1)==0);tzset();struct tm t;assert(localtime_r(&stamp,&t));
  if(t.tm_hour!=hour || t.tm_min!=minute){fprintf(stderr,"%s (%s): %02d:%02d expected %02d:%02d\n",zone,rule,t.tm_hour,t.tm_min,hour,minute);abort();}
}
int main(){
  const time_t jan=1768478400, jul=1784116800;
  check("Europe/London",jan,12,0);check("Europe/London",jul,13,0);
  check("Europe/Warsaw",jan,13,0);check("Europe/Warsaw",jul,14,0);
  check("Europe/Moscow",jan,15,0);check("Europe/Moscow",jul,15,0);
  check("Europe/Kaliningrad",jan,14,0);check("America/New_York",jan,7,0);check("America/New_York",jul,8,0);
  check("America/Los_Angeles",jan,4,0);check("America/Los_Angeles",jul,5,0);
  check("Asia/Kolkata",jan,17,30);check("Asia/Calcutta",jul,17,30);
  check("Asia/Kathmandu",jul,17,45);check("Asia/Katmandu",jan,17,45);
  check("Asia/Tokyo",jul,21,0);check("Australia/Sydney",jan,23,0);check("Australia/Sydney",jul,22,0);
  check("Australia/Lord_Howe",jan,23,0);check("Australia/Lord_Howe",jul,22,30);
  check("Europe/Dublin",jan,12,0);check("Europe/Dublin",jul,13,0);
  check("UTC+05:45",jan,17,45);check("UTC-03:30",jul,8,30);
  check("UTC+14:00",jan,2,0);check("UTC-12:00",jul,0,0);
  const time_t dec=1797336000, jul27=1815652800, dec27=1828872000;
  check("Africa/Casablanca",dec,12,0);check("Africa/El_Aaiun",jul27,12,0);
  check("America/Vancouver",dec,5,0);check("Canada/Pacific",jul27,5,0);
  check("America/Edmonton",dec,6,0);check("America/Inuvik",jul27,6,0);
  check("America/Winnipeg",dec,7,0);check("America/Rainy_River",jul27,7,0);
  check("America/Havana",dec,8,0);check("Cuba",jul27,8,0);check("America/Havana",dec27,7,0);
  char b[96];assert(!PepewTimezone::resolve("UTC+14:01",b,sizeof(b)));assert(!PepewTimezone::resolve("UTC-12:30",b,sizeof(b)));
  assert(!PepewTimezone::resolve("UTC+02:60",b,sizeof(b)));assert(!PepewTimezone::resolve("Europe/Londo",b,sizeof(b)));
  assert(!PepewTimezone::resolve("Etc/Unknown",b,sizeof(b)));assert(!PepewTimezone::resolve("Europe/London<script>",b,sizeof(b)));
  assert(!PepewTimezone::resolve("MSK-3",b,sizeof(b)));assert(!PepewTimezone::resolve("",b,sizeof(b)));
  assert(!PepewTimezone::resolve("Europe/London",b,2));assert(!PepewTimezone::resolve(nullptr,b,sizeof(b)));
  puts("Timezone rules, seasonal transitions, fractional offsets, aliases and rejection vectors PASS (host libc)");
}
