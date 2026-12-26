/* Host test of payload/main.c (config, patch apply, Markov weather) on fake memory.
 * gcc -w -Ipayload -Ipayload/core tests/payload_host.c -o /tmp/xp_host -lpthread && /tmp/xp_host   (must print FAILS: 0) */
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
#define XP_ST_GUARD_PATH "/tmp/xp_host_station.guard"
#define XP_ST_ANY_BASE 1
#define XP_GUARD_PATH "/tmp/xp_host_applying.guard"
#define XP_WS_MARK_PATH "/tmp/xp_host_water_sun.mark"
#define XP_PLDMGR_PORT 18084
#define XP_RADIO_DIR "/tmp/xp_host_radio"
#define XP_RADIO_USB "/tmp/xp_host_nousb%d"
#define XP_LOADER_PORT 18021
#define XP_RADIO_CTL_PORT 18112
#define XP_RADIO_LOCK_PORT 18118
#define XP_WEB_PORT 18095
#define XP_FOCUS_BK "/tmp/xp_host_focus_bk.txt"
#define XP_PARAM_ROOT "/tmp/xp_host_root"
#define XP_FG_MODE_DONE "/tmp/xp_host_fgmode.done"
#define XP_FG_HZ_GUARD "/tmp/xp_host_hz.trying"
#define XP_FG_DIR "/tmp/xp_host_fgdir"
#define XP_FG_XML_DIR "/tmp/xp_host_fgng"
#define XP_SAVE_HOME "/tmp/xp_host_home"
#define XP_FG_BB "/tmp/xp_host_fgng_bb.txt"
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
static uint8_t *MEM; static uint64_t MBASE=0, MSIZE=0x10000000;
/* plus a high region (heap above 4 GiB, as the game's snow tables) */
static uint8_t HI[0x10000];
#define HIB 0x100000000ull
/* the game's heap and script heap (max_focus_save) */
static uint8_t SH[0x40000], SG[0x200000];
#define SHB 0x1000000000ull
#define SGB 0xf000300000ull
static uint8_t *xp_at(uint64_t a, uint32_t n){ if(a>=MBASE&&a+n<=MBASE+MSIZE) return MEM+(a-MBASE); if(a>=HIB&&a+n<=HIB+sizeof HI) return HI+(a-HIB); if(a>=SHB&&a+n<=SHB+sizeof SH) return SH+(a-SHB); if(a>=SGB&&a+n<=SGB+sizeof SG) return SG+(a-SGB); return NULL; }
int proc_read(uint32_t pid, uint64_t a, uint8_t *o, uint32_t n){(void)pid; uint8_t *m=xp_at(a,n); if(!m) return -1; memcpy(o,m,n); return 0;}
int proc_write(uint32_t pid, uint64_t a, const uint8_t *d, uint32_t n){(void)pid; uint8_t *m=xp_at(a,n); if(!m) return -1; memcpy(m,d,n); return 0;}
int proc_write_rw(uint32_t p, uint64_t a, const void *d, uint32_t n){(void)p;(void)a;(void)d;(void)n;return -1;} /* refused on the console */
void logmsg(const char *l,const char *f,...){va_list ap;va_start(ap,f);printf("[%s] ",l);vprintf(f,ap);printf("\n");va_end(ap);}
int region_clean_or_matches(const uint8_t*a,const uint8_t*b,size_t n){(void)a;(void)b;(void)n;return 0;}
void ps5_sys_init_clock(void){} static unsigned long g_test_ms; unsigned long elapsed_ms(void){return g_test_ms++/64;} void ps5_log_open(const char*a,const char*b){(void)a;(void)b;} void ps5_sys_cleanup(void){}
void notify(const char*f,...){(void)f;} void notify_raw(const char*f,...){(void)f;}
int lock_instance(const char*a,uint16_t p,int*r){(void)a;(void)p;*r=0;return 0;}
void ps5_set_name(const char*n){(void)n;}
int eboot_base(uint32_t p,uint64_t*b){(void)p;*b=0;return 0;}
#include "core/ps5_sys.h"
#include "core/logrot.h"
int list_eboot_procs(struct eboot_proc o[MAX_EBOOTS],unsigned*c){(void)o;*c=0;return 0;}
int xp_malloc_of(uint32_t pid, uint64_t *fn){(void)pid; *fn=0x800005000ull; return 0;}
int vo_syms(uint32_t pid, uint64_t s[3]){(void)pid; s[0]=0x800001000ull; s[1]=0x800002000ull; s[2]=0x800003000ull; return 0;}
/* the game's GPU memory (water_sun.h): one mapped piece in each search range */
static uint8_t GPU[2][0x100000]; static const uint64_t GPUA[2]={0x1068400000ull,0x10a0000000ull};
static uint64_t g_space=0x1000; static int g_ptw_writes, g_space_after=-1; static uint64_t g_ptw_trail[2];
static uint8_t *gpu_at(uint64_t a,uint64_t n){ for(int i=0;i<2;i++) if(a>=GPUA[i]&&a+n<=GPUA[i]+sizeof GPU[i]) return GPU[i]+(a-GPUA[i]); return NULL; }
uint64_t ptwalk_space(uint32_t pid){(void)pid; if(g_space_after>=0&&!g_space_after--) g_space=0; return g_space;}
int ptwalk_read_in(uint64_t sp,uint64_t a,void*o,uint64_t n){ if(!g_space||sp!=g_space){printf("FAIL read through a closed game\n");exit(1);} uint8_t*m=gpu_at(a,n); if(!m) return 1; memcpy(o,m,n); return 0; }
int ptwalk_write(uint32_t pid,uint64_t a,const void*d,uint64_t n){(void)pid; uint8_t*m=gpu_at(a,n); if(!m||n!=4||!g_space) return 1; memcpy(m,d,n); g_ptw_trail[g_ptw_writes++&1]=a; return 0; }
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
static void set_hour(int h){ int32_t c[8]={3,14,6,2026,h,30,15,500}; memcpy(MEM+WX_CLOCK_RVA,c,sizeof c); }
#define U32(a) (*(uint32_t*)(MEM+(a)))
#define U64(a) (*(uint64_t*)(MEM+(a)))
#define HF(a) (*(float*)(HI+((a)-HIB)))
#define HU(a) (*(uint32_t*)(HI+((a)-HIB)))
#define H64(a) (*(uint64_t*)(HI+((a)-HIB)))
static int station_tests(void){ int fails=0;
    /* ---- the station on the radio wheel (station.h), both builds ---- */
    { config_defaults(); CHECK(g_station==1, "station: on by default"); config_save(); cfg_update("radio_station=0\n"); config_load(); CHECK(g_station==0, "station: radio_station read back"); }
    { uint8_t *pl=malloc(vi_radio_elf_len); memcpy(pl,vi_radio_elf,vi_radio_elf_len); int d=0;
      CHECK(!st_player3(pl,vi_radio_elf_len), "station: the player has the 22 known addresses"); for(size_t i=0;i<vi_radio_elf_len;i++) d+=pl[i]!=vi_radio_elf[i];
      CHECK(d>40 && d<=88 && st_player3(pl,vi_radio_elf_len), "station: only those are changed, and only once"); free(pl); }
    { g_build=2; g_station=1; g_radio=1; memset(&st,0,sizeof st); system("rm -rf /tmp/xp_host_radio"); g_attach_ms=0; unsigned long T=20000; int r=0;
      for(int q=0;q<15;q++) r|=st_tick(60,0,T+=1000); CHECK(!r && st.state==ST_OFF && !strcmp(st_text(),"nomusic"), "station: no songs: not put on the wheel");
      mkdir("/tmp/xp_host_radio",0777); FILE *mm=fopen("/tmp/xp_host_radio/s.mp3","w"); fputs("x",mm); fclose(mm);
      for(int q=0;q<11;q++) r+=st_tick(60,0,T+=1000); CHECK(r==1 && st.state==ST_WAIT, "station: songs uploaded while the game runs: goes on, player started once"); }
    for (int bb=2;bb<=3;bb++) {
      char tm[160]; 
      #define SAY(x) (snprintf(tm,sizeof tm,"station %d: %s",bb,x),tm)
      g_build=bb; int i3=bb==3; memset(&st,0,sizeof st); remove(XP_ST_GUARD_PATH); g_station=1; g_radio=1; memset(HI,0,sizeof HI);
      uint32_t pid=70+bb; unsigned long T=200000; g_attach_ms=T-20000;
      uint64_t ro=HIB+0x100, stn=HIB+0x2000, ast=HIB+0x4000, tab=HIB+0x6000; const uint32_t N=12, W=5, HID=9;
      U64(ST_RADIO)=ro; U64(ST_PED)=HIB+0x9000; HU(ro+0x840)=N; HU(ro+0x964)=W; H64(ro+8)=tab; *(uint16_t*)(HI+(ro+0x10-HIB))=4;
      for(uint32_t i=0;i<N;i++){ uint64_t s1=stn+i*0x700, a1=ast+0x3000+i*0x103+1; H64(ro+0x40+8*i)=s1; H64(s1+0x368)=a1; HU(a1+8)=0x1000+i; HU(a1+0xc)=(i+1)*100; HU(a1+0x2c)=~0u; HU(a1+1)=i<W?0:0x14; *(uint16_t*)(HI+(s1+8-HIB))=20+i; HF(s1+0x64c)=1; }
      uint64_t mst=stn+HID*0x700, mas=ast+0x3000+HID*0x103+1; HU(mas+8)=ST_HASH; HU(mas+0xc)=7; HU(mas+0x2c)=ST_FX; HU(mas+1)=0xabcd0014u; HU(mas+8)=ST_HASH;
      uint32_t fl0=HU(mas+1);
      HU(tab)=0x1000; HU(tab+0x18)=ST_HASH; H64(tab+0x20)=0x111; HU(tab+0x30)=ST_DONOR; H64(tab+0x38)=0x222;
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO); memset(MEM+ST_RS,0,0x100);
      uint8_t og[4][8]; for(int h=0;h<4;h++){ st_hook_bytes(0,&ST_HOOKS[h],0,og[h]); memcpy(MEM+ST_HOOKS[h].at[i3],og[h],8); }
      #define ORIG() (!memcmp(MEM+ST_HOOKS[0].at[i3],og[0],8)&&!memcmp(MEM+ST_HOOKS[1].at[i3],og[1],8)&&!memcmp(MEM+ST_HOOKS[2].at[i3],og[2],7)&&!memcmp(MEM+ST_HOOKS[3].at[i3],og[3],8))
      #define RUN(n) do{ for(int q=0;q<(n);q++) st_tick(pid,0,T+=1000); }while(0)
      RUN(9); CHECK(ORIG() && HU(mas+1)==fl0 && !strcmp(st_text(),"waiting"), SAY("nothing written while the list is not known to be stable"));
      U64(ST_PED)=0; RUN(15); CHECK(ORIG(), SAY("nothing without a player character")); U64(ST_PED)=HIB+0x9000;
      RUN(12); CHECK(st.state==ST_ON && st.cave==ST_PLACE && st.in==15 && !strcmp(st_text(),"ready") && !access(XP_ST_GUARD_PATH,F_OK), SAY("on, all four places, crash guard armed"));
      CHECK(U64(ST_HOOKS[0].at[i3])==ST_PLACE+ST_AT_GEN && U64(ST_HOOKS[1].at[i3])==ST_PLACE+ST_AT_STAY && MEM[ST_HOOKS[3].at[i3]]==0xe9 && ST_HOOKS[3].at[i3]+5+*(int32_t*)(MEM+ST_HOOKS[3].at[i3]+1)==ST_PLACE+ST_AT_NAME && MEM[ST_HOOKS[2].at[i3]+7]==0, SAY("the places lead to our code"));
      CHECK((HU(mas+1)&0x3c)==0 && (HU(mas+1)&~0x3cu)==(fl0&~0x3cu) && HU(mas+0xc)==1500 && HU(mas+0x2c)==~0u && H64(tab+0x20)==0x222 && HI[ro+0x978-HIB]==1, SAY("station last on the wheel, stereo, with an icon"));
      CHECK(U64(ST_RS)==0x800005000ull && U32(ST_RS+0x2c)==ST_MAGIC && U64(ST_RS+0x78)==mst, SAY("state for the player written"));
      RUN(1); CHECK(U32(ST_RS+0x18)==20+HID, SAY("sound id set")); HF(mst+0x64c)=0; *(uint16_t*)(HI+(mst+8-HIB))=77; RUN(1); CHECK(HF(mst+0x64c)==1 && U32(ST_RS+0x18)==77, SAY("kept playable, new sound id followed"));
      HU(mas+1)|=0x10; HI[ro+0x978-HIB]=0; RUN(1); CHECK(!(HU(mas+1)&0x3c) && HI[ro+0x978-HIB]==1, SAY("hidden by the game: back on the wheel"));
      RUN(61); CHECK(access(XP_ST_GUARD_PATH,F_OK), SAY("guard gone after 60 s")); U32(ST_RS+0x48)=5; RUN(1); CHECK(st.heard && !strcmp(st_text(),"playing") && !access(XP_ST_GUARD_PATH,F_OK), SAY("first song: guard again")); RUN(61); CHECK(access(XP_ST_GUARD_PATH,F_OK), SAY("and gone again"));
      /* the game builds its list again, our station elsewhere in it */
      H64(ro+0x40+8*HID)=stn; RUN(1); CHECK(st.state==ST_WAIT && U32(ST_RS+0x18)==0xffff && U64(ST_RS+0x78)==0, SAY("station gone from the list: nothing points at it")); H64(ro+0x40+8*HID)=mst;
      RUN(12); CHECK(st.state==ST_ON && st.fl==fl0 && st.ord==7, SAY("set up again, the first values kept"));
      g_station=0; int ag=st_tick(pid,0,T+=1000); CHECK(ag==1 && ORIG() && HU(mas+1)==fl0 && HU(mas+0xc)==7 && HU(mas+0x2c)==ST_FX && H64(tab+0x20)==0x111 && U32(ST_RS+0x18)==0xffff && U64(ST_RS+0x78)==0, SAY("turned off: everything is back, player restarted"));
      g_station=1; RUN(13); CHECK(st.state==ST_ON && st.cave==ST_PLACE, SAY("on again in the same game, same place"));
      /* ELF closed hard: a new copy takes over */
      memset(&st,0,sizeof st); remove(XP_ST_GUARD_PATH); RUN(13); CHECK(st.state==ST_ON && st.cave==ST_PLACE && st.in==15, SAY("a new copy of the ELF takes the place over")); g_station=0; RUN(1); CHECK(ORIG() && (HU(mas+1)&0x30)==0x10, SAY("and can still take it out, station hidden"));
      /* other mods */
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO); memset(MEM+ST_PLACE+0x20,0x90,0x40); MEM[ST_HOOKS[3].at[i3]]=0xe9; MEM[ST_PAD_LO+0x100]=1; memset(&st,0,sizeof st); g_station=1; RUN(13);
      CHECK(st.state==ST_ON && st.cave!=ST_PLACE && st.in==7 && st.cave>=ST_PAD_LO && st.cave+ST_CODE_LEN<=ST_PAD_HI && MEM[ST_PAD_LO+0x100]==1 && MEM[ST_PLACE+0x20]==0x90, SAY("place and name taken by another mod: another place, without the name")); 
      g_station=0; RUN(1); memcpy(MEM+ST_HOOKS[3].at[i3],og[3],8); remove(XP_ST_GUARD_PATH);
      MEM[ST_HOOKS[0].at[i3]]^=0x55; memset(&st,0,sizeof st); g_station=1; int r1=0; for(int q=0;q<13;q++) r1|=st_tick(pid,0,T+=1000); CHECK(r1==1 && st.state==ST_FAIL && !st_wanted() && !st.in && access(XP_ST_GUARD_PATH,F_OK) && MEM[ST_HOOKS[1].at[i3]]==og[1][0], SAY("the wave player is another mod's: nothing written, usual player")); memcpy(MEM+ST_HOOKS[0].at[i3],og[0],8);
      memset(MEM+ST_PAD_LO,0x90,ST_PAD_HI-ST_PAD_LO); memset(&st,0,sizeof st); RUN(13); CHECK(st.state==ST_FAIL && ORIG(), SAY("no free place: nothing written"));
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO); HU(mas+8)=1; memset(&st,0,sizeof st); RUN(120); CHECK(st.state==ST_WAIT && ORIG(), SAY("not in the list yet after 2 min (long loading): still waiting")); HU(mas+8)=ST_HASH; RUN(12); CHECK(st.state==ST_ON, SAY("the list got complete: on")); g_station=0; RUN(1); g_station=1; HU(mas+8)=1; memset(&st,0,sizeof st); RUN(320); CHECK(st.state==ST_FAIL && ORIG(), SAY("no such station: given up after 5 min")); HU(mas+8)=ST_HASH;
      { FILE *gf=fopen(XP_ST_GUARD_PATH,"w"); fclose(gf); memset(&st,0,sizeof st); RUN(20); CHECK(g_station==0 && ORIG() && access(XP_ST_GUARD_PATH,F_OK), SAY("game died last time: station turned off")); config_load(); CHECK(g_station==0, SAY("also in config.txt")); }
      g_build=0; g_station=1; memset(&st,0,sizeof st); RUN(20); CHECK(ORIG(), SAY("unknown build: nothing")); g_station=0;
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO);
    }
    g_build=2; memset(&st,0,sizeof st);
    { mkdir("/tmp/xp_host_radio",0777); g_station=1; g_radio_mode=0; rd_write_txt(); char r3[512]={0}; FILE *f3=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(r3,1,sizeof r3-1,f3); fclose(f3);
      CHECK(strstr(r3,"mode=always\n"), "station: the player always plays, the game decides where it is heard");
      FILE *tf2=fopen(XP_RADIO_TV,"w"); fputs("VIREE VI: x\n",tf2); fclose(tf2); FILE *mf2=fopen("/tmp/xp_host_radio/a.mp3","w"); fputs("x",mf2); fclose(mf2);
      rd_start("test"); CHECK(access(XP_RADIO_TV,F_OK) && !rdo.own_tv, "station: our tv.txt is taken away before the player starts"); g_station=0; rdo.t0=0; remove("/data/viree_vi/vi-radio.elf"); }
    return fails; }
