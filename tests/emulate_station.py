# Emulator test of the Custom radio station's code in the game (payload/station_code.h), both builds. Must print FAILS: 0.
import os, re, struct, sys
from unicorn import *
from unicorn.x86_const import *
H=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','payload','station_code.h')).read()
CODE=bytes(int(x,16) for x in re.findall(r'0x([0-9a-f]{2})\b',H[H.index('ST_CODE[ST_CODE_LEN]'):H.index('/* rel32')]))
FIX=[tuple(int(v,16) for v in m) for m in re.findall(r'\{ (0x\w+), \{ (0x\w+)u, (0x\w+)u \} \}',H)]
AT={k:int(v,16) for k,v in re.findall(r'ST_AT_(\w+) (0x\w+)u',H)}
RS=(0xE7C6E00,0xE6E2E00); AUDG=(0xE7BB860,0xE6D7F80); OUTG=(0xDD42B98,0xDC5F198); GENF=(0x6049F0,0x5CC5E0)
STAY=(0x1715B40,0x189CA20); TRACK=(0x1B482B7,0xF9C0B7); NAME=(0x1F6B348,0x1E19C48); GT=(0xA3B7D20,0xA313E10)
CAVES=(0x8F6B000,0x8ECB900)
B=0x400000; HEAP=0x200000000; STACK=0x7f000000; RET=0x7e000000; MALLOC=0x7e001000
fails=0
def check(c,m):
    global fails
    print(('ok   ' if c else 'FAIL ')+m); fails+=not c
CS=[UC_X86_REG_RBX,UC_X86_REG_RBP,UC_X86_REG_R12,UC_X86_REG_R13,UC_X86_REG_R14,UC_X86_REG_R15]
class M:
    def __init__(s,b,shift=0):
        s.b=b; s.cave=B+CAVES[b]+shift; uc=s.uc=Uc(UC_ARCH_X86,UC_MODE_64); done=set()
        for a in [B+x[b] for x in (RS,AUDG,OUTG,GENF,STAY,TRACK,NAME,GT)]+[RET]:
            for p in (a&~0xfff,(a&~0xfff)+0x1000):
                if p not in done: uc.mem_map(p,0x1000); done.add(p)
        c=bytearray(CODE)
        for off,*to in FIX: struct.pack_into('<i',c,off,to[b]+B-(s.cave+off))
        # execute only, as on the console: a read from the code area fails the test
        uc.mem_map(s.cave&~0xfff,0x2000,UC_PROT_ALL); uc.mem_write(s.cave,bytes(c)); uc.mem_protect(s.cave&~0xfff,0x2000,UC_PROT_EXEC)
        uc.mem_map(HEAP,0x100000); uc.mem_map(STACK,0x10000)
        s.genret=1; s.nm=0; s.calls=[]; s.align=True
        uc.hook_add(UC_HOOK_CODE,s.hook)
        s.w(B+AUDG[b],'<Q',HEAP); s.w(B+OUTG[b],'<Q',HEAP+0x2000); s.w(HEAP+0x2028,'<Q',HEAP+0x3000)
    def w(s,a,f,*v): s.uc.mem_write(a,struct.pack(f,*v))
    def r(s,a,f='<I'): return struct.unpack(f,s.uc.mem_read(a,struct.calcsize(f)))[0]
    def rs(s,o,f='<I'): return s.r(B+RS[s.b]+o,f)
    def ws(s,o,f,*v): s.w(B+RS[s.b]+o,f,*v)
    def ret(s,v):
        uc=s.uc; sp=uc.reg_read(UC_X86_REG_RSP); s.align&=(sp+8)%16==0
        for x in (UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_RSI,UC_X86_REG_RDI,UC_X86_REG_R8,UC_X86_REG_R9,UC_X86_REG_R10,UC_X86_REG_R11): uc.reg_write(x,0xdead)
        uc.reg_write(UC_X86_REG_RAX,v); uc.reg_write(UC_X86_REG_RSP,sp+8); uc.reg_write(UC_X86_REG_RIP,s.r(sp,'<Q'))
    def hook(s,uc,a,n,u):
        b=s.b
        if a==B+GENF[b]: s.calls.append('gen'); s.ret(s.genret)
        elif a==B+STAY[b]: s.calls.append('stay'); s.ret(s.genret)
        elif a==MALLOC: s.calls.append(('malloc',uc.reg_read(UC_X86_REG_RDI))); s.ret(HEAP+0x40000)
        elif a in (B+TRACK[b],B+NAME[b]):   # the rest of the game's function: undo its pushes, return our value
            s.calls.append('orig'); k=2
            sp=uc.reg_read(UC_X86_REG_RSP); s.saved=[s.r(sp+8*i,'<Q') for i in range(3)]
            uc.reg_write(UC_X86_REG_RBP,s.saved[2]); uc.reg_write(UC_X86_REG_R14,s.saved[1 if a==B+TRACK[b] else 0])
            uc.reg_write(UC_X86_REG_RBX if a==B+TRACK[b] else UC_X86_REG_R15,s.saved[0 if a==B+TRACK[b] else 1])
            uc.reg_write(UC_X86_REG_RSP,sp+24); s.ret(s.nm)
    def call(s,at,rdi=0,rsi=0):
        uc=s.uc
        for i,x in enumerate(CS): uc.reg_write(x,0x1111*(i+1))
        uc.reg_write(UC_X86_REG_RSP,STACK+0x8008); s.w(STACK+0x8008,'<Q',RET); s.calls=[]
        uc.reg_write(UC_X86_REG_RDI,rdi); uc.reg_write(UC_X86_REG_RSI,rsi)
        uc.emu_start(s.cave+AT[at],RET,count=200000)
        s.kept=all(uc.reg_read(x)==0x1111*(i+1) for i,x in enumerate(CS)) and uc.reg_read(UC_X86_REG_RSP)==STACK+0x8010
        return uc.reg_read(UC_X86_REG_RAX)
    def floats(s,slot,n=256): return struct.unpack('<%df'%n,s.uc.mem_read(HEAP+0x3000+slot*0x400,4*n))
