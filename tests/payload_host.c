/* Host test of payload/main.c (config, patch apply, Markov weather) on fake memory.
 * gcc -w -Ipayload -Ipayload/core tests/payload_host.c -o /tmp/xp_host && /tmp/xp_host   (must print FAILS: 0) */
#define HOST_TEST 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#define main xp_main
#ifndef XP_CONFIG_PATH
#define XP_CONFIG_PATH "/tmp/xp_host_config.txt"
#endif
static uint8_t *MEM; static uint64_t MBASE=0, MSIZE=0x10000000;
int proc_read(uint32_t pid, uint64_t a, uint8_t *o, uint32_t n){(void)pid; if(a<MBASE||a+n>MBASE+MSIZE) return -1; memcpy(o,MEM+(a-MBASE),n); return 0;}
int proc_write(uint32_t pid, uint64_t a, const uint8_t *d, uint32_t n){(void)pid; if(a<MBASE||a+n>MBASE+MSIZE) return -1; memcpy(MEM+(a-MBASE),d,n); return 0;}
int proc_write_rw(uint32_t p, uint64_t a, const void *d, uint32_t n){return proc_write(p,a,d,n);}
void logmsg(const char *l,const char *f,...){va_list ap;va_start(ap,f);printf("[%s] ",l);vprintf(f,ap);printf("\n");va_end(ap);}
int region_clean_or_matches(const uint8_t*a,const uint8_t*b,size_t n){(void)a;(void)b;(void)n;return 0;}
void ps5_sys_init_clock(void){} unsigned long elapsed_ms(void){return 0;} void ps5_log_open(const char*a,const char*b){(void)a;(void)b;} void ps5_sys_cleanup(void){}
void notify(const char*f,...){(void)f;} void notify_raw(const char*f,...){(void)f;}
int lock_instance(const char*a,uint16_t p,int*r){(void)a;(void)p;*r=0;return 0;}
int eboot_base(uint32_t p,uint64_t*b){(void)p;*b=0;return 0;}
#include "core/ps5_sys.h"
int list_eboot_procs(struct eboot_proc o[MAX_EBOOTS],unsigned*c){(void)o;*c=0;return 0;}
int vo_syms(uint32_t pid, uint64_t s[3]){(void)pid; s[0]=0x800001000ull; s[1]=0x800002000ull; s[2]=0x800003000ull; return 0;}
#include "../payload/main.c"
#undef main