#undef U32
#undef U64
#undef HF
#undef HU
#undef H64
int main(void){
  MEM=calloc(1,MSIZE); int fails=0;
  memcpy(MEM+0x151bf25, XP_WX_STOCK, 7);
  *(int32_t*)(MEM+0xd796d68)=-1; *(int32_t*)(MEM+0xd796d4c)=-1;
  set_cycle(0x12345678);
  remove(XP_CONFIG_PATH);
  config_defaults(); config_save();
  memset(g_on,0,sizeof g_on); g_markov=1; g_stuck=0;
  g_refresh_hz=60;
  CHECK(config_load()==0 && g_markov==0 && g_stuck==1 && g_rain==1 && g_interval_min==10 && g_refresh_hz==HZ_AUTO, "config: saved defaults load back (Leonida's weather and rain fix on, markov off, 10 min, refresh_hz auto)");
  int on=0; for(unsigned i=0;i<XP_GROUP_COUNT;i++) on+=g_on[i];
  CHECK(on==12, "config: 12 patches on by default");
  int n=apply_all(1,0);
  CHECK(n==12, "apply: 12 patches applied on clean memory"); CHECK(g_close_wrote==1, "close fix: written by us is noted"); g_close_wrote=0;
  int g=group_index("skip_intro_logos");
  CHECK(!memcmp(MEM+XP_GROUPS[g].lines[0].rva, XP_GROUPS[g].lines[0].data, XP_GROUPS[g].lines[0].len), "apply: skip_intro_logos bytes written at its RVA");
  CHECK(apply_all(1,0)==12, "apply: second pass reports already-applied"); CHECK(g_close_wrote==0, "close fix: already in (FGNG) is no late write");
  { FILE *cf=fopen(XP_CONFIG_PATH,"r"); char buf[8192]={0}; fread(buf,1,sizeof buf-1,cf); fclose(cf);
    CHECK(strstr(buf,"\nrefresh_hz=auto\n")!=NULL, "config: refresh_hz=auto written"); }
  { int fw=group_index("full_weather_fix_181_days"); char b[8192]={0};
    CHECK(group_index("weather_fix")<0 && group_index("weather_fix_classic")<0, "weather: VI-Patch's two fixes are gone");
    FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("weather_markov=1\nweather_fix=1\nweather_fix_classic=0\nfull_weather_fix_181_days=0\nweather_lock=off\n",cf); fclose(cf); config_load();
    CHECK(g_stuck && !g_markov && !g_on[fw], "config: from before Leonida's weather fix -> it is on, markov off, Pouya's as it was");
    cf=fopen(XP_CONFIG_PATH,"r"); fread(b,1,sizeof b-1,cf); fclose(cf); CHECK(!strstr(b,"\nweather_fix") && strstr(b,"\nleonida_weather_fix=1\n") && strstr(b,"\nweather_markov=0\n"), "config: written again without the old keys");
    g_markov=1; g_stuck=0; config_save(); g_markov=0; config_load(); CHECK(g_markov && !g_stuck, "config: markov=1 and leonida_weather_fix=0 set after that are kept");
    config_defaults(); config_save(); }
  { FILE *cf=fopen(XP_CONFIG_PATH,"a"); fputs("fps=60\nres_pct=55\nmax_stats=1\n",cf); fclose(cf); config_load();
    cf=fopen(XP_CONFIG_PATH,"r"); char buf[8192]={0}; fread(buf,1,sizeof buf-1,cf); fclose(cf);
    CHECK(!strstr(buf,"fps=") && !strstr(buf,"res_pct") && !strstr(buf,"max_stats") && strstr(buf,"\nrefresh_hz=auto\n"), "config: old fps / res_pct / max_stats lines are taken out of the file"); }
  /* the data folder's old name -> the new one */
  { system("rm -rf /tmp/xp_mv_old /tmp/xp_mv_new; mkdir /tmp/xp_mv_old; cd /tmp/xp_mv_old; echo keep > config.txt; echo log > xmlpatch.log; echo prev > xmlpatch-prev.log");
    CHECK(xp_move_old_data("/tmp/xp_mv_old","/tmp/xp_mv_new","/xmlpatch.log","/viree_vi.log")==1 && access("/tmp/xp_mv_old",F_OK) && !access("/tmp/xp_mv_new/config.txt",F_OK)
      && !access("/tmp/xp_mv_new/viree_vi.log",F_OK) && !access("/tmp/xp_mv_new/viree_vi-prev.log",F_OK), "rename: settings and logs move to the new folder");
    system("mkdir /tmp/xp_mv_old; echo other > /tmp/xp_mv_old/config.txt");
    CHECK(xp_move_old_data("/tmp/xp_mv_old","/tmp/xp_mv_new","/xmlpatch.log","/viree_vi.log")==0 && !system("grep -q keep /tmp/xp_mv_new/config.txt"), "rename: an existing new folder is never touched");
    system("rm -rf /tmp/xp_mv_old /tmp/xp_mv_new"); }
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
  /* exclusive; Pouya's weather fix goes in beside markov */
  g_on[group_index("sky_and_side_lighting_fix")]=1; g_on[group_index("no_dark_edges")]=1; g_on[group_index("full_weather_fix_181_days")]=1;
  apply_all(1,0);
  int nd=group_index("no_dark_edges"), fwf=group_index("full_weather_fix_181_days");
  CHECK(memcmp(MEM+XP_GROUPS[nd].lines[0].rva, XP_GROUPS[nd].lines[0].data, XP_GROUPS[nd].lines[0].len)!=0, "exclusive: no_dark_edges skipped while sky fix is on");
  CHECK(memcmp(MEM+0x151bf25, XP_WX_STOCK, 7)==0 && !memcmp(MEM+XP_GROUPS[fwf].lines[0].rva, XP_GROUPS[fwf].lines[0].data, XP_GROUPS[fwf].lines[0].len), "markov: full weather fix goes in beside it, weather hook still stock");
  g_on[nd]=0; g_on[fwf]=0;
  /* markov */
  g_markov=1; g_seed=7; set_hour(0);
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
  *(uint8_t*)(MEM+0xd796d50)=0;
  { unsigned long t=31000+600000+2000; int st0=wx.state;
    for(int h=1;h<=47;h++){ set_hour(h%24); t+=2000; mb[0]=0; wx_tick(1,0,t); }
    CHECK(wx.hours==47 && wx.state==st0, "markov: weather held for 47 game hours (game clock)");
    set_hour(0); t+=2000; wx_tick(1,0,t); t+=16000; mb[0]=0; set_cycle(0x1); wx_tick(1,0,t);
    CHECK(mb[0]==1 && wx.hours==0, "markov: after 48 game hours a new weather is requested"); }
  /* clock guard: an hour that stands still for 10 minutes -> real time counts, a moving hour takes over again */
  { memset(&wx,0,sizeof wx); unsigned long t=5000000; set_hour(5); wx_tick(1,0,t);
    for(int i=0;i<9;i++){ t+=60000; wx_tick(1,0,t); }
    CHECK(wx.clk==0 && wx.hours==0, "clock: still for 9 minutes -> nothing counted");
    t+=60000; wx_tick(1,0,t); CHECK(wx.clk==2 && wx.hours==1, "clock: still for 10 minutes -> fallback on");
    for(int i=0;i<10;i++){ t+=60000; wx_tick(1,0,t); } CHECK(wx.hours==6, "clock: fallback counts one hour per 2 minutes");
    set_hour(6); t+=60000; wx_tick(1,0,t); t+=60000; wx_tick(1,0,t);
    CHECK(wx.clk==1 && wx.hours==7, "clock: hour moves again -> back to the game clock");
    set_hour(99); for(int i=0;i<2;i++){ t+=60000; wx_tick(1,0,t); } CHECK(wx.hours==8, "clock: bad value -> real time counts at once");
    set_hour(7); *(int32_t*)(MEM+WX_CLOCK_RVA+12)=0; for(int i=0;i<2;i++){ t+=60000; wx_tick(1,0,t); } CHECK(wx.hours==9 && wx.last_hour==6, "clock: an hour without a valid date is not trusted");
    memset(&wx,0,sizeof wx); }
  /* distribution */
  int cnt[WX_N][WX_N]={{0}}; wx.rng=12345;
  for(int i=0;i<40000;i++){int a=i%WX_N; cnt[a][wx_next(a)]++;}
  int good=1; for(int a=0;a<WX_N;a++) for(int b=0;b<WX_N;b++){ double want=WX_P[a][b]/256.0*10000, got=cnt[a][b]; if(got<want*0.9||got>want*1.1) good=0; }
  CHECK(good, "markov: transition frequencies match the table (+-10%)");
  /* vicetuner present */
  memset(&wx,0,sizeof wx); memcpy(MEM+0x151bf25,"\xe9\x46\xf6\xa4\x07\xcc\xcc",7);
  wx_tick(2,0,1000);
  CHECK(wx.hooked==-1, "markov: hook not stock (ViceTuner) -> markov off, nothing written");
  /* ---- Real Snow ---- */
  #define F32(a) (*(float*)(MEM+(a)))
  #define U32(a) (*(uint32_t*)(MEM+(a)))
  #define U64(a) (*(uint64_t*)(MEM+(a)))
  #define HF(a) (*(float*)(HI+((a)-HIB)))
  { uint64_t tbl=0x0f000000, r=0x0f100000, gt=0x0f100100, t2=0x0f200000, sm=0x0f300000, pp=0x0f300800, tex=0x0f400000, wt=0x0f500000;
    uint64_t q=HIB+0x1000, capa=HIB+0x100+272+24;
    F32(SN_COVER)=-0.01f; *(int32_t*)(MEM+SN_PIDX)=-1; F32(SN_INT)=0; F32(SN_AC)=0;
    U32(SN_PCNT)=2; U64(SN_PTBL)=tbl;
    U32(tbl)=SN_H_ALT; MEM[tbl+4]=1; U32(tbl+0x240)=SN_H_SNOW; MEM[tbl+0x244]=1;
    U64(tbl+0x240+0x60)=r; *(uint16_t*)(MEM+tbl+0x240+0x68)=1; F32(r+16)=5.0f; F32(r+20)=6.0f;
    U64(tbl+0x240+0x1f0)=gt; *(uint16_t*)(MEM+tbl+0x240+0x1f8)=1; F32(gt+16)=1.0f;
    U64(SN_PTBL2)=t2; U64(t2+24)=HIB+0x100; HF(capa)=1.0f; HF(capa+4)=0.77f;
    U64(SN_MGR)=sm; MEM[sm+0x31f]=0; MEM[sm+0x320]=0; U32(sm+0x220)=1; MEM[sm+0x810]=0; U64(sm+0x840)=1; U64(sm+0x240)=1;
    U64(sm+0x2b0)=pp; U64(pp+0x18)=q; U64(SN_TEXSRC)=tex; U64(SN_TEXSLOT)=0;
    uint8_t g0[0x68]; for(int i=0;i<0x68;i++) g0[i]=(uint8_t)(i*7+1);
    { float f=482.0f; memcpy(g0+12,&f,4); f=0.45f; memcpy(g0+0x18,&f,4); f=1.0f; memcpy(g0+0x4c,&f,4); }
    memcpy(MEM+SN_GTPL,g0,0x68); memcpy(HI+(q-HIB),g0,0x68);
    U32(SN_WCNT)=4; U64(SN_WTBL)=wt; U64(SN_WOBJ)=0;
    *(int32_t*)(MEM+SN_WCUR0)=1; *(int32_t*)(MEM+SN_WCUR1)=-1; *(int32_t*)(MEM+SN_WCUR2)=2;
    for(int i=0;i<4;i++){ U32(wt+i*56+4)=0x1000+i; U32(wt+i*56+20)=0x2000+i; U64(wt+i*56+40)=0x0f600000+i*0x400; }
    sn_tick(1,0,1,2,0);
    CHECK(F32(SN_COVER)==1.0f && *(int32_t*)(MEM+SN_PIDX)==1 && F32(SN_INT)==28.0f && F32(SN_AC)==1.0f, "snow: snowfall on (cover 1.0, snow type, intensity 28)");
    CHECK(F32(r+16)==0.55f && F32(r+20)==1.05f && F32(gt+16)==0.2f && HF(capa)==0.25f, "snow: particle tuning level 2");
    { float c1; uint32_t b=0x3eaaaaabu; memcpy(&c1,&b,4); CHECK(HF(capa+4)==c1, "snow: cap pair (0.25, 0.3333)"); }
    float want18=1.0f; uint64_t mark=0x3f7d70a400000000ull;
    CHECK(sn.ground==3 && U32(sm+0x220)==2 && MEM[sm+0x810]==1 && U64(SN_TEXSLOT)==tex && !memcmp(HI+(q-HIB)+4,&mark,8) && !memcmp(HI+(q-HIB)+0x38,&mark,8) && !memcmp(HI+(q-HIB)+0x18,&want18,4), "snow: ground stages 1-3 (mode 2, texture, cover table)");
    CHECK(U32(wt+56+4)==SN_FX1 && U32(wt+56+20)==SN_FX2 && U32(wt+2*56+4)==SN_FX1 && U32(wt+4)==0x1000 && F32(0x0f600400+296)==0.4f && F32(0x0f600400+300)==0.9f && F32(0x0f600800+296)==0.4f, "snow: weather types 1 and 2 get snow FX and pair (0.4, 0.9)");
    sn_tick(1,0,1,3,0);
    CHECK(F32(SN_INT)==40.0f && F32(r+16)==1.1f && F32(0x0f600400+296)==0.6f, "snow: level 3 -> intensity 40, rate 1.1, pair 0.6");
    sn_tick(1,0,0,3,0);
    CHECK(F32(SN_COVER)==-0.01f && *(int32_t*)(MEM+SN_PIDX)==-1 && F32(SN_INT)==0.0f && F32(SN_AC)==0.0f, "snow off: snowfall values back");
    CHECK(F32(r+16)==5.0f && F32(r+20)==6.0f && F32(gt+16)==1.0f && HF(capa)==1.0f && HF(capa+4)==0.77f, "snow off: tuning back");
    CHECK(!memcmp(HI+(q-HIB),g0,0x68) && U64(SN_TEXSLOT)==0 && U32(sm+0x220)==1 && MEM[sm+0x810]==0, "snow off: ground back");
    CHECK(U32(wt+56+4)==0x1001 && U32(wt+56+20)==0x2001 && U32(wt+2*56+4)==0x1002 && F32(0x0f600400+296)==0.0f && F32(0x0f600800+300)==0.0f, "snow off: weather types back");
    /* 26 types as in the game: flakes that are seen and do not bounce, cover re-checks, fuller look */
    { uint64_t t=0x0f700000, rb=HIB+0x4000, R=rb+9*0x110, H=rb+4*0x110;
      static uint8_t e0[26*0x240], r0[26*0x110], look0[0x68];
      memset(&sn,0,sizeof sn);
      U32(SN_PCNT)=26; U64(SN_PTBL)=t;
      for(uint32_t i=0;i<26*0x240;i++) MEM[t+i]=(uint8_t)(i*13+i/0x240);
      for(int i=0;i<26;i++){ U32(t+i*0x240)=0x7000+i; MEM[t+i*0x240+4]=1; }
      U32(t+9*0x240)=SN_H_SNOW; U32(t+4*0x240)=SN_H_HAIL;
      U64(t+9*0x240+0x60)=r; *(uint16_t*)(MEM+t+9*0x240+0x68)=1; F32(r+16)=5.0f; F32(r+20)=6.0f;
      U64(t+9*0x240+0x1f0)=gt; *(uint16_t*)(MEM+t+9*0x240+0x1f8)=1; F32(gt+16)=1.0f;
      U64(t2+24)=rb; U32(t2+8)=26; U32(t2+12)=0x110;
      for(uint32_t i=0;i<26*0x110;i++) HI[rb-HIB+i]=(uint8_t)(i*7+i/0x110);
      *(uint32_t*)(HI+(H-HIB)+0xe4)=0x18; HF(H+0xfc)=0.15f; HF(H+0x100)=0.3f; HF(H+0x104)=0.36f; HF(R+24)=1.0f; HF(R+28)=0.5f;
      { float *l=(float*)look0; for(int i=0;i<26;i++) l[i]=1.0f; l[6]=0.45f; l[3]=482.0f; l[10]=1.168f; l[23]=1.168f; l[12]=l[25]=0.7f; }
      memcpy(MEM+SN_GTPL,look0,0x68); memcpy(HI+(q-HIB),look0,0x68);
      U32(sm+0x218)=0; F32(sm+0x3f0)=5.0f;
      memcpy(e0,MEM+t,sizeof e0); memcpy(r0,HI+(rb-HIB),sizeof r0);
      for(int i=0;i<5;i++) sn_tick(1,0,1,3,0);
      CHECK(!memcmp(MEM+t+9*0x240+8,e0+4*0x240+8,0x30) && U32(t+9*0x240+0x224)==*(uint32_t*)(e0+4*0x240+0x224) && U32(t+9*0x240)==SN_H_SNOW && U64(t+9*0x240+0x60)==r &&
            !memcmp(MEM+t,e0,9*0x240) && !memcmp(MEM+t+10*0x240,e0+10*0x240,16*0x240), "snow: flakes borrow the hail's pictures, only in the snow type's entry");
      CHECK(*(uint32_t*)(HI+(R-HIB)+0xe4)==8 && *(uint32_t*)(HI+(R-HIB))==0xffffffffu && !memcmp(HI+(R-HIB)+0x24,r0+9*0x110+0x24,4) && !memcmp(HI+(R-HIB)+0x40,r0+9*0x110+0x40,4) &&
            !memcmp(HI+(R-HIB)+0x98,r0+4*0x110+0x98,0x4c) && HF(R+24)!=1.0f && !memcmp(HI+(rb-HIB),r0,9*0x110) && !memcmp(HI+(R-HIB)+0x110,r0+10*0x110,16*0x110),
            "snow: flakes do not bounce, own depth and life kept, hail itself untouched");
      { float l[26]; memcpy(l,HI+(q-HIB),0x68); CHECK(l[5]==-0.25f && l[6]>2.66f && l[10]>5.3f && l[12]==0.075f && l[19]==1.0f && l[23]==4.0f && l[25]==0.075f && l[1]==0.0f && l[3]==482.0f, "snow: fuller ground cover"); }
      CHECK(sn.rechecks==2 && F32(sm+0x3f0)==200.0f && !sn.built, "snow: cover not built -> asked for again each second");
      U32(sm+0x218)=1; for(int i=0;i<4;i++) sn_tick(1,0,1,3,0);
      CHECK(sn.built && sn.rechecks==2, "snow: cover built -> no more re-checks");
      sn_tick(1,0,0,3,0);
      CHECK(!memcmp(MEM+t,e0,sizeof e0) && !memcmp(HI+(rb-HIB),r0,sizeof r0) && !memcmp(HI+(q-HIB),look0,0x68), "snow off: flakes, settings and cover back to the byte");
      /* the game made its buffers anew while snow was on: nothing old is written over them */
      sn_tick(1,0,1,3,0); memset(HI+(q-HIB),0x5a,0x68); U64(SN_MGR)=sm+0x1000; U64(sm+0x1000+0x840)=0; U32(sm+0x1000+0x220)=0;
      sn_tick(1,0,1,3,0); sn_tick(1,0,0,3,0);
      CHECK(HI[q-HIB]==0x5a && U32(sm+0x1000+0x220)==0 && sn.ground==0, "snow off: a new SnowManager and look are left alone");
      U64(SN_MGR)=sm;
      /* hail that is not the known one */
      HF(H+0xfc)=0.5f; memset(&sn,0,sizeof sn); sn_tick(1,0,1,3,0);
      CHECK(!memcmp(MEM+t+9*0x240+8,e0+9*0x240+8,0x30) && *(uint32_t*)(HI+(R-HIB))==*(uint32_t*)(r0+9*0x110) && !sn.fl_rec, "snow: hail not as known -> flakes untouched");
      sn_tick(1,0,0,3,0); }
    /* read failure -> nothing written */
    memset(&sn,0,sizeof sn); U64(SN_PTBL)=0x7f0000000000ull; U64(SN_MGR)=0; U64(SN_WTBL)=0; F32(SN_COVER)=-0.01f;
    sn_tick(2,0,1,2,0);
    CHECK(*(int32_t*)(MEM+SN_PIDX)==-1 && sn.ground==0, "snow: game not loaded (bad pointers) -> no type/ground written");
    sn_tick(2,0,0,2,0);
    /* stale override from an earlier run */
    memset(&sn,0,sizeof sn); F32(SN_COVER)=1.0f; F32(SN_INT)=28.0f; *(int32_t*)(MEM+SN_PIDX)=1;
    sn_tick(3,0,0,2,0);
    CHECK(F32(SN_COVER)==-0.01f && F32(SN_INT)==0.0f && *(int32_t*)(MEM+SN_PIDX)==-1, "snow: stale snow from an earlier run cleared when off");
    *(int32_t*)(MEM+SN_WCUR2)=-1; }
  /* config keys */
  { FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("weather_snow=0\nsnow_intensity=9\n",cf); fclose(cf); config_load();
    CHECK(g_snow==0 && g_snow_lv==2, "config: weather_snow=0 read, bad snow_intensity -> 2");
    config_defaults(); CHECK(g_snow==1 && g_snow_lv==3, "config: snow on, level 3 by default"); config_save(); }
  { FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("rain_fix=0\nwater_sun_fix=1\n",cf); fclose(cf); config_load();
    CHECK(!g_rain && g_water, "config: rain_fix / water_sun_fix read"); config_defaults(); CHECK(g_rain && !g_water, "config: rain fix on, water sun fix off by default"); config_save(); }
  /* rain fix, both builds */
  for (int b=2;b<=3;b++) { g_build=b; memset(&rf,0,sizeof rf); memset(&sn,0,sizeof sn); g_snow_live=0; unsigned long T=1000;
    uint64_t tt=0x0fd00000, cc=0x0fd01000, nn=0x0fd02000, dd=0x0fd03000, oo=0x0fd04000, vv=0x0fd05000; memset(MEM+tt,0,0x6000);
#define U32(a) (*(uint32_t*)(MEM+(a)))
#define U64(a) (*(uint64_t*)(MEM+(a)))
#define CL(i) U64(tt+(i)*0x38+0x28)
    U32(RF_BLK)=6; U32(RF_BLK+4)=3; U64(RF_TYPES)=tt; U64(RF_RECS)=cc;
    U32(cc)=RF_OVERCAST_CLOUD; U32(cc+0x170)=RF_RAIN_CLOUD; U32(cc+0x2e0)=0x6c98f28e;
    uint32_t tm[6]={0,100,100,101,0,555}; uint64_t tc[6]={cc,cc+0x170,cc+0x2e0,cc+0x2e0,cc+0x2e0,cc+0x2e0};
    for(int i=0;i<6;i++){ U32(tt+i*0x38)=11+i; U32(tt+i*0x38+12)=tm[i]; CL(i)=tc[i]; }
    U32(RF_REMAP)=2; *(uint64_t*)(MEM+RF_REMAP+4)=nn; U32(nn)=RF_OVERCAST_NAME; U32(nn+4)=11; U32(nn+8)=RF_RAIN_NAME; U32(nn+12)=12;
    U64(RF_DICT)=dd; U32(RF_DICT+8)=2; U32(RF_MOD_N)=1; U32(RF_MOD_MAP)=101; U32(RF_MOD_MAP+4)=102;
    for(int i=0;i<2;i++){ U32(dd+i*16)=100+i*2; U64(dd+i*16+8)=oo+i*256; U32(oo+i*256+4)=1; U64(oo+i*256+8)=vv+i*256;
      U32(vv+i*256)= b==3?500:504; *(float*)(MEM+vv+i*256+4)= i?0.4f:1.0f; }
    rain_tick(4,0,1,T); rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x2e0 && !rf.on, "rain: the other build's rain variable: nothing written");
    U32(vv)=U32(vv+256)=RF_RAIN_VAR; U32(cc+0x170)=RF_OVERCAST_CLOUD; rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x2e0, "rain: RAIN with the wrong clouds: nothing written");
    U32(cc+0x170)=RF_RAIN_CLOUD; g_snow_live=1; *(int32_t*)(MEM+SN_WCUR0)=2; *(int32_t*)(MEM+SN_WCUR1)=0; *(int32_t*)(MEM+SN_WCUR2)=-1;
    rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x2e0 && CL(3)==cc, "rain: under snow the type in use waits, the others are changed");
    g_snow_live=0; rain_tick(4,0,1,T+=16000);
    CHECK(rf.on && CL(2)==cc+0x170 && CL(3)==cc && CL(4)==cc+0x2e0 && CL(5)==cc+0x2e0 && CL(0)==cc, "rain: heavy -> RAIN clouds, light -> OVERCAST, dry / unknown untouched");
    CL(2)=cc+0x2e0; rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x170 && rf.nundo==2, "rain: written again after a save load");
    sn.pid=4; sn.vs[0].ent=tt+3*0x38; sn.vs[0].has_p40=1; sn.vs[0].p40=cc; CL(3)=0x1234;
    rain_tick(4,0,0,T+=5000); CHECK(CL(2)==cc+0x2e0 && CL(3)==0x1234 && sn.vs[0].p40==cc+0x2e0 && !rf.on, "rain: off puts back, also what snow saved");
    memset(MEM+tt,0,0x6000); U32(RF_BLK)=U32(RF_BLK+4)=0; U64(RF_TYPES)=U64(RF_RECS)=0; *(int32_t*)(MEM+SN_WCUR0)=*(int32_t*)(MEM+SN_WCUR1)=0; memset(&sn,0,sizeof sn); memset(&rf,0,sizeof rf);
    rain_tick(4,0,1,T+=5000); rain_tick(4,0,1,T+=5000); CHECK(!rf.on, "rain: no tables: waits"); memset(&rf,0,sizeof rf); }
  /* max_focus_save: Focus in the story script's records, both builds */
  for(int fb=2;fb<=3;fb++){ int kb=g_build; g_build=fb; unsigned long t=1000; uint64_t q; uint32_t u; int on=1; static uint8_t keep[0x200000]; remove(XP_FOCUS_BK); remove(XP_FOCUS_BK ".old"); memset(&fs_bk,0,sizeof fs_bk);
    #define P64(m,o,v) do{ q=(v); memcpy((m)+(o),&q,8);}while(0)
    #define P32(m,o,v) do{ u=(v); memcpy((m)+(o),&u,4);}while(0)
    #define REC(o,ch,a,b,c) do{ P64(SG,o,0x080012345678ull); P32(SG,(o)+8,ch); P32(SG,(o)+0x1c,a); P32(SG,(o)+0x20,55); P32(SG,(o)+0x28,b); P32(SG,(o)+0x2c,56); P32(SG,(o)+0x34,c); P32(SG,(o)+0x38,57); P32(SG,(o)+0x3c,2); \
      for(int k=0;k<6;k++) P64(SG,(o)+0x48+k*8,SGB+0x5000+k*0x18); }while(0)
    #define LV(o) (*(uint32_t*)(SG+(o)+0x34))
    #define RUN(ms) do{ unsigned long e=t+(ms); for(;t<e;t+=200) focus_tick(9,0,on,t);}while(0)
    #define NEWGAME() memset(&fs,0,sizeof fs)
    #define LU 0xfff0
    #define JA 0x106ab0
    memset(SH,0,sizeof SH); memset(SG,0,sizeof SG); NEWGAME(); RUN(70000); CHECK(fs.said==1, "focus save: story not loaded -> waits");
    P32(MEM,FS_CAP_RVA,8); P64(MEM,FS_CAP_RVA+8,SHB+0x100); P32(SH,0x100+3*16,77); P64(SH,0x100+3*16+8,SHB+0x1000);
    P32(SH,0x1000+0x2b8,FS_STORY); P64(SH,0x1000+0x2c0,SHB+0x2000); P64(SH,0x2000+0x40,SGB+0x5000); P64(SH,0x2000+50160,SGB+0x100000+0x88);
    REC(LU,0x072b3ff4u,0,1,0); REC(JA,0xd058819fu,2,0,1); P32(SG,0x20008,0x072b3ff4u); /* the hash alone is no record */
    memcpy(keep,SG,sizeof SG); on=0; RUN(60000); CHECK(!memcmp(keep,SG,sizeof SG), "focus save: off: nothing written");
    on=1; RUN(90000); int d=0; for(unsigned i=0;i<sizeof SG;i++) if(SG[i]!=keep[i]&&!((i>=LU+0x34&&i<LU+0x40)||(i>=JA+0x34&&i<JA+0x40))) d++;
    CHECK(LV(LU)==3 && LV(JA)==3 && !d && fs.top[0] && fs.top[1], "focus save: both 4/4 (a record across a chunk edge too), Strength, Cardio and the rest untouched");
    on=0; RUN(90000); CHECK(!memcmp(keep,SG,sizeof SG), "focus save: off while playing -> every byte as before");
    on=1; RUN(90000); on=0; RUN(90000); CHECK(!memcmp(keep,SG,sizeof SG), "focus save: on and off a second time -> as before again");
    on=1; RUN(90000); P32(SG,LU+0x34,1); RUN(90000); CHECK(LV(LU)==3 && fs_bk.lv[0][0]==1, "focus save: another save loaded -> raised, the higher own level kept");
    P32(SG,LU+0x34,0); RUN(90000); CHECK(LV(LU)==3 && fs_bk.lv[0][0]==1, "focus save: a lower one does not replace it");
    on=0; NEWGAME(); memset(&fs_bk,0,sizeof fs_bk); RUN(150000); CHECK(LV(LU)==1 && LV(JA)==1 && *(uint32_t*)(SG+JA+0x38)==57 && *(uint32_t*)(SG+JA+0x3c)==2, "focus save: off at a later game start -> own levels from the file");
    P32(SG,JA+0x34,3); RUN(90000); CHECK(LV(JA)==3, "focus save: a level earned after the undo is left alone");
    NEWGAME(); RUN(150000); CHECK(LV(JA)==1, "focus save: closed without saving -> undone again at the next start");
    NEWGAME(); RUN(480000); { FILE *bf=fopen(XP_FOCUS_BK,"r"); CHECK(!bf && !fs_bk.have[0] && !fs_bk.have[1], "focus save: save has own levels -> undo finished"); if(bf) fclose(bf); }
    P32(SG,JA+0x34,3); NEWGAME(); RUN(150000); CHECK(LV(JA)==3, "focus save: 4/4 earned by playing later is never lowered");
    /* a save that is still loading, and the guard */
    memcpy(SG,keep,sizeof SG); remove(XP_FOCUS_BK); memset(&fs_bk,0,sizeof fs_bk); on=1; NEWGAME(); RUN(62000);
    for(int k=0;k<8;k++){ P32(SG,LU+0x20,100+k); P32(SG,JA+0x20,200+k); RUN(15000); }
    CHECK(LV(LU)==0 && LV(JA)==1 && !fs.wrote, "focus save: record still changing (a save loads) -> nothing written");
    RUN(90000); CHECK(LV(LU)==3 && LV(JA)==3, "focus save: calm for 30 s -> written");
    { uint32_t was[9], v[3]={0,0,0}; fs_record(9,fs.at[0],0,was); P32(SG,LU+0x2c,99); CHECK(fs_put(9,0,was,v,t)==1 && LV(LU)==3, "focus save: changed between look and write -> not written"); }
    fs.wrote=t; focus_gone(9,t+61000); CHECK(!fs_hold, "focus save: game closed a minute later -> no guard");
    focus_gone(9,t+5000); CHECK(fs_hold==1, "focus save: game gone right after a write -> guard");
    P32(SG,LU+0x34,1); NEWGAME(); RUN(200000); CHECK(LV(LU)==1, "focus save: guard: next start untouched");
    on=0; RUN(400); on=1; RUN(200000); CHECK(!fs_hold && LV(LU)==3, "focus save: switched off and on -> tries again");
    memcpy(SG,keep,sizeof SG); remove(XP_FOCUS_BK); memset(&fs_bk,0,sizeof fs_bk);
    memcpy(SG,keep,sizeof SG); mkdir(XP_FOCUS_BK ".tmp",0755); on=1; NEWGAME(); RUN(150000); CHECK(!memcmp(keep,SG,sizeof SG) && fs.stop, "focus save: own level cannot be kept -> nothing changed"); rmdir(XP_FOCUS_BK ".tmp");
    memset(&fs_bk,0,sizeof fs_bk); REC(0x30000,0x072b3ff4u,0,0,0); NEWGAME(); RUN(150000); CHECK(LV(LU)==0 && LV(0x30000)==0 && LV(JA)==3, "focus save: two records for one character -> that one is not written");
    REC(LU,0x072b3ff4u,9,0,0); REC(JA,0xd058819fu,0,0,0); P32(SG,0x30000+8,1); memcpy(keep,SG,sizeof SG); NEWGAME(); RUN(150000); CHECK(!memcmp(keep,SG,0x30000), "focus save: a record that does not fit is not written");
    P32(MEM,FS_CAP_RVA,0); P64(MEM,FS_CAP_RVA+8,0); remove(XP_FOCUS_BK); remove(XP_FOCUS_BK ".old"); memset(&fs_bk,0,sizeof fs_bk); NEWGAME(); g_build=kb; }
  g_focus=1; config_save(); g_focus=0; CHECK(config_load()==0 && g_focus==1, "config: max_focus_save saved and read"); config_defaults(); CHECK(!g_focus, "config: max_focus_save off by default"); config_save();
  /* Leonida's weather fix, both builds; the tables at odd addresses, as the game packs some of its own */
  for (int b=2;b<=3;b++) { g_build=b; memset(&wf,0,sizeof wf); unsigned long T=1000; char SV[]=XP_SAVE_HOME "/1/savedata_prospero/PPSA38500/sdimg_SAVEDATASARC0";
    static uint8_t keepw[0x800]; memcpy(keepw,MEM+WX_TCNT_RVA,0x800); uint8_t keepf[16]; memcpy(keepf,MEM+WF_FLAGS,16); uint8_t keepc[32]; memcpy(keepc,MEM+WF_CLOCK,32);
    uint64_t ss=0x0fd00001, cy=0x0fd01003, fl=0x0fd02005; memset(MEM+0x0fd00000,0,0x6000);
#define I32(a) (*(int32_t*)(MEM+(a)))
#define CLK(d,h,m) ({ int32_t c_[8]={1,d,5,2026,h,m,0,0}; memcpy(MEM+WF_CLOCK,c_,32); })
#define SAVE(t) ({ system("mkdir -p " XP_SAVE_HOME "/1/savedata_prospero/PPSA38500"); FILE*f_=fopen(SV,"w"); fclose(f_); struct timeval tv_[2]={{t,0},{t,0}}; utimes(SV,tv_); })
#define TK() stuck_tick(5,0,1,T+=3000)
    U32(WF_TYPES)=100; I32(WF_TARGET)=I32(WF_PINNED)=-1; I32(WF_HOLD)=0; I32(WF_DAYOFS)=0; U32(WF_DAYOFS+4)=0; *(uint16_t*)(MEM+WF_SETS-8)=50; U64(WF_SETS)=ss; *(uint16_t*)(MEM+WF_SETS+8)=4;
    U32(WF_ACTIVE)=0; U32(WF_ACTIVE+4)=0;
    uint32_t sn_[4]={0x3eac282a,0x6a4fdbc9,0x91f6d955,0x6c51f409}, cn_[4][2]={{1,0xd74c17e3},{0x011cfbc6,0x6f9d6d8a},{0xe402eeea,2},{0xb0f34e0c,3}};
    for(int i=0;i<4;i++){ U32(ss+i*24)=sn_[i]; U64(ss+i*24+8)=cy+i*80; *(uint16_t*)(MEM+ss+i*24+16)=2; for(int j=0;j<2;j++){ U32(cy+i*80+j*40)=cn_[i][j]; U64(cy+i*80+j*40+8)=0x20000; *(uint16_t*)(MEM+cy+i*80+j*40+16)=30; } }
    U32(WF_FLAGS)=16; U64(WF_FLAGS+8)=fl; U32(fl+(0x01612dbb&15)*12)=0x01612dbb; { uint32_t q=0x35c1167e&15; while(U32(fl+q*12)) q=(q+1)&15; U32(fl+q*12)=0x35c1167e; }
    SAVE(1000);
    CLK(1,10,0); stuck_tick(5,0,0,T); CHECK(!wf.on && U32(WF_ACTIVE)==0, "stuck: off: nothing");
    TK(); CHECK(wf.on && wf.s.prev.step==2 && wf.s.prev.want.set==1 && wf.s.prev.want.cycle==1, "stuck: furthest story flag -> spring, second half");
    TK(); CHECK(U32(WF_ACTIVE)==0, "stuck: the clock stands still: waits");
    CLK(1,10,2); TK(); CHECK(U32(WF_ACTIVE)==1 && U32(WF_ACTIVE+4)==1, "stuck: season set after a game minute");
    U32(WF_ACTIVE)=2; U32(WF_ACTIVE+4)=0; CLK(1,10,4); TK(); CLK(1,10,8); TK(); CHECK(U32(WF_ACTIVE)==2, "stuck: a season the game chose later is left alone");
    I32(WF_PINNED)=7; CLK(1,10,10); TK(); CLK(1,10,22); TK(); CHECK(I32(WF_PINNED)==7, "stuck: locked weather without a save is kept (a mission)");
    SAVE(2000); CLK(1,10,24); TK(); CHECK(I32(WF_PINNED)==7, "stuck: right after the save not yet");
    I32(WF_TARGET)=3; CLK(1,10,26); TK(); I32(WF_TARGET)=-1; CLK(1,10,38); TK(); CHECK(I32(WF_PINNED)==7, "stuck: a script changing the weather starts the wait again");
    CLK(1,10,40); TK(); SAVE(3000); CLK(1,10,42); TK(); CLK(1,10,53); TK(); CHECK(I32(WF_PINNED)==-1, "stuck: 10 game minutes after a save the lock is let go");
    I32(WF_PINNED)=9; for(int m=0;m<=25*60;m+=10){ CLK(2+m/1440,(m/60)%24,m%60); TK(); if(m==23*60) CHECK(I32(WF_PINNED)==9, "stuck: 23 game hours: kept"); }
    CHECK(I32(WF_PINNED)==-1, "stuck: let go after a whole game day");
    struct wf_clock now_; CLK(4,1,0); memcpy(&now_,MEM+WF_CLOCK,32); I32(WF_HOLD)=(int32_t)wf_seconds(&now_)+60; TK(); TK(); CHECK(I32(WF_HOLD)!=0, "stuck: timed weather runs its time");
    CLK(4,1,2); TK(); CLK(4,1,4); TK(); CHECK(I32(WF_HOLD)==0, "stuck: timed weather that is over is cleared");
    I32(WF_PINNED)=100; TK(); CHECK(!wf.on && I32(WF_PINNED)==100, "stuck: a value outside the weather table: nothing written"); I32(WF_PINNED)=-1;
    U32(ss)=0x777; U32(WF_ACTIVE)=0; TK(); CLK(4,1,9); TK(); CLK(4,1,12); TK(); CHECK(!wf.on && U32(WF_ACTIVE)==0, "stuck: unknown season table: nothing written");
    memset(MEM+0x0fd00000,0,0x6000); memcpy(MEM+WX_TCNT_RVA,keepw,0x800); memcpy(MEM+WF_FLAGS,keepf,16); memcpy(MEM+WF_CLOCK,keepc,32); memset(&wf,0,sizeof wf); system("rm -rf " XP_SAVE_HOME); }
  g_build=2;
  /* water sun fix */
  { static const uint64_t at[4]={0x1068400010ull,0x1068440000ull-12,0x1068480040ull,0x10a0050000ull}; unsigned long T=0;
#define PLANT(k,a) memcpy(gpu_at(a,32),WS_DEF[k].sig,32)
#define WRUN(ms) for(unsigned long e_=T+(ms);T<e_;T+=200) ws_tick(4,T)
#define WON() ({int n_=0; for(int k=0;k<4;k++) n_+=ws_form(k,gpu_at(at[k]+16,8))==1; n_;})
    remove(XP_WS_MARK_PATH); memset(&ws,0,sizeof ws); g_water=0;
    for(int k=0;k<3;k++) PLANT(k,at[k]);
    WRUN(60000); CHECK(!g_ptw_writes && !ws.tries, "water: off: not even a search");
    g_water=1; WRUN(60000); CHECK(!g_ptw_writes && ws.tries && !ws.done, "water: three of four shaders: nothing written");
    PLANT(3,at[3]); while(!ws.done && T<900000){ ws_tick(4,T); T+=200; }
    CHECK(ws.done && WON()==4 && g_ptw_writes==8 && g_ptw_trail[0]==g_ptw_trail[1]+4, "water: all four patched, second half first");
    { FILE*f=fopen(XP_WS_MARK_PATH,"r"); unsigned p=0; int a=0; if(f){fscanf(f,"%u %d",&p,&a);fclose(f);} CHECK(p==4&&a==1,"water: guard armed"); }
    WRUN(61000); { FILE*f=fopen(XP_WS_MARK_PATH,"r"); unsigned p=0; int a=1; if(f){fscanf(f,"%u %d",&p,&a);fclose(f);} CHECK(p==4&&a==0,"water: guard cleared after 60 s"); }
    memcpy(gpu_at(at[2]+16,8),WS_DEF[2].sig+16,8); WRUN(16000); CHECK(WON()==4,"water: a shader the game loaded again is patched again");
    g_water=0; ws_tick(4,T); CHECK(!WON() && !memcmp(gpu_at(at[1],32),WS_DEF[1].sig,32) && g_ptw_trail[1]==g_ptw_trail[0]+4,"water: off puts the game's bytes back at once, first half first");
    for(int i=0;i<20000&&ws.mark;i++){ ws_tick(4,T); T+=200; } CHECK(!ws.mark && access(XP_WS_MARK_PATH,F_OK),"water: off: done after a clean search");
    g_water=1; while(!ws.done){ ws_tick(4,T); T+=200; } memset(&ws,0,sizeof ws); g_water=0;
    ws_tick(4,T); T+=31000; for(int i=0;i<40000&&ws.mark;i++){ ws_tick(4,T); T+=200; } CHECK(!WON() && !ws.mark,"water: ELF restarted with the fix off: cleaned up");
    g_water=1; while(!ws.done){ ws_tick(4,T); T+=200; } config_save();
    ws_tick(5,T); CHECK(!g_water,"water: game died within 60 s -> water_sun_fix=0"); config_load(); CHECK(!g_water,"water: saved in config");
    for(int n=0;n<200;n+=n<30?1:17){ memset(&ws,0,sizeof ws); remove(XP_WS_MARK_PATH); for(int k=0;k<4;k++) PLANT(k,at[k]); g_space=0x1000; g_space_after=-1; g_water=1; T=0; ws_tick(4,T); T=31000; g_space_after=n;
      for(int i=0;i<3000&&g_space&&!ws.done;i++){ ws_tick(4,T); T+=200; } }
    CHECK(1,"water: game closing at any point: nothing read after it");
    g_space=0x1000; g_space_after=-1; remove(XP_WS_MARK_PATH); memset(&ws,0,sizeof ws); memset(GPU,0,sizeof GPU); config_defaults(); config_save(); }
  /* crash guard: armed when snow goes on, checked at attach */
  { remove(XP_GUARD_PATH); g_snow=1; guard_check(); FILE *gf=fopen(XP_GUARD_PATH,"r");
    CHECK(!gf && !g_guard_armed && g_snow==1, "guard: nothing armed at attach (game closed before snow is no crash)"); if(gf) fclose(gf);
    guard_arm(1000); gf=fopen(XP_GUARD_PATH,"r"); CHECK(gf && g_guard_armed, "guard: armed when snow goes on"); if(gf) fclose(gf);
    guard_tick(1000+59999); gf=fopen(XP_GUARD_PATH,"r"); CHECK(gf!=NULL, "guard: still there before 60 s"); if(gf) fclose(gf);
    guard_check();
    CHECK(g_snow==0 && !g_guard_armed, "guard: game died within 60 s of snow on -> snow off");
    config_load(); CHECK(g_snow==0, "guard: weather_snow=0 saved in config");
    g_snow=1; guard_arm(5000); guard_tick(65000); gf=fopen(XP_GUARD_PATH,"r");
    CHECK(!gf && g_snow==1, "guard: cleared after 60 s healthy uptime"); if(gf) fclose(gf);
    remove(XP_GUARD_PATH); config_defaults(); config_save(); }
  /* markov waits while snow is on */
  { memset(&wx,0,sizeof wx); memcpy(MEM+0x151bf25, XP_WX_STOCK, 7); g_markov=1; g_snow_live=1;
    wx_tick(5,0,1000); CHECK(wx.pid==0 && !memcmp(MEM+0x151bf25, XP_WX_STOCK, 7), "markov: paused while snow is on (nothing written)");
    g_snow_live=0; wx_tick(5,0,1000); CHECK(wx.pid==5, "markov: runs again when snow is off"); }
  /* weather_lock */
  { FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("weather_lock=storm\n",cf); fclose(cf); config_load();
    CHECK(g_wx_lock==WXP_THUNDERSTORM+1, "config: weather_lock=storm read (= thunderstorm)");
    memset(&wx,0,sizeof wx); memcpy(MEM+XP_WX_HOOK_RVA, XP_WX_HOOK, sizeof XP_WX_HOOK); memcpy(MEM+XP_WX_CAVE_RVA, XP_WX_CAVE, sizeof XP_WX_CAVE); g_snow_live=0; g_markov=1;
    *(uint8_t*)(MEM+0xd796d50)=0; *(int32_t*)(MEM+0xd796d68)=-1; *(int32_t*)(MEM+0xd796d4c)=-1; set_cycle(0x1);
    wx_tick(7,0,1000); wx_tick(7,0,32000);
    uint32_t *mb=(uint32_t*)(MEM+XP_WX_MBOX_RVA);
    CHECK(wx.cur==WXP_THUNDERSTORM && mb[1]==WX[WX_STORM].set_h, "weather_lock: Storm requested (mailbox fallback)");
    mb[0]=0; wx_tick(7,0,32000+600000+1000);
    CHECK(wx.cur==WXP_THUNDERSTORM, "weather_lock: still Storm after the interval");
    config_defaults(); config_save(); g_wx_lock=0; }
  /* direct method: weather-type table found -> hold {idx, idx, 0.0} and clear overrides */
  { CHECK(wx_lock_parse(" hurricane\r\n")==12 && wx_lock_parse("thunder")==10 && wx_lock_parse("dark_overcast")==4 &&
          wx_lock_parse("overcast")==3 && wx_lock_parse("Fog")==6 && wx_lock_parse("bogus")==0 && !strcmp(wx_lock_name(12),"hurricane"),
          "weather_lock: all 13 names parsed exactly");
    uint64_t t=0x0fe00000; memset(MEM+t,0,20*56);
    for(int i=0;i<WXP_N;i++) *(uint32_t*)(MEM+t+(uint64_t)(i+3)*56)=WXP[i].hash;   /* types 3..15 */
    *(uint32_t*)(MEM+0xd796a00)=20; *(uint64_t*)(MEM+0xd796a38)=t;
    *(int32_t*)(MEM+0xd796d68)=7; *(int32_t*)(MEM+0xd796d30)=2; *(int32_t*)(MEM+0xd796d4c)=5; *(int32_t*)(MEM+0xd796f98)=1;
    *(uint8_t*)(MEM+0xd796d50)=0; memset(MEM+0xd796d10,0,12);
    memcpy(MEM+XP_WX_HOOK_RVA, XP_WX_STOCK, 7); memset(MEM+XP_WX_CAVE_RVA,0,sizeof XP_WX_CAVE);
    memset(&wx,0,sizeof wx); g_markov=1; g_wx_lock=12; g_snow_live=0;
    wx_tick(9,0,1000);
    CHECK(wx.res==1 && wx.tidx[11]==14 && !memcmp(MEM+XP_WX_HOOK_RVA, XP_WX_STOCK, 7), "direct: table resolved, no mailbox hook");
    CHECK(*(int32_t*)(MEM+0xd796d10)==0, "direct: nothing set before the first 30 s");
    wx_tick(9,0,32000);
    int32_t *c=(int32_t*)(MEM+0xd796d10); float *ff=(float*)(MEM+0xd796d70);
    CHECK(c[0]==14 && c[1]==14 && *(float*)(MEM+0xd796d18)==0.0f, "direct: hurricane held as {14, 14, 0.0}");
    CHECK(*(int32_t*)(MEM+0xd796d68)==-1 && *(int32_t*)(MEM+0xd796d6c)==-1 && ff[0]==0.0f && ff[1]==45.0f &&
          *(int32_t*)(MEM+0xd796d30)==-1 && *(int32_t*)(MEM+0xd796d4c)==-1 && *(int32_t*)(MEM+0xd796f98)==-1 &&
          MEM[0xd796d50]==1, "direct: forced/script/transition weather cleared, override flag 1");
    c[0]=3; c[1]=4; wx_tick(9,0,33000);
    CHECK(c[0]==14 && c[1]==14 && wx.fights==1, "direct: game changes it back -> set again next second");
    g_wx_lock=0; wx.cur=WXP_FOG; wx_tick(9,0,34000);
    CHECK(c[0]==8 && c[1]==8, "direct: Markov Fog -> type 8");
    *(uint32_t*)(MEM+0xd796a00)=0; *(uint64_t*)(MEM+0xd796a38)=0; memset(&wx,0,sizeof wx); }
  /* ---- auto update through Payload Manager (fake manager on port 18084) ---- */
  { const char *js="{\"ok\":true,\"installed\": true,\"slots\":[{\"latest_version\":\"v1.0.5\",\"update_available\" : true,\"updatable\":true}]}";
    char v[32]; pm_str(js,"latest_version",v,sizeof v);
    CHECK(pm_true(js,"installed") && pm_true(js,"update_available") && !pm_true(js,"stale") && !strcmp(v,"v1.0.5"), "update: JSON fields parsed (spaces allowed)");
    CHECK(!pm_true("{\"update_available\":false}","update_available"), "update: false is false");
    CHECK(pm_self_update()==0, "update: no Payload Manager -> nothing happens");
    int ls=socket(AF_INET,SOCK_STREAM,0), one=1; setsockopt(ls,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    struct sockaddr_in sa={0}; sa.sin_family=AF_INET; sa.sin_port=htons(18084); sa.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    bind(ls,(struct sockaddr*)&sa,sizeof sa); listen(ls,8);
    pid_t ch=fork();
    if(ch==0){ /* fake Payload Manager: info, status, update, launch; checks the header */
      for(int i=0;i<4;i++){ int c=accept(ls,0,0); char rq[1024]={0}; read(c,rq,sizeof rq-1); const char *body;
        if(!strstr(rq,"X-PLDMGR-Request: 1")) body="{\"ok\":false,\"error\":\"forbidden\"}";
        else if(!strncmp(rq,"GET /api/v1/info ",17)) body="{\"ok\":true,\"version\":\"0.6.5\",\"api\":1,\"enabled\":true}";
        else if(!strncmp(rq,"GET /api/v1/status?id=viree-vi ",31)) body=js;
        else if(!strncmp(rq,"POST /api/v1/update?id=viree-vi ",32)) body="{\"ok\":true,\"updated\":true,\"previous_version\":\"v1.0.4\",\"version\":\"v1.0.5\"}";
        else if(!strncmp(rq,"POST /api/v1/launch?id=viree-vi ",32)) body="{\"ok\":true,\"version\":\"v1.0.5\"}";
        else body="{\"ok\":false,\"error\":\"not_found\"}";
        char out[2048]; int n=snprintf(out,sizeof out,"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s",strlen(body),body);
        write(c,out,n); close(c); }
      _exit(0); }
    close(ls);
    CHECK(pm_self_update()==1, "update: info -> status -> update -> launch, new copy started");
    waitpid(ch,0,0); }
  /* ---- radio + web UI ---- */
  { config_defaults(); config_save(); g_radio_mode=1; g_radio_vol=40; config_save(); config_load();
    CHECK(g_radio==1 && g_radio_vol==40 && g_radio_mode==1 && g_web==1, "config: custom_radio / radio_volume / radio_mode / web_ui saved and read");
    config_defaults(); config_save();
    CHECK(cfg_update("weather_lock=hurricane\nradio_volume=55\nbogus=1\nfps=45\nsnow_intensity=;2\n")==3, "web: config keys changed (unknown key ignored)");
    config_load(); CHECK(g_wx_lock==12 && g_radio_vol==55 && g_snow_lv==2, "web: changed config reads back (value sanitized)");
    CHECK(cfg_update("weather_lock=hurricane\n")==0, "web: same value = nothing changed");
    char v[64]; web_q("x=1&folder=Jul%20s%C3%A5nger&name=a+b.mp3","folder",v,sizeof v);
    CHECK(!strcmp(v,"Jul s\xc3\xa5nger"), "web: query value URL-decoded");
    CHECK(web_file_ok("a b.mp3") && web_file_ok("cover.jpg") && !web_file_ok("../x.mp3") && !web_file_ok("a/b.mp3") &&
          !web_file_ok("x.txt") && !web_file_ok(".x.mp3"), "web: only plain music / cover names");
    system("rm -rf /tmp/xp_host_radio");
    CHECK(rd_start("test")==-1, "radio: no music -> not started");
    mkdir("/tmp/xp_host_radio",0777); mkdir("/tmp/xp_host_radio/Jul",0777);
    FILE *mf=fopen("/tmp/xp_host_radio/Jul/a.mp3","w"); fputs("x",mf); fclose(mf);
    CHECK(rd_music()==1, "radio: song in a subfolder counted");
    int ls=socket(AF_INET,SOCK_STREAM,0), one=1; setsockopt(ls,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    struct sockaddr_in sa={0}; sa.sin_family=AF_INET; sa.sin_port=htons(18021); sa.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    bind(ls,(struct sockaddr*)&sa,sizeof sa); listen(ls,2);
    pid_t ch=fork();
    if(ch==0){ int c=accept(ls,0,0); static char b[1<<20]; long t=0; ssize_t r;
      while((r=read(c,b,sizeof b))>0) t+=r;
      FILE *o=fopen("/tmp/xp_host_loader.txt","w"); fprintf(o,"%ld %d",t,b[1]=='E'); fclose(o); _exit(0); }
    close(ls);
    g_radio_vol=70; g_radio_mode=0; g_station=0; /* the usual way, not as a station */
    CHECK(rd_start("test")==0, "radio: player sent to the loader");
    waitpid(ch,0,0);
    long got=0; int elf=0; FILE *lf=fopen("/tmp/xp_host_loader.txt","r"); fscanf(lf,"%ld %d",&got,&elf); fclose(lf);
    CHECK(got==(long)vi_radio_elf_len && got==559144, "radio: the whole vi-radio.elf (559144 bytes) reached the loader");
    char rt[512]={0}; FILE *tf=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(rt,1,sizeof rt-1,tf); fclose(tf);
    CHECK(strstr(rt,"mode=car\n") && strstr(rt,"volume=70\n") && strstr(rt,"autostart=1\n") && strstr(rt,"shuffle=1\n"), "radio: radio.txt written (car, 70, autostart, shuffle)");
    CHECK(!access(XP_RADIO_TV,F_OK) && rdo.own_tv && rdo.t0, "radio: tv.txt there while the player starts (speaker service, not VI-Patch's code in the game)");
    { FILE *lf=fopen("/tmp/xp_host_radio/radio.log","w"); for(int i=0;i<20;i++) fprintf(lf,"line %d\n",i); fclose(lf);
      unsigned long t=rdo.t0; uint32_t sp=rdo.pid; rdo.started=1; radio_tick(sp,0,t+29000); CHECK(!access(XP_RADIO_TV,F_OK), "radio: tv.txt kept for 30 s");
      radio_tick(sp,0,t+30000); CHECK(access(XP_RADIO_TV,F_OK) && !rdo.t0 && !rdo.own_tv, "radio: then radio.log shown and our tv.txt removed");
      FILE *uf=fopen(XP_RADIO_TV,"w"); fclose(uf); rdo.t0=1; rd_report(); CHECK(!access(XP_RADIO_TV,F_OK), "radio: the user's own tv.txt is kept"); remove(XP_RADIO_TV); rdo.t0=0; rdo.started=0;
      int gb=g_build; g_build=3; rd_write_txt(); char r3[512]={0}; FILE *f3=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(r3,1,sizeof r3-1,f3); fclose(f3); g_build=gb;
      CHECK(strstr(r3,"mode=always\n") && !strstr(r3,"mode=car"), "radio: newer build plays everywhere (no vehicle detection in the player)"); rd_write_txt(); }
    /* web server */
    g_running=1; CHECK(web_start()==0, "web: server started");
    #define HTTP(req, out) do{ int c=socket(AF_INET,SOCK_STREAM,0); struct sockaddr_in w={0}; w.sin_family=AF_INET; w.sin_port=htons(18095); \
      w.sin_addr.s_addr=htonl(INADDR_LOOPBACK); connect(c,(struct sockaddr*)&w,sizeof w); write(c,req,strlen(req)); \
      int k=0,r; while((r=read(c,out+k,sizeof(out)-1-k))>0) k+=r; out[k]=0; close(c);}while(0)
    static char out[300000];
    HTTP("GET / HTTP/1.1\r\nHost: x\r\n\r\n", out);
    CHECK(strstr(out,"200 OK") && strstr(out,"<!DOCTYPE html>") && strstr(out,"Custom radio"), "web: page served");
    HTTP("GET /icon-180.png HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"image/png") && strstr(out,"\r\n\r\n\x89PNG"), "web: home screen icon served");
    HTTP("GET /manifest.json HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"\"display\":\"standalone\""), "web: manifest served");
    HTTP("GET /api/status HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"\"songs\":1") && strstr(out,"\"radio_on\":1"), "web: status JSON");
    { char v[16]; const char *pp="/tmp/xp_host_root/user/appmeta/PPSA38500/param.json", *pm="/tmp/xp_host_root/mnt/sandbox/PPSA38500_001/app0/sce_sys/param.json";
      #define PJ(path,ver) do{ FILE *f=fopen(path,"w"); fprintf(f,"{\n \"masterVersion\": \"01.00\",\n \"contentVersion\" : \"%s\",\n \"titleId\": \"PPSA38500\"}",ver); fclose(f);}while(0)
      system("rm -rf /tmp/xp_host_root; mkdir -p /tmp/xp_host_root/user/appmeta/PPSA38500 /tmp/xp_host_root/mnt/sandbox/PPSA38500_001/app0/sce_sys");
      xp_game_version(2,v); CHECK(!v[0], "game version: no param.json -> empty");
      PJ(pp,"01.002.001"); xp_game_version(2,v); CHECK(!strcmp(v,"01.002.001"), "game version: read in full");
      xp_game_version(3,v); CHECK(!v[0], "game version: file of another build is not shown");
      PJ(pm,"01.003.001"); xp_game_version(3,v); CHECK(!strcmp(v,"01.003.001"), "game version: the mounted game's file");
      xp_game_version(2,v); CHECK(!strcmp(v,"01.002.001"), "game version: the file that fits the build wins");
      PJ(pm,"01.2\",\"x"); xp_game_version(0,v); CHECK(!strcmp(v,"01.002.001"), "game version: bad text skipped");
      strcpy(g_game_ver,"01.002.001"); }
    { int kb=g_build; uint32_t kp=g_st_pid; char want[64];
      for(int v=0;v<=3;v++){ if(v==1) continue; g_build=v; g_st_pid=77; HTTP("GET /api/status HTTP/1.1\r\n\r\n", out);
        snprintf(want,sizeof want,"\"game\":1,\"build\":%d,\"game_version\":\"01.0",v); CHECK(strstr(out,want), v==3?"web: status shows build 3":v==2?"web: status shows build 2":"web: status shows an unknown build"); }
      g_st_pid=0; HTTP("GET /api/status HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"\"game\":0,\"build\":0,"), "web: no game -> no build");
      g_build=kb; g_st_pid=kp; }
    /* what became of each patch */
    { int kb=g_build,kh=g_refresh_hz,km=g_markov,kp3=g_pro_auto; uint32_t kp=g_st_pid; uint8_t kon[XP_GROUP_COUNT]; struct patch_state kps[XP_GROUP_COUNT]; const char *kw=g_hz_why;
      memcpy(kon,g_on,sizeof kon); memcpy(kps,g_ps,sizeof kps); memset(g_on,0,sizeof g_on); g_markov=1; g_pro_auto=0; g_refresh_hz=HZ_AUTO;
      #define PST(w) ({ config_save(); HTTP("GET /api/patches HTTP/1.1\r\n\r\n", out); strstr(out,w)!=NULL; })
      int si=group_index("skip_intro_logos"), nd=group_index("no_dark_edges"), sk=group_index("sky_and_side_lighting_fix"), as=-1;
      for(uint32_t i=0;i<XP_GROUP_COUNT;i++) if(strstr(XP_GROUPS[i].key,"autosave")) as=i;
      g_on[si]=g_on[nd]=g_on[sk]=1; g_st_pid=0;
      CHECK(PST("\"leonida_weather_fix\":[\"skip\",\"conflict\",\"weather_markov\"]"), "status: Leonida's weather fix rests beside markov"); uint32_t kl=g_wx_lock; g_wx_lock=1; g_markov=0; CHECK(PST("\"leonida_weather_fix\":[\"skip\",\"conflict\",\"weather_lock\"]"), "status: and beside a locked weather"); g_wx_lock=0; CHECK(PST("\"leonida_weather_fix\":[\"wait\",\"\",\"\"]"), "status: and waits for the game without them"); g_markov=1; g_wx_lock=kl;
      CHECK(PST("\"skip_intro_logos\":[\"wait\",\"\",\"\"]") && PST("\"first_person\":[\"off\"") && PST("\"refresh_hz\":[\"wait\""), "status: no game -> waiting / off");
      CHECK(PST("\"no_dark_edges\":[\"skip\",\"conflict\",\"sky_and_side_lighting_fix\"]"), "status: conflicts named before the game starts");
      uint32_t hr=0; for(uint32_t l=0;l<XP_GROUPS[as].count;l++) if(XP_GROUPS[as].lines[l].rva>=XP_CAVE_LO&&XP_GROUPS[as].lines[l].rva<XP_CAVE_HI) hr=XP_GROUPS[as].lines[l].rva;
      uint8_t ks[64]; memcpy(ks,MEM+hr,64); memset(MEM+hr,0x5a,64); g_on[as]=1; g_build=2; apply_all(1,0); g_st_pid=77; g_hz_why="tv"; memcpy(MEM+hr,ks,64);
      CHECK(PST("\"skip_intro_logos\":[\"on\"") && PST("autosave") && PST(":[\"skip\",\"busy\",\"\"]") && PST("\"refresh_hz\":[\"skip\",\"tv\""), "status: applied, skipped (place in use), no 120 Hz on the TV");
      HTTP("POST /api/config HTTP/1.1\r\nContent-Length: 35\r\n\r\nskip_intro_logos=0\nno_vignette=1\n\n\n", out);
      #undef PST
      #define PST(w) ({ HTTP("GET /api/patches HTTP/1.1\r\n\r\n", out); strstr(out,w)!=NULL; })
      CHECK(g_on[si] && PST("\"skip_intro_logos\":[\"stays\"") && PST("\"no_vignette\":[\"restart\""), "status: changed after the start -> restart the game");
      g_build=0; CHECK(PST("\"no_vignette\":[\"skip\",\"build\"") && PST("\"refresh_hz\":[\"skip\",\"build\""), "status: unknown game version");
      { const char *b=strstr(out,"\r\n\r\n")+4; size_t L=strlen(b); int d=0; for(size_t i=0;i<L;i++) d+=b[i]=='{'?1:b[i]=='}'?-1:0; CHECK(d==0 && b[L-1]=='}' && !strstr(b,",}"), "status: whole JSON"); }
      memcpy(g_on,kon,sizeof kon); memcpy(g_ps,kps,sizeof kps); g_build=kb; g_refresh_hz=kh; g_markov=km; g_pro_auto=kp3; g_st_pid=kp; g_hz_why=kw; config_save(); }
    HTTP("POST /api/upload?folder=Jul&name=b%20c.mp3 HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello", out);
    struct stat st; CHECK(strstr(out,"200 OK") && !stat("/tmp/xp_host_radio/Jul/b c.mp3",&st) && st.st_size==5, "web: song uploaded into the folder");
    HTTP("POST /api/upload?folder=Jul&name=..%2Fx.mp3 HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello", out);
    CHECK(strstr(out,"400"), "web: path in a name refused");
    HTTP("GET /api/songs HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"\"folder\":\"Jul\",\"name\":\"b c.mp3\""), "web: song list");
    HTTP("POST /api/delete?folder=Jul&name=b%20c.mp3 HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"200 OK") && stat("/tmp/xp_host_radio/Jul/b c.mp3",&st), "web: song deleted");
    HTTP("POST /api/config HTTP/1.1\r\nContent-Length: 19\r\n\r\nweather_lock=sunny\n", out);
    config_load(); CHECK(strstr(out,"200 OK") && g_wx_lock==1, "web: config saved through POST");
    HTTP("POST /api/radio?vol=33 HTTP/1.1\r\n\r\n", out);
    config_load(); CHECK(strstr(out,"200 OK") && g_radio_vol==33, "web: radio volume set and saved");
    xp_test_fgng_running=0; fg_look(); CHECK(g_fg_on==0, "FGNG not running -> not with it");
    xp_test_fgng_running=1; fg_look(); CHECK(g_fg_on==1, "ps5-fg-ng.elf running -> with it");
    { int st=group_index("smooth_steering"); const struct xp_line *L=&XP_GROUPS[st].lines[0]; uint8_t keep[600];
      memcpy(keep,MEM+L->rva,L->len); memset(MEM+L->rva,0,L->len); g_on[st]=1; xp_test_fgng_running=1; fg_look(); apply_all(1,0);
      CHECK(!memcmp(MEM+L->rva,L->data,L->len), "with FGNG: our cave patch written by us (no hand-over)");
      memset(MEM+L->rva,0x5a,L->len); apply_all(1,0);
      CHECK(all_byte(MEM+L->rva,L->len,0x5a), "with FGNG: a cave FGNG holds is skipped, not written over");
      memcpy(MEM+L->rva,keep,L->len); xp_test_fgng_running=0; fg_look(); }
    system("rm -rf /tmp/xp_host_fgdir; mkdir -p /tmp/xp_host_fgdir/state");
    { FILE *c=fopen("/tmp/xp_host_fgdir/state/console.txt","w"); fprintf(c,"pro\n"); fclose(c);
      xp_test_direct_mem=1ll<<30; CHECK(xp_is_pro()==1, "Pro from FGNG's console.txt before a game runs"); xp_test_direct_mem=12438ll<<20; }
    xp_test_direct_mem=13654ll<<20; CHECK(xp_is_pro()==1, "PS5 Pro told apart (13654 MiB)");
    xp_test_direct_mem=12438ll<<20; CHECK(xp_is_pro()==0, "base PS5 told apart (12438 MiB)");
    { int sk=group_index("pssr_sky_flash_fix_ps5_pro"); const struct xp_line *L=&XP_GROUPS[sk].lines[0];
      memset(MEM+L->rva,0,L->len); g_on[sk]=0; g_pro_auto=1; xp_test_direct_mem=12438ll<<20; apply_all(1,0);
      CHECK(memcmp(MEM+L->rva,L->data,L->len)!=0, "pro_auto: base PS5 -> PSSR sky flash fix not applied");
      xp_test_direct_mem=13654ll<<20; apply_all(1,0);
      CHECK(memcmp(MEM+L->rva,L->data,L->len)==0, "pro_auto: PS5 Pro -> PSSR sky flash fix applied");
      memset(MEM+L->rva,0,L->len); g_pro_auto=0; apply_all(1,0);
      CHECK(memcmp(MEM+L->rva,L->data,L->len)!=0, "pro_auto=0: not applied on a Pro"); g_pro_auto=1; xp_test_direct_mem=12438ll<<20; }
    { /* the hand-over to FGNG */
      #define RDF(p) ({ static char rb[65536]; memset(rb,0,sizeof rb); FILE *rf=fopen(p,"r"); if(rf){ fread(rb,1,sizeof rb-1,rf); fclose(rf);} rb; })
      #define PUT(p,t) do { FILE *pf=fopen(p,"w"); fputs(t,pf); fclose(pf); } while(0)
      system("rm -rf " XP_FG_DIR " " XP_FG_XML_DIR " " XP_PARAM_ROOT "/user/appmeta; mkdir -p " XP_FG_DIR "/state " XP_FG_XML_DIR " " XP_PARAM_ROOT "/user/appmeta/" XP_TITLE);
      struct stat xs; config_defaults(); PUT(XP_FG_XML_OLD,"<Patch/>\n");
      xp_test_fgng_running=0; fg_look(); PUT(XP_FG_XML,"x"); CHECK(fg_hand()==0 && stat(XP_FG_XML,&xs) && stat(XP_FG_XML_OLD,&xs), "hand-over: without FGNG no file (old ones removed)");
      xp_test_fgng_running=1; fg_look(); CHECK(fg_hand()==-1 && stat(XP_FG_XML,&xs), "hand-over: game version not known -> nothing handed over");
      PUT(XP_PARAM_ROOT "/user/appmeta/" XP_TITLE "/param.json","{\"contentVersion\": \"01.002.002\"}"); PUT(XP_FG_SET,"mode=2\nxml_patches=0\nfov=1\n");
      int hn=fg_hand(); char *x=RDF(XP_FG_XML); CHECK(hn==12 && strstr(x,"<ID>PPSA38500</ID>") && strstr(x,"Close game fix") && strstr(x,"Address=\"0x069743b2\" Value=\"01\"") && strstr(x,"</Patch>") && !strstr(x,"AppVer") && !strstr(x,"Mandy"), "hand-over: the 12 default patches, no AppVer");
      CHECK(!strcmp(RDF(XP_FG_SET),"mode=2\nxml_patches=1\nfov=1\n"), "hand-over: FGNG's xml_patches 0 -> 1, the rest of its settings kept");
      system("cp " XP_FG_XML " /tmp/xp_host_hand.xml");
      PUT(XP_FG_SET,"xml_patches=2\n"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"xml_patches=2\n"), "hand-over: xml_patches=2 kept");
      PUT(XP_FG_SET,"mode=1"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"mode=1\nxml_patches=1\n"), "hand-over: the setting added when it is not there");
      { remove(XP_FG_MODE_DONE); PUT(XP_FG_SET,"#mode=1\n mode = 1\nmode_now=1\nfov=1\n");
        CHECK(fg_mode_back()==1 && !strcmp(RDF(XP_FG_SET),"#mode=1\nmode=0\nmode_now=1\nfov=1\n"), "fg: our old 40 to 120 set back, the rest kept");
        PUT(XP_FG_SET,"mode=1\n"); CHECK(fg_mode_back()==0 && !strcmp(RDF(XP_FG_SET),"mode=1\n"), "fg: only once: the player's own later choice stays"); remove(XP_FG_MODE_DONE); }
      { /* our 120 Hz beside FGNG */
        uint32_t kh=g_refresh_hz; int kb=g_build; unsigned long t=1000; g_refresh_hz=HZ_AUTO; g_fg_hz_asked=0; remove(XP_FG_HZ_GUARD);
        struct sv { uint32_t a,n; uint8_t b[128]; } sv[16]; int ns=0;
        #define KEEP(r,l) do{ sv[ns].a=(r); sv[ns].n=(l); memcpy(sv[ns].b,MEM+(r),(l)); ns++; }while(0)
        g_build=3; for(unsigned k=0;k<sizeof XP_SIG3/sizeof XP_SIG3[0];k++) KEEP(XP_SIG3[k].rva,16);
        for(unsigned k=0;k<VT_N(VT_HZ3);k++) KEEP(VT_HZ3[k].rva,VT_HZ3[k].len);
        KEEP(HZ_CAVE3_FG,111); KEEP(HZ_CAVE_RVA,111); KEEP(HZ_SYM_RVA,24); KEEP(HZ_STATUS_RVA,4); KEEP(HZ_GOT_RVA,8); KEEP(VT_G_TARGET_FRAMETIME_US,4); KEEP(VT_G_REQUESTED_FRAMELOCK,1);
        #define SITES(f) ({ int ok_=1; for(unsigned k=0;k<VT_N(VT_HZ3);k++) ok_&=!memcmp(MEM+VT_HZ3[k].rva,VT_HZ3[k].f,VT_HZ3[k].len); ok_; })
        #define FRESH() do{ for(unsigned k=0;k<sizeof XP_SIG3/sizeof XP_SIG3[0];k++) memcpy(MEM+XP_SIG3[k].rva,XP_SIG3[k].b,16); for(unsigned k=0;k<VT_N(VT_HZ3);k++) memcpy(MEM+VT_HZ3[k].rva,VT_HZ3[k].stock,VT_HZ3[k].len); \
          memset(MEM+HZ_CAVE3_FG,0,111); memset(MEM+HZ_CAVE_RVA,0,111); memset(MEM+HZ_SYM_RVA,0,24); memset(MEM+HZ_STATUS_RVA,0,4); *(uint64_t*)(MEM+HZ_GOT_RVA)=0x800001000ull; memset(MEM+VT_G_TARGET_FRAMETIME_US,0,4); MEM[VT_G_REQUESTED_FRAMELOCK]=0; g_build=0; }while(0)
        #define RAW() (*(uint64_t*)(MEM+0x0a346af8u)==0x800001000ull)
        g_build=3; FRESH(); CHECK(!hz_hits_xml(HZ_CAVE3_FG,111) && HZ_CAVE3_FG>=0x08ecac00u, "hz beside FGNG: its cave overlaps no patch and lies above FGNG's own places"); g_build=3; CHECK(!hz_hits_xml(HZ_CAVE3_FG,111), "hz beside FGNG: same on the newer build");
        char ln1[]="5 ms 2026-12-26 11:22:58 launch: stopped; console PS5 Pro, mode 0, made for 0; about to look up the system's functions and the video output's (120 Hz not asked), then", ln2[]="6 ms 2026-12-26 11:22:59 launch: resumed pid 9 (the lines of the stop are on the disk with this one)";
        fg_bb_line(ln1); fg_bb_line(ln2); uint8_t c[111]; g_build=3; hz_build_cave(c,HZ_CAVE3_FG);
        CHECK(fhz.pid==9 && *(uint64_t*)(MEM+HZ_GOT_RVA)==HZ_CAVE3_FG && !memcmp(MEM+HZ_CAVE3_FG,c,111) && all_byte(MEM+HZ_CAVE_RVA,111,0) && SITES(patch) && !access(XP_FG_HZ_GUARD,F_OK), "hz beside FGNG: in at the end of its launch stop, only in our own cave, guard there");
        t=fhz.at; fg_hz_tick(t+100); CHECK(!strcmp(g_hz_why,"wait"), "hz beside FGNG: waits for the screen");
        *(uint32_t*)(MEM+HZ_STATUS_RVA)=1; fg_hz_tick(t+500); CHECK(!strcmp(g_hz_why,"on") && MEM[VT_G_REQUESTED_FRAMELOCK]==0xff && !access(XP_FG_HZ_GUARD,F_OK), "hz beside FGNG: 120 Hz on");
        fg_hz_tick(t+61000); CHECK(!fhz.pid && access(XP_FG_HZ_GUARD,F_OK), "hz beside FGNG: a minute later the guard is gone");
        FRESH(); fg_hz_go(9,t); xp_test_gone=-1; fg_hz_tick(t+4000); xp_test_gone=0; CHECK(!strcmp(g_hz_why,"rest") && !access(XP_FG_HZ_GUARD,F_OK), "hz beside FGNG: game closed after 4 s -> guard stays");
        FRESH(); fg_hz_go(9,t); CHECK(!fhz.pid && RAW() && SITES(stock) && !strcmp(g_hz_why,"rest"), "hz beside FGNG: the next start is untouched");
        g_refresh_hz=60; fg_hand(); CHECK(access(XP_FG_HZ_GUARD,F_OK), "hz beside FGNG: refresh_hz=60 clears it"); FRESH(); fg_hz_go(9,t); CHECK(RAW() && !fhz.pid, "hz beside FGNG: 60 = nothing written"); g_refresh_hz=HZ_AUTO;
        FRESH(); fg_hz_go(9,t); g_build=3; *(uint32_t*)(MEM+HZ_STATUS_RVA)=2; fg_hz_tick(t+500); CHECK(SITES(stock) && !strcmp(g_hz_why,"tv"), "hz beside FGNG: no 120 Hz screen -> the frame lock's constants back"); fg_hz_tick(t+61000);
        FRESH(); fg_hz_go(9,t); g_build=3; fg_hz_tick(t+15000); CHECK(SITES(stock) && !strcmp(g_hz_why,"late"), "hz beside FGNG: screen opened before us -> constants back"); fg_hz_tick(t+61000);
        FRESH(); *(uint32_t*)(MEM+0x0e2da8a0u)=33333; fg_hz_go(9,t); CHECK(RAW() && !fhz.pid && !strcmp(g_hz_why,"late"), "hz beside FGNG: game already drawing -> nothing written");
        FRESH(); memset(MEM+HZ_CAVE3_FG,0x90,8); fg_hz_go(9,t); CHECK(RAW() && SITES(stock) && !fhz.pid && access(XP_FG_HZ_GUARD,F_OK), "hz beside FGNG: cave taken -> all as before");
        FRESH(); *(uint64_t*)(MEM+0x0a346af8u)=0x1234; fg_hz_go(9,t); CHECK(SITES(stock) && !fhz.pid, "hz beside FGNG: someone else on sceVideoOutOpen -> nothing written");
        FRESH(); char ln3[]="launch: stopped; console PS5 Pro, mode 1, made for 1; (120 Hz asked for)"; fg_bb_line(ln3); fg_hz_go(9,t); CHECK(RAW() && !strcmp(g_hz_why,"fg"), "hz beside FGNG: FGNG asks itself -> left to it"); g_fg_hz_asked=0;
        g_build=kb; g_refresh_hz=kh; for(int k=0;k<ns;k++) memcpy(MEM+sv[k].a,sv[k].b,sv[k].n); memset(&fhz,0,sizeof fhz); }
      PUT(XP_FG_SET,"xml_patches=0\n"); PUT(XP_FG_XML_DIR "/mine.xml","<Patch/>"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"xml_patches=0\n"), "hand-over: the player's own XML files are not switched on"); remove(XP_FG_XML_DIR "/mine.xml");
      PUT(XP_PARAM_ROOT "/user/appmeta/" XP_TITLE "/param.json","{\"contentVersion\": \"01.003.001\"}"); fg_hand(); x=RDF(XP_FG_XML);
      CHECK(strstr(x,"Smooth") && !strstr(x,"0x068892d0") && !strstr(x,"0x04e84d03") && !strstr(x,"0x087f26a4") && !strstr(x,"0x06fc8b1a"), "hand-over: the four late patches are not given to FGNG");
      CHECK(strstr(x,"Address=\"0x068885d2\" Value=\"01\"") && !strstr(x,"0x069743b2"), "hand-over: the newer build's own addresses");
      system("rm -rf " XP_PARAM_ROOT "/user/appmeta"); xp_test_fgng_running=0; fg_look(); fg_hand(); config_defaults(); config_save(); }
    { FILE *l=fopen("/tmp/xp_host_rot.log","w"); fprintf(l,"a\nb\nlast line before the crash\n"); fclose(l);
      char tl[XP_LOG_TAIL_LINES][256], sm[300]; int nt=0; int r=xp_log_rotate("/tmp/xp_host_rot.log",tl,&nt,sm,sizeof sm);
      struct stat rs; CHECK(r==0 && nt==3 && !strcmp(tl[2],"last line before the crash") && strstr(sm,"NOT end cleanly") && !stat("/tmp/xp_host_rot-prev.log",&rs) && stat("/tmp/xp_host_rot.log",&rs)!=0, "log: last run without end line -> kept as -prev.log, its last lines carried over");
      l=fopen("/tmp/xp_host_rot.log","w"); fprintf(l,"x\n%s\n",XP_LOG_END); fclose(l);
      r=xp_log_rotate("/tmp/xp_host_rot.log",tl,&nt,sm,sizeof sm); CHECK(r==1 && nt==0 && strstr(sm,"ended cleanly"), "log: clean end seen");
      CHECK(xp_log_rotate("/tmp/xp_host_rot.log",tl,&nt,sm,sizeof sm)==-1, "log: no earlier log"); }
    { FILE *b=fopen(XP_FG_BB,"w"); fprintf(b,"1 ms 2026-12-21 10:00:00 old line\n"); fclose(b); g_fg_bb_off=-1; fg_bb_tick();
      b=fopen(XP_FG_BB,"a"); fprintf(b,"596574 ms 2026-12-21 10:41:00 launch: stopped; console PS5 Pro\n"); fclose(b);
      fflush(stdout); int fd=dup(1); FILE *cap=freopen("/tmp/xp_host_bbout.txt","w",stdout); fg_bb_tick(); fflush(stdout); dup2(fd,1); close(fd); (void)cap; stdout=fdopen(1,"w");
      char ob[512]={0}; FILE *o=fopen("/tmp/xp_host_bbout.txt","r"); fread(ob,1,sizeof ob-1,o); fclose(o);
      CHECK(strstr(ob,"[FGNG] launch: stopped; console PS5 Pro") && !strstr(ob,"old line") && !strstr(ob," ms 2026"), "log: FGNG's new black box lines mirrored (head cut, old lines not)"); }
    CHECK(fg_left_pid("launch ended: code 11, pid 241, hooked 0, Auto-Launch is Off: FGNG is off for this start only, and Auto-Launch is On again for the next start")==241, "FGNG: a start it leaves alone is seen in its log");
    CHECK(!fg_left_pid("launch ended: code 0, pid 241, hooked 1, ok") && !fg_left_pid("launch ended: code 11, pid 241, hooked 0, ps5-mvfg runs") && !fg_left_pid("launch ended: code 7, pid 241, hooked 0, x") && !fg_left_pid("launch: stopped"), "FGNG: every other start keeps the 45 s wait");
    CHECK(tile_setup()==1, "tile: Media tab tile would be registered (param.json + icon0.png)");
    HTTP("GET /nope HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"404"), "web: unknown path 404");

    fails+=station_tests();
    config_defaults(); config_save(); system("rm -rf /tmp/xp_host_radio /tmp/xp_host_loader.txt"); }
  { /* game build detection and the newer build's table */
    uint8_t keep[4*1024]; memset(keep,0,sizeof keep);
    memset(MEM+0x04477f50u,0,16); memset(MEM+0x062e6fb5u,0,sizeof XP_SITE);
    CHECK(xp_build_detect(1,0)==0, "build: no known code -> not known (nothing written)");
    memcpy(MEM+0x061f5ad5u, XP_SITE, sizeof XP_SITE);
    for (unsigned i=0;i<sizeof XP_SIG3/sizeof XP_SIG3[0];i++) memcpy(MEM+XP_SIG3[i].rva, XP_SIG3[i].b, 16);
    CHECK(xp_build_detect(1,0)==3, "build: newer update detected");
    MEM[0x061f5ad5u+14]=0x03; CHECK(xp_build_detect(1,0)==3, "build: newer update detected with the PSSR fix in");
    for (unsigned i=0;i<sizeof XP_SIG3/sizeof XP_SIG3[0];i++) memset(MEM+XP_SIG3[i].rva, 0, 16);
    memset(MEM+0x061f5ad5u,0,sizeof XP_SITE);
    memcpy(MEM+0x062e6fb5u, XP_SITE, sizeof XP_SITE); CHECK(xp_build_detect(1,0)==2, "build: older build detected (PSSR site)");
    memset(MEM+0x062e6fb5u,0,sizeof XP_SITE); memcpy(MEM+0x04477f50u, XP_SIG2_PATCH, 16);
    CHECK(xp_build_detect(1,0)==2, "build: older build detected (Skip intro place, patched)");
    for (unsigned i=0;i<sizeof XP_SIG3/sizeof XP_SIG3[0];i++) memcpy(MEM+XP_SIG3[i].rva, XP_SIG3[i].b, 16);
    memset(MEM+0x062e6fb5u,0,sizeof XP_SITE); memset(MEM+0x04477f50u,0,16);
    g_build=3;
    for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0;
    int cg=group_index("close_game_fix"), as=group_index("autosave_every_5_minutes"), ss=group_index("smooth_steering"), fp=group_index("first_person");
    const struct xp3_group *g3=xp3_find("close_game_fix"); const struct xp3_group *s3=xp3_find("smooth_steering");
    MEM[g3->lines[0].rva]=g3->lines[0].orig[0]; memcpy(MEM+s3->lines[1].rva, s3->lines[1].orig, s3->lines[1].len);
    g_on[cg]=g_on[as]=g_on[ss]=g_on[fp]=1;
    uint8_t as_keep[8]; memcpy(as_keep, MEM+XP_GROUPS[as].lines[1].rva, 8);
    apply_all(1,0);
    CHECK(MEM[g3->lines[0].rva]==g3->lines[0].patch[0], "newer build: close game fix written at its own place");
    CHECK(!memcmp(MEM+s3->lines[0].rva, s3->lines[0].patch, s3->lines[0].len) && !memcmp(MEM+s3->lines[1].rva, s3->lines[1].patch, 5), "newer build: smooth steering cave + hook written");
    CHECK(!memcmp(MEM+XP_GROUPS[as].lines[1].rva, as_keep, 8) && MEM[xp3_find("autosave_every_5_minutes")->lines[0].rva]==0, "newer build: autosave without the expected code -> nothing written, also not at the older build's place");
    { int all=1; for (uint32_t i=0;i<XP_GROUP_COUNT;i++) if (!xp3_find(XP_GROUPS[i].key)) all=0; CHECK(all, "newer build: every patch has its own table entry"); }
    CHECK(SN_COVER==0x0d6b29c8u && SN_PTBL==0x0d347600u && SN_WCNT==WX_TCNT_RVA && SN_WTBL==WX_TTBL_RVA && SN_WCUR0==WX_TCUR_RVA, "newer build: snow addresses switched, agree with the weather block");
    { __auto_type fw=xp3_find("full_weather_fix_181_days"); CHECK(fw->count==3 && fw->lines[2].rva==0x0529beb0u, "newer build: full weather fix has the forecast skip"); }
    const struct xp3_group *f3=xp3_find("first_person");
    CHECK(!memcmp(MEM+f3->lines[1].rva, keep, f3->lines[1].len) || MEM[f3->lines[1].rva]==0, "newer build: hook site not holding the expected code -> nothing written");
    CHECK(VT_G_TARGET_FRAMETIME_US==0x0e2da8a0u && HZ_GOT_RVA==0x0a346af8u && WX_TCUR_RVA==0x0d6b2750u, "newer build: 120 Hz / weather addresses switched");
    CHECK(WX_CLOCK_RVA==0x0dc08a20u, "newer build: game clock address switched");
    { const char *ks[]={"remove_regional_censorship","full_weather_fix_181_days","no_clothing","mandy_replaces_lucia","max_criminal_profile","autosave_every_5_minutes"};
      g_markov=0; g_wx_lock=0; for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0;
      for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); g_on[group_index(ks[q])]=1;
        for (uint32_t j=0;j<k->count;j++) memcpy(MEM+k->lines[j].rva,k->lines[j].orig,k->lines[j].len); }
      int na=apply_all(1,0), ok=1;
      for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) ok&=!memcmp(MEM+k->lines[j].rva,k->lines[j].patch,k->lines[j].len); }
      { /* the four that wait 45 s */
        for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) memcpy(MEM+k->lines[j].rva,k->lines[j].orig,k->lines[j].len); }
        g_late_hold=1; int n1=apply_all(1,0), c1=1, c2=1; g_late_hold=0;
        for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) c1&=!memcmp(MEM+k->lines[j].rva,xp3_late(ks[q])?k->lines[j].orig:k->lines[j].patch,k->lines[j].len); }
        CHECK(n1==3 && g_late_n==3 && c1 && g_ps[group_index("autosave_every_5_minutes")].st==PS_SKIP, "late patches: untouched at the start, the others in");
        int n2=apply_late(1,0);
        for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) c2&=!memcmp(MEM+k->lines[j].rva,k->lines[j].patch,k->lines[j].len); }
        CHECK(n2==3 && !g_late_n && c2 && g_ps[group_index("autosave_every_5_minutes")].st==PS_ON && apply_late(1,0)==0, "late patches: in 45 s later, once"); }
      CHECK(na==6 && ok, "newer build: censorship, full weather fix, No clothing 2.2, Mandy 1.1, criminal profile and autosave written together"); }
    for (uint32_t i=0;i<XP3_GROUP_COUNT;i++) for (uint32_t j=0;j<XP3_GROUPS[i].count;j++) { const struct xp3_line *l=&XP3_GROUPS[i].lines[j];
      if (l->rva<HZ_CAVE_RVA+0x70u && HZ_CAVE_RVA<l->rva+l->len) CHECK(0, "newer build: a cave overlaps the 120 Hz cave"); }
    { const struct xp3_group *k3=xp3_find("sky_and_side_lighting_fix"); int sk=group_index("sky_and_side_lighting_fix"), ok=1;
      for (uint32_t j=0;j<k3->count;j++) memcpy(MEM+k3->lines[j].rva,k3->lines[j].orig,k3->lines[j].len);
      for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0; g_on[sk]=1; apply_all(1,0);
      for (uint32_t j=0;j<k3->count;j++) ok&=!memcmp(MEM+k3->lines[j].rva,k3->lines[j].patch,k3->lines[j].len);
      CHECK(ok, "newer build: sky and side-lighting fix written"); }
    g_build=0; for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0; config_defaults();
  }
  { g_build=3; uint8_t kp[8], kb[0x20]; memcpy(kp,MEM+0x0c282b30u,8); memcpy(kb,MEM+0x5000178u,0x20);
    *(uint64_t*)(MEM+0x0c282b30u)=0x5000000; int32_t *q=(int32_t*)(MEM+0x500017cu); q[0]=70; q[3]=80; q[5]=0x100; q[6]=2;
    relation_tick(5,0,1000); CHECK(rl.score==-1, "relationship log: waits for the game to load");
    relation_tick(5,0,70000); CHECK(rl.score==70 && rl.top==80 && rl.state==0x100 && q[0]==70, "relationship log: score, ceiling and lock read, nothing written");
    memcpy(MEM+0x0c282b30u,kp,8); memcpy(MEM+0x5000178u,kb,0x20); g_build=0; }
  printf("FAILS: %d\n",fails); return fails;
}