def wave(m,a,sid,slots,hr=0.0):
    m.w(a+8,'<%dH'%len(slots),*slots); m.w(a+0x34,'<H',sid); m.w(a+0x78,'<H',len(slots)); m.w(a+0xEC,'<f',hr)
def fill(m,slot,v): m.uc.mem_write(HEAP+0x3000+slot*0x400,struct.pack('<256f',*[v]*256))
for b,nm in ((0,'older'),(1,'newer')):
  for shift in (0,0x240):
    m=M(b,shift); W=HEAP+0x1000; ring=HEAP+0x40000; T=nm+(' build, moved: ' if shift else ' build: ')
    wave(m,W,52,[1,2]); tick=lambda t:m.w(HEAP+0x1548,'<I',t)
    fill(m,1,5); m.call('GEN',W); check(m.calls==['gen'] and m.rs(0x30)==0 and m.floats(1)[0]==5, T+'no state yet: only the game\'s own code runs')
    m.ws(0,'<Q',MALLOC); m.ws(0x18,'<I',0xFFFF); m.ws(0x20,'<f',1/32768); m.ws(0x2c,'<I',0x44415249)
    r=m.call('GEN',W); check(m.calls==['gen',('malloc',0xC00+65536*4)] and m.rs(8,'<Q')==ring and r&255==1 and m.kept, T+'first call makes the ring')
    tick(1); m.call('GEN',W); check(m.floats(1)[0]==5 and m.rs(0x34)==0, T+'no station set: other stations untouched')
    wave(m,W,0xFFFF,[1,2]); m.call('GEN',W); check(m.floats(1)[0]==5, T+'a sound without an id is never ours'); wave(m,W,52,[1,2])
    m.ws(0x18,'<I',52)
    pcm=[]; 
    for k in range(65536-300,65536-300+1024): pcm.append((k&65535,(k*7)%20000-10000,-((k*3)%9000)))
    for i,l,rr in pcm: m.w(ring+0xC00+i*4,'<hh',l,rr)
    m.ws(0x14,'<I',65536-300); m.ws(0x10,'<I',65536-300+1024); tick(2)
    m.call('GEN',W); L,R=m.floats(1),m.floats(2)
    check(all(abs(L[i]-pcm[i][1]/32768)<1e-6 and abs(R[i]-pcm[i][2]/32768)<1e-6 for i in range(256)) and m.kept and m.rs(0x14)==65536-44, T+'our music left and right, 256 frames taken')
    m.call('GEN',W); check(m.rs(0x14)==65536-44, T+'same mixer tick: nothing more taken')
    tick(3); m.call('GEN',W); L=m.floats(1); check(all(abs(L[i]-pcm[256+i][1]/32768)<1e-6 for i in range(256)), T+'the ring wraps around')
    wave(m,W,52,[3],6.0206); tick(4); m.call('GEN',W); A=m.floats(3); check(all(abs(A[i]-(pcm[512+i][1]+pcm[512+i][2])/65536*2)<2e-3*abs(A[i])+1e-6 for i in range(256)), T+'one channel: both sides mixed, level of the game\'s track evened out')
    wave(m,W,52,[1,2]); V=HEAP+0x1200; wave(m,V,52,[4,5]); fill(m,4,5); tick(5); m.call('GEN',W); m.call('GEN',V)
    check(any(m.floats(1)) and not any(m.floats(4)), T+'two players at a song change: the new one is silent')
    tick(6); fill(m,1,5); m.call('GEN',W); check(not any(m.floats(1)) and m.rs(0x38)==1, T+'nothing queued: silence, not the game\'s song')
    m.ws(0x40,'<I',1); m.ws(0x10,'<I',(m.rs(0x14)+512)&0xffffffff); tick(7); m.call('GEN',W); check(m.rs(0x14)==m.rs(0x10) and m.rs(0x44)==1, T+'next song: the queue is dropped')
    m.genret=0; h=m.rs(0x34); tick(8); r=m.call('GEN',W); check(r&255==0 and m.rs(0x34)==h, T+'the game has no sound: left alone'); m.genret=1
    wave(m,W,53,[1,2]); fill(m,1,5); tick(9); m.call('GEN',W); check(m.floats(1)[0]==5, T+'another station keeps its own sound')
    S=HEAP+0x5000
    check(m.call('STAY',9,S)&255==1 and m.kept, T+'stay: no station of ours yet: the game\'s answer'); m.ws(0x78,'<Q',S)
    check(m.call('STAY',9,S)&255==0 and m.rs(0x98)==1 and m.kept, T+'stay: the car keeps our station'); check(m.call('STAY',9,S+8)&255==1, T+'stay: other stations as before')
    m.genret=0; check(m.call('STAY',9,S)&255==0 and m.rs(0x98)==1, T+'stay: not asked to leave: nothing counted')
    m.nm=0x777; check(m.call('TRACK',S)==0 and m.calls==[] and m.kept, T+'track: none for ours'); check(m.call('TRACK',S+8)==0x777 and m.calls==['orig'] and m.kept, T+'track: others through the game')
    m.ws(0x78,'<Q',0); check(m.call('TRACK',S)==0x777, T+'track: station gone: through the game')
    O=HEAP+0x6000; X=HEAP+0x6100; m.w(O,'<QQ',B+GT[b],X); m.uc.mem_write(X,b'Thrillbilly Mud Club Radio\0'); m.nm=O
    check(m.call('NAME',1,0x1234)==O and m.uc.mem_read(X,4)==b'Thri' and m.kept, T+'name: other texts untouched')
    check(m.call('NAME',1,0xfd094486)==O and bytes(m.uc.mem_read(X,9))==b'VIREE VI\0' and m.rs(0x9c)==1 and m.kept, T+'name: ours reads VIREE VI')
    m.call('NAME',1,0xfd094486); check(m.rs(0x9c)==1, T+'name: written once'); m.uc.mem_write(X,b'Short\0'); m.call('NAME',1,0xfd094486); check(bytes(m.uc.mem_read(X,6))==b'Short\0', T+'name: a text with no room is left')
    m.w(O,'<Q',5); m.uc.mem_write(X,b'Thrillbilly\0'); m.call('NAME',1,0xfd094486); check(m.uc.mem_read(X,1)==b'T', T+'name: another kind of object is left'); m.nm=0; check(m.call('NAME',1,0xfd094486)==0 and m.kept, T+'name: no text: nothing')
    check(m.align, T+'stack aligned at every call')
print('FAILS:',fails); sys.exit(1 if fails else 0)