static void set_cycle(uint32_t cyc){
  /* chain: [0xd7970b8]=arr0, cnt0 @c0, idx0 @c8; e0 = arr0+idx0*24; arr1 @e0+8; cnt1 @e0+0x10; idx1 @cc; cyc @arr1+idx1*40 */
  uint64_t arr0=0x1000000, arr1=0x1100000;
  *(uint64_t*)(MEM+0xd7970b8)=arr0; *(uint16_t*)(MEM+0xd7970c0)=4; *(uint32_t*)(MEM+0xd7970c8)=1;
  *(uint32_t*)(MEM+0xd7970cc)=2; *(uint64_t*)(MEM+arr0+24+8)=arr1; *(uint16_t*)(MEM+arr0+24+0x10)=5;
  *(uint32_t*)(MEM+arr1+2*40)=cyc;
}
#define CHECK(c,m) do{ if(c) printf("ok   %s\n",m); else {printf("FAIL %s\n",m); fails++;} }while(0)
int main(void){
  MEM=calloc(1,MSIZE); int fails=0;
  memcpy(MEM+0x151bf25, XP_WX_STOCK, 7);
  *(int32_t*)(MEM+0xd796d68)=-1; *(int32_t*)(MEM+0xd796d4c)=-1;
  set_cycle(0x12345678);
  remove(XP_CONFIG_PATH);
  config_defaults(); config_save();
  memset(g_on,0,sizeof g_on); g_markov=0;
  g_fps=0; g_res_pct=0; g_refresh_hz=60;
  CHECK(config_load()==0 && g_markov==1 && g_interval_min==10 && g_fps==60 && g_res_pct==55 && g_refresh_hz==HZ_AUTO, "config: saved defaults load back (markov on, 10 min, refresh_hz auto)");
  int on=0; for(unsigned i=0;i<XP_GROUP_COUNT;i++) on+=g_on[i];
  CHECK(on==12, "config: 12 patches on by default");
  int n=apply_all(1,0);
  CHECK(n==12, "apply: 12 patches applied on clean memory");
  int g=group_index("skip_intro_logos");
  CHECK(!memcmp(MEM+XP_GROUPS[g].lines[0].rva, XP_GROUPS[g].lines[0].data, XP_GROUPS[g].lines[0].len), "apply: skip_intro_logos bytes written at its RVA");
  CHECK(apply_all(1,0)==12, "apply: second pass reports already-applied");
  /* ViceTuner FPS patches */
  for(unsigned i=0;i<VT_N(VT_FPS);i++) memcpy(MEM+VT_FPS[i].rva, VT_FPS[i].stock, VT_FPS[i].len);
  for(unsigned i=0;i<VT_N(VT_RES);i++) memcpy(MEM+VT_RES[i].rva, VT_RES[i].stock, VT_RES[i].len);
  *(uint32_t*)(MEM+VT_G_TARGET_FRAMETIME_US)=33333;
  CHECK(g_fps==60 && g_res_pct==55 && g_refresh_hz==HZ_AUTO, "vt: defaults fps 60, res 55, refresh auto");
  { FILE *cf=fopen(XP_CONFIG_PATH,"r"); char buf[8192]={0}; fread(buf,1,sizeof buf-1,cf); fclose(cf);
    CHECK(strstr(buf,"\nrefresh_hz=auto\n")!=NULL, "config: refresh_hz=auto written"); }
  CHECK(vt_apply_all(1,0)==2, "vt: fps + res applied on stock bytes");
  CHECK(!memcmp(MEM+0x3f73e51,"\xb8\x3c\x00\x00\x00\x90",6) && !memcmp(MEM+0x40d2be1,"\xb8\x3c\x00\x00\x00\x66\x90",7), "vt: fps writers = mov eax, 60");
  uint32_t w=0,h=0; float sc=vt_scale(55,&w,&h); uint32_t bits; memcpy(&bits,&sc,4);
  CHECK(w==2112 && h==1188 && *(uint32_t*)(MEM+0x62eadc1)==bits && *(uint32_t*)(MEM+0x62e6bc6)==bits, "vt: res 55 -> 2112x1188, scale in TAA2U and PSSR");
  CHECK(*(uint32_t*)(MEM+VT_G_TARGET_FRAMETIME_US)==16666 && MEM[VT_G_REQUESTED_FRAMELOCK]==0xff && *(uint32_t*)(MEM+VT_G_MIN_FRAME_SEC)==0x39aec33eu, "vt: live frametime 16666 us + fwTimer floor");
  CHECK(vt_apply_all(1,0)==2, "vt: second pass reports already-applied");
  memcpy(MEM+0x3f73e51,"\xb8\x78\x00\x00\x00\x90",6);
  CHECK(vt_apply(1,0,"fps",VT_FPS,VT_N(VT_FPS))==0 && MEM[0x40d2be2]==0x3c, "vt: foreign bytes (ViceTuner 120) -> fps skipped");
  /* refresh_hz parsing: 120 / auto / 0 / 60 */
  { const char *in[]={"refresh_hz=120\n","refresh_hz=auto\n","refresh_hz=0\n","refresh_hz=60\n"}; uint32_t want[]={120,HZ_AUTO,60,60}; int good=1;
    for(int i=0;i<4;i++){ FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs(in[i],cf); fclose(cf); config_load(); if(g_refresh_hz!=want[i]) good=0; }
    CHECK(good, "config: refresh_hz 120 -> 120, auto -> auto, 0/60 -> off");
    config_defaults(); config_save(); }
  /* 120 Hz */
  for(unsigned i=0;i<VT_N(VT_HZ);i++) memcpy(MEM+VT_HZ[i].rva, VT_HZ[i].stock, VT_HZ[i].len);
  *(uint32_t*)(MEM+VT_G_TARGET_FRAMETIME_US)=16666; int fr=1;
  hz_boot(1,0,&fr);
  CHECK(!hz.pending && *(uint64_t*)(MEM+HZ_GOT_RVA)==0, "hz: game already running -> nothing hooked");
  *(uint32_t*)(MEM+VT_G_TARGET_FRAMETIME_US)=0; *(uint64_t*)(MEM+HZ_GOT_RVA)=0x800001000ull; MEM[VT_G_REQUESTED_FRAMELOCK]=0;
  hz_boot(1,0,&fr);
  uint8_t wc[111]; hz_build_cave(wc,HZ_CAVE_RVA);
  CHECK(hz.pending && fr==1, "hz: wrapper installed, game still frozen");
  CHECK(!memcmp(MEM+HZ_CAVE_RVA,wc,111) && *(uint64_t*)(MEM+HZ_GOT_RVA)==HZ_CAVE_RVA && *(uint64_t*)(MEM+HZ_SYM_RVA+8)==0x800002000ull, "hz: cave, symbol table and GOT slot written");
  CHECK((int32_t)(*(uint32_t*)(wc+10))+(int32_t)HZ_CAVE_RVA+14==(int32_t)HZ_SYM_RVA && (int32_t)(*(uint32_t*)(wc+0x48))+(int32_t)HZ_CAVE_RVA+0x50==(int32_t)HZ_STATUS_RVA, "hz: cave rip offsets point at symbols and status");
  CHECK(!hz_hits_xml(HZ_CAVE_RVA,111), "hz: cave does not overlap any XML patch");
  hz_tick(1,0,100);
  CHECK(hz.pending && MEM[0x44a326e]==0x3c, "hz: dividers untouched while sceVideoOutOpen has not run");
  *(uint32_t*)(MEM+HZ_STATUS_RVA)=1; hz_tick(1,0,200);
  CHECK(!hz.pending && MEM[0x44a326e]==0x78 && MEM[0x44a3288]==0x79 && MEM[0x851c81e]==0x78 && MEM[0x851c838]==0x79 && MEM[0x852228c]==0x78 && MEM[0x85222a7]==0x79 && MEM[VT_G_REQUESTED_FRAMELOCK]==0xff, "hz: 120 Hz active -> 6 dividers patched + flip-rate recalc");
  /* exclusive + weather_fix vs markov */
  g_on[group_index("sky_and_side_lighting_fix")]=1; g_on[group_index("no_dark_edges")]=1; g_on[group_index("weather_fix")]=1;
  apply_all(1,0);
  int nd=group_index("no_dark_edges"), wf=group_index("weather_fix");
  CHECK(memcmp(MEM+XP_GROUPS[nd].lines[0].rva, XP_GROUPS[nd].lines[0].data, XP_GROUPS[nd].lines[0].len)!=0, "exclusive: no_dark_edges skipped while sky fix is on");
  CHECK(memcmp(MEM+0x151bf25, XP_WX_STOCK, 7)==0 && memcmp(MEM+XP_GROUPS[wf].lines[0].rva, XP_GROUPS[wf].lines[0].data, 8)!=0, "markov: weather_fix skipped, weather hook still stock");
  g_on[nd]=0; g_on[wf]=0;
  /* markov */
  g_seed=7;
  wx_tick(1,0,1000);
  CHECK(wx.hooked==1 && !memcmp(MEM+0x151bf25, XP_WX_HOOK, 7) && !memcmp(MEM+XP_WX_CAVE_RVA, XP_WX_CAVE, sizeof XP_WX_CAVE), "markov: hook + cave installed");
  CHECK(*(uint32_t*)(MEM+XP_WX_MBOX_RVA)==0, "markov: no request before the first 30 s");
  wx_tick(1,0,31000);
  uint32_t *mb=(uint32_t*)(MEM+XP_WX_MBOX_RVA);
  CHECK(mb[0]==1 && mb[1]==WX[wx.state].set_h && mb[2]==WX[wx.state].cyc_h, "markov: after 30 s a request with the chosen cycle is posted");
  mb[0]=0; set_cycle(WX[wx.state].cyc_h);
  wx_tick(1,0,47000);
  CHECK(mb[0]==0, "markov: no new request while the game is on the target cycle");
  set_cycle(0x1); wx_tick(1,0,48000);
  CHECK(mb[0]==1 && wx.retries==2, "markov: game overrides -> re-assert (try 2)");
  mb[0]=0; wx_tick(1,0,64000); mb[0]=0; wx_tick(1,0,80000);
  CHECK(mb[0]==0 && wx.retries==3, "markov: stops after 3 tries");
  *(uint8_t*)(MEM+0xd796d50)=1; int st=wx.state; wx_tick(1,0,31000+600000+1000);
  CHECK(wx.state==st && mb[0]==0, "markov: mission weather override -> nothing changes");
  *(uint8_t*)(MEM+0xd796d50)=0; wx_tick(1,0,31000+600000+2000);
  CHECK(mb[0]==1, "markov: after the interval a new weather is requested");
  /* distribution */
  int cnt[WX_N][WX_N]={{0}}; wx.rng=12345;
  for(int i=0;i<40000;i++){int a=i%WX_N; cnt[a][wx_next(a)]++;}
  int good=1; for(int a=0;a<WX_N;a++) for(int b=0;b<WX_N;b++){ double want=WX_P[a][b]/256.0*10000, got=cnt[a][b]; if(got<want*0.9||got>want*1.1) good=0; }
  CHECK(good, "markov: transition frequencies match the table (+-10%)");
  /* vicetuner present */
  memset(&wx,0,sizeof wx); memcpy(MEM+0x151bf25,"\xe9\x46\xf6\xa4\x07\xcc\xcc",7);
  wx_tick(2,0,1000);
  CHECK(wx.hooked==-1, "markov: hook not stock (ViceTuner) -> markov off, nothing written");
  printf("FAILS: %d\n",fails); return fails;
}
