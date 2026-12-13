# Emulates the autosave, Max Strength and Max Focus caves with stubbed game
# functions that clobber every caller-saved register, and checks behaviour,
# register/flag/stack preservation and call alignment.
# Usage: python3 tests/emulate.py src/PPSA38500.xml [other_pack.xml]
import re, sys, struct, random
from unicorn import *
from unicorn.x86_const import *
XML = sys.argv[1]
x = open(XML).read()
def entry(name):
    m = re.search(r'<Metadata[^>]*Name="%s"[^>]*>(.*?)</Metadata>' % re.escape(name), x, re.S)
    return [(int(a,16), bytes.fromhex(v)) for a,v in re.findall(r'Address="(0x[0-9a-f]+)" Value="([0-9a-f]+)"', m.group(1))]
GPR = {'rax':UC_X86_REG_RAX,'rbx':UC_X86_REG_RBX,'rcx':UC_X86_REG_RCX,'rdx':UC_X86_REG_RDX,'rsi':UC_X86_REG_RSI,'rdi':UC_X86_REG_RDI,
       'rbp':UC_X86_REG_RBP,'r8':UC_X86_REG_R8,'r9':UC_X86_REG_R9,'r10':UC_X86_REG_R10,'r11':UC_X86_REG_R11,'r12':UC_X86_REG_R12,
       'r13':UC_X86_REG_R13,'r14':UC_X86_REG_R14,'r15':UC_X86_REG_R15}
XMM = [globals()['UC_X86_REG_XMM%d'%i] for i in range(16)]
CLOBBER = ['rax','rcx','rdx','rsi','rdi','r8','r9','r10','r11']
def new_uc(model=None):
    uc = Uc(UC_ARCH_X86, UC_MODE_64)
    if model is not None: uc.ctl_set_cpu_model(model)   # e.g. Zen 2 for 256-bit AVX
    for base in (0x01e40000,0x023f0000,0x06970000,0x09360000,0x0b540000,0x0c440000,0x0c740000,0x0eb60000,0x0eb90000,0x20000000,0x30000000):
        uc.mem_map(base, 0x20000)
    uc.mem_map(0x7f000000, 0x100000)  # stack
    # enable SSE/AVX: unicorn enables by default for x86_64 in 2.x
    return uc
class Stubs:
    def __init__(s, uc, table):
        s.calls=[]; s.misaligned=[]
        def hook(uc, addr, size, _):
            if addr in table:
                rsp = uc.reg_read(UC_X86_REG_RSP)
                if rsp % 16 != 8: s.misaligned.append(hex(addr))
                ret = struct.unpack('<Q', uc.mem_read(rsp,8))[0]
                regs = {k: uc.reg_read(GPR[k]) for k in GPR}
                rv = table[addr](uc, regs)
                s.calls.append((hex(addr), regs['rdi'], regs['rsi']))
                for k in CLOBBER: uc.reg_write(GPR[k], random.getrandbits(64))
                for r in XMM: uc.reg_write(r, random.getrandbits(128))
                uc.reg_write(UC_X86_REG_EFLAGS, random.getrandbits(12) & 0x8d5 | 2)
                if rv is not None: uc.reg_write(UC_X86_REG_RAX, rv)
                uc.reg_write(UC_X86_REG_RSP, rsp+8); uc.reg_write(UC_X86_REG_RIP, ret)
        uc.hook_add(UC_HOOK_CODE, hook)
def seed(uc, rsp, flags=0x246):
    init = {k: random.getrandbits(64) for k in GPR}
    init['rsp'] = rsp
    for k,v in init.items():
        if k!='rsp': uc.reg_write(GPR[k], v)
    uc.reg_write(UC_X86_REG_RSP, rsp)
    xm = [random.getrandbits(128) for _ in range(16)]
    for r,v in zip(XMM, xm): uc.reg_write(r, v)
    uc.reg_write(UC_X86_REG_EFLAGS, flags)
    return init, xm
def q(uc,a,v): uc.mem_write(a, struct.pack('<Q',v))
def d(uc,a,v): uc.mem_write(a, struct.pack('<I',v&0xffffffff))
def rd(uc,a): return struct.unpack('<I', uc.mem_read(a,4))[0]
fails=0
def check(cond, msg):
    global fails
    print(('  ok   ' if cond else '  FAIL ')+msg)
    if not cond: fails+=1

# ---------------- autosave ----------------
def autosave(name, scenario, now=1_000_000, nxt=0, block=None, save_ok=1, mode=0):
    uc = new_uc()
    for a,b in entry(name): uc.mem_write(a,b)
    ST=0x20000000; q(uc,0xc442f20,ST); d(uc,0xeb99610,now); d(uc,ST+0x1c,nxt); d(uc,ST+8,mode)
    for a in (0xc443071,0xc742d72): uc.mem_write(a,b'\0')
    d(uc,0xc45d778,0); d(uc,0xc759740,0)
    if block: (uc.mem_write(block,b'\1') if block in (0xc443071,0xc742d72) else d(uc,block,1))
    A=0x20001000;B=0x20002000;V=0x20003000;C=0x20004000;VF=0x30000000
    q(uc,0xeb6f510,A); q(uc,A+8,B); q(uc,B,V); q(uc,V+0x50,VF); uc.mem_write(C+0x3d4,b'\1')
    st=Stubs(uc,{0x6975940:lambda u,r:7, 0x6974ef0:lambda u,r:save_ok, VF:lambda u,r:C})
    rsp=0x7f080008  # function entry: rsp % 16 == 8
    init,xm=seed(uc,rsp)
    uc.emu_start(0x6974f70, 0x6974f76, count=100000)
    out={k:uc.reg_read(GPR[k]) for k in GPR}; rsp2=uc.reg_read(UC_X86_REG_RSP)
    regs_ok = all(out[k]==init[k] for k in ('rdi','rsi','rdx','rcx','r8','r9','rbx','r12','r13','r14','r15'))
    xmm_ok = all(uc.reg_read(XMM[i])==xm[i] for i in range(8))
    stack_ok = rsp2==rsp-24 and out['rbp']==rsp-8 and struct.unpack('<Q',uc.mem_read(rsp-8,8))[0]==init['rbp']
    return dict(regs=regs_ok, xmm=xmm_ok, stack=stack_ok, next=rd(uc,ST+0x1c), f10=rd(uc,ST+0x10), f14=rd(uc,ST+0x14), f18=rd(uc,ST+0x18),
                calls=[c[0] for c in st.calls], misaligned=st.misaligned, saved_with=[c for c in st.calls if c[0]==hex(0x6974ef0)])
def run_autosave(name):
    print('== %s' % name)
    now=1_000_000
    sc = [('first call, unscheduled',dict(nxt=0)),('not due yet',dict(nxt=now+5000)),('due, cheats/blocked flag',dict(nxt=now-10,block=0xc443071)),
          ('due, all clear, save ok',dict(nxt=now-10)),('due, save refused',dict(nxt=now-10,save_ok=0)),('overdue >60s',dict(nxt=now-70000)),('state busy (mode 1)',dict(nxt=now-10,mode=1))]
    res={}
    for lbl,kw in sc:
        r=autosave(name,lbl,now=now,**kw); res[lbl]=r
        print('  %-26s next=%+d calls=%s regs=%s xmm0-7=%s stack=%s misaligned=%s'%(lbl, r['next']-now if r['next'] else -now, r['calls'], r['regs'], r['xmm'], r['stack'], r['misaligned']))
    return res
r = run_autosave('Autosave Every 5 Minutes')
check(all(v['regs'] and v['xmm'] and v['stack'] and not v['misaligned'] for v in r.values()), 'autosave: args/callee-saved regs, xmm0-7, stack and call alignment correct in all scenarios')
check(r['first call, unscheduled']['next']==1_300_000 and r['not due yet']['next']==1_005_000, 'autosave: schedules +5 min, leaves timer alone when not due')
check(r['due, cheats/blocked flag']['next']==1_030_000 and not r['due, cheats/blocked flag']['calls'], 'autosave: blocked -> retry in 30 s, no save')
ok=r['due, all clear, save ok']; check(ok['next']==1_300_000 and ok['f14']==7 and ok['f18']==1 and ok['saved_with'][0][1]==0x20000000, 'autosave: saves with rdi=state, slot from F_SLOT, next +5 min')
check(r['due, save refused']['next']==1_030_000, 'autosave: refused save -> retry in 30 s')
check(r['overdue >60s']['next']==1_300_000 and not r['overdue >60s']['calls'], 'autosave: >60 s late -> just reschedule')

# timer wrap-around
r1=autosave('Autosave Every 5 Minutes','wrap',now=0xFFFFF000,nxt=(0xFFFFF000+5000)&0xffffffff)
check(r1['next']==(0xFFFFF000+5000)&0xffffffff and not r1['calls'], 'autosave: 32-bit timer wrap handled (not due)')

if len(sys.argv)>2:
    x_saved=x; x=open(sys.argv[2]).read()
    print('== deFIATer original, for comparison')
    for lbl,kw in [('first call',dict(nxt=0)),('due, save ok',dict(nxt=1_000_000-10))]:
        r=autosave('Autosave Every 5 Minutes',lbl,**kw); print('  %-14s regs preserved=%s xmm0-7 preserved=%s'%(lbl,r['regs'],r['xmm']))
    x=x_saved

# ---------------- Max Strength / Max Focus ----------------
def stat_cheat(name, hook, ret, fields, value, entry_flags):
    uc=new_uc()
    for a,b in entry(name): uc.mem_write(a,b)
    PT=0x20000000; CH=0x20001000; STRIDE=0x400
    q(uc,0xb543d30,PT); q(uc,PT,CH); d(uc,PT+8,STRIDE)
    objs=[]
    for c in range(2):
        base=CH+c*STRIDE; q(uc,base+8,1)
        for i,f in enumerate(fields):
            o=0x20010000+c*0x1000+i*0x100; q(uc,base+f,o); d(uc,o+0x2c,10); objs.append(o)
    def setstat(u,r): d(u,r['rdi']+0x2c,r['rsi'])
    st=Stubs(uc,{0x1e4aa80:setstat})
    rsp=0x7f080000  # ASSUMED 16-byte aligned at the hook point
    init,xm=seed(uc,rsp,entry_flags)
    uc.emu_start(hook, ret, count=100000)
    out={k:uc.reg_read(GPR[k]) for k in GPR}
    vals=[rd(uc,o+0x2c) for o in objs]
    return dict(init=init,out=out,xm=xm,uc=uc,vals=vals,rsp=uc.reg_read(UC_X86_REG_RSP),flags=uc.reg_read(UC_X86_REG_EFLAGS),calls=len(st.calls),mis=st.misaligned)
print('== Max Strength')
r=stat_cheat('Max Strength',0x23fb087,0x23fb08e,(0x30,0x120,0x118),100,0x246)
print('  stats',r['vals'],'calls',r['calls'],'misaligned',r['mis'])
check(r['vals']==[100]*6, 'strength: all 3 stats x 2 characters set to 100')
keep=[k for k in GPR if k!='rdx']
check(all(r['out'][k]==r['init'][k] for k in keep) and r['out']['rdx']==r['init']['rsi'] and r['rsp']==0x7f080000-0x10, 'strength: GPRs preserved, replayed sub rsp,0x10 / mov rdx,rsi correct')
check(not r['mis'], 'strength: calls 16-byte aligned (if rsp is aligned at the hook)')
check(all(r['uc'].reg_read(XMM[i])==r['xm'][i] for i in range(8)), 'strength: xmm0-7 preserved across the game calls')
print('== Max Focus')
for fl in (0x246,0x283):
    r=stat_cheat('Max Focus',0x23fb09e,0x23fb0a5,(0x40,0x130),75,fl)
    print('  entry flags %#x -> exit flags %#x, stats %s'%(fl,r['flags']&0x8d5,r['vals']))
check(r['vals']==[75]*4, 'focus: both stats x 2 characters set to 75')
keep=[k for k in GPR if k!='rcx']
check(all(r['out'][k]==r['init'][k] for k in keep) and r['out']['rcx']==r['init']['rsi'] and r['rsp']==0x7f080000, 'focus: GPRs preserved, replayed mov rcx,rsi correct')
check(r['uc'].reg_read(XMM[5])==0, 'focus: replayed vxorps xmm5 correct')
check((r['flags']&0x8d5)==(0x283&0x8d5), 'focus: CPU flags preserved (original instructions do not change flags)')
check(not r['mis'], 'focus: calls 16-byte aligned (if rsp is aligned at the hook)')
check(all(r['uc'].reg_read(XMM[i])==r['xm'][i] for i in (0,1,2,3,4,6,7)), 'focus: other xmm0-7 preserved across the game calls')

# ---------------- Remove Regional Censorship ----------------
print('== Remove Regional Censorship')
for edi in (0x0, 0x40000, 0xffffffff, 0x12345678):
    uc=new_uc(); uc.mem_map(0x08870000,0x20000)
    for a,b in entry('Remove Regional Censorship'): uc.mem_write(a,b)
    init,xm=seed(uc,0x7f080000); uc.reg_write(UC_X86_REG_RDI,edi)
    uc.emu_start(0x0887b8a4,0x0887b8ac,count=1000)
    ecx=uc.reg_read(UC_X86_REG_RCX)
    check(ecx==((edi|0x1000)&0xfffbffff), 'censorship: edi=%#010x -> ecx=%#010x, back at 0x0887b8ac'%(edi,ecx))

# ---------------- Max Relationship / Max Criminal Profile ----------------
def map_pages(uc, addrs):
    have=[(s,e) for s,e,_ in uc.mem_regions()]
    for a in addrs:
        pg=a & ~0xffff
        if not any(s<=pg<=e for s,e in have):
            uc.mem_map(pg,0x10000); have.append((pg,pg+0xffff))
TR_PAGES=[0x0b194ba0,0x0e0dbcb0,0x0c71f340,0x0eab6f10,0x0e0ece80,0x0e0ecde8,0x04895f8b,0x01c3a540,0x070afbc0,0x070add50,0x00401000,0x03e66910,0x01a42400,0x01a42630]
def trainer(name, start, end, eax_from_call=None, eax_in=None, full=True):
    uc=new_uc(); map_pages(uc,TR_PAGES)
    for nm in ('Max Relationship','Max Criminal Profile'):
        for a,b in entry(nm): uc.mem_write(a,b)
    R=0x20001000;P2=0x20002000;S=0x20003000
    if full:
        d(uc,0x0b194ba0,0x30003); q(uc,0x0e0dbcb0,R); uc.mem_write(R+0x30,b'\3'); q(uc,R+0x20,P2); d(uc,P2+0x21c,0xae2449ef)
        q(uc,S,0); q(uc,0x0c71f340,S); d(uc,S+0x194,2); d(uc,S+0x17c,50); d(uc,S+0x188,100)
    got={}
    def setrel(u,r):
        got['rel']=struct.unpack('<Q',u.mem_read(struct.unpack('<Q',u.mem_read(r['rdi'],8))[0],8))[0]
    lock=[]
    st=Stubs(uc,{0x01c3a540:lambda u,r:eax_from_call, 0x070afbc0:setrel,
                 0x00401050:lambda u,r:lock.append('lock'), 0x00401000:lambda u,r:lock.append('unlock')})
    init,xm=seed(uc,0x7f080000)
    if eax_in is not None: uc.reg_write(UC_X86_REG_RAX,eax_in)
    uc.emu_start(start,end,count=100000)
    return dict(rax=uc.reg_read(UC_X86_REG_RAX),rsp=uc.reg_read(UC_X86_REG_RSP),got=got,lock=lock,mis=st.misaligned,
                keep=all(uc.reg_read(GPR[k])==init[k] for k in ('rbx','rbp','r12','r13','r14','r15')))
print('== Max Relationship')
r=trainer('Max Relationship',0x04895f8b,0x04895f90,eax_from_call=1)
check(r['got'].get('rel')==100 and r['rax']&0xffffffff==1 and r['rsp']==0x7f080000 and r['keep'] and not r['mis'],
      'relationship: score 50 -> setter called with 100, eax=1 kept, stack/callee-saved ok, calls aligned')
r=trainer('Max Relationship',0x04895f8b,0x04895f90,eax_from_call=0)
check(not r['got'] and r['rax']&0xffffffff==0 and r['rsp']==0x7f080000, 'relationship: other game state (eax=0) -> untouched')
print('== Max Criminal Profile')
for eax,al in ((0,1),(2,0)):
    r=trainer('Max Criminal Profile',0x04895f90,0x04895f96,eax_in=eax,full=False)
    check(r['rax']&0xff==al and r['rsp']==0x7f080000 and not r['lock'], 'criminal profile: eax=%d -> replayed cmp/setne gives al=%d, no side effects'%(eax,al))
r=trainer('Max Criminal Profile',0x04895f90,0x04895f96,eax_in=1)
check(r['lock']==['lock','unlock'] and r['rax']&0xff==1 and r['rsp']==0x7f080000 and r['keep'] and not r['mis'],
      'criminal profile: takes and releases the game lock, restores eax, stack/callee-saved ok, calls aligned')

# ---------------- Max Cardio, and Strength -> Cardio chained ----------------
def cardio(names, start, stop):
    uc=new_uc()
    for nm in names:
        for a,b in entry(nm): uc.mem_write(a,b)
    PT=0x20000000; CH=0x20001000
    q(uc,0xb543d30,PT); q(uc,PT,CH); d(uc,PT+8,0x400)
    objs=[]
    for c in range(2):
        base=CH+c*0x400; q(uc,base+8,1)
        for i,f in enumerate((0x30,0x120,0x118,0x38,0x128)):
            o=0x20010000+c*0x1000+i*0x100; q(uc,base+f,o); d(uc,o+0x2c,10); objs.append((f,o))
    st=Stubs(uc,{0x1e4aa80:lambda u,r:d(u,r['rdi']+0x2c,r['rsi'])})
    init,xm=seed(uc,0x7f080008,0x283)
    ARG=0x2001f000; uc.reg_write(UC_X86_REG_RDI,ARG); q(uc,ARG+8,0x1122334455667788); d(uc,ARG+4,0x99aabbcc)
    uc.emu_start(start,stop,count=200000)
    vals={f:[] for f,_ in objs}
    for f,o in objs: vals[f].append(rd(uc,o+0x2c))
    out={k:uc.reg_read(GPR[k]) for k in GPR}
    return vals,out,init,uc,st
print('== Max Cardio')
vals,out,init,uc,st=cardio(['Max Cardio'],0x23fb08e,0x23fb095)
check(vals[0x38]==[100,100] and vals[0x128]==[100,100] and vals[0x30]==[10,10], 'cardio: both cardio stats x 2 characters set to 100, strength untouched')
check(out['rax']==0x1122334455667788 and out['rsi']&0xffffffff==0x99aabbcc and all(out[k]==init[k] for k in GPR if k not in ('rax','rsi','rdi')) and out["rdi"]==0x2001f000,
      'cardio: replayed mov rax,[rdi+8] / mov esi,[rdi+4], other GPRs preserved')
check(uc.reg_read(UC_X86_REG_RSP)==0x7f080008 and (uc.reg_read(UC_X86_REG_EFLAGS)&0x8d5)==(0x283&0x8d5) and not st.misaligned, 'cardio: stack, flags and call alignment ok')
print('== Max Strength + Max Cardio chained')
vals,out,init,uc,st=cardio(['Max Strength','Max Cardio'],0x23fb087,0x23fb095)
check(all(v==[100,100] for v in vals.values()), 'chain: strength hook returns into the cardio hook; all 5 stats x 2 set to 100')
check(uc.reg_read(UC_X86_REG_RSP)==0x7f080008-0x10 and out['rdx']==init['rsi'] and out['rax']==0x1122334455667788, 'chain: both replays applied (sub rsp,0x10 / mov rdx,rsi, then cardio loads)')

# ---------------- No clothing (Nearby NPCs) ----------------
NPC_PAGES=[0x401000,0xe463630,0xebc7d00,0xe0dbcb0,0xe0ece80,0xb4f8b50,0xb50656c,0x2da9870,0x2dac4b0,0x2dabd90,0x3b764f0,0x6048470,0x80b09d0,0x80af3b0,0x49ec6e0]
def f32(v): return struct.unpack('<I', struct.pack('<f', v))[0]
def npc_world():
    uc=new_uc(); map_pages(uc,NPC_PAGES)
    for a,b in entry('No clothing (Nearby NPCs)'):
        if a>=0x09360000: uc.mem_write(a,b)
    ARR,POOL,FLG,VT,VF=0x20010000,0x20003000,0x20004000,0x20002000,0x30000100
    xs=[100.0,105.0,110.0,200.0]   # element 0 is the player; 3 is 100 m away
    for i,xv in enumerate(xs):
        e=ARR+i*0x100; q(uc,e,VT); d(uc,e+0x70,f32(xv)); d(uc,e+0x74,f32(100.0)); d(uc,e+0x78,0); d(uc,FLG+i*4,0x1ffff)
    q(uc,0xe0dbcb0,ARR); q(uc,0xe0ece80,POOL); q(uc,POOL,ARR); d(uc,POOL+8,0x100); d(uc,POOL+0xc,4); q(uc,POOL+0x20,FLG)
    q(uc,VT+0x10,VF)
    d(uc,0xb50656c,0x100)
    for n in range(0x100): uc.mem_write(0xb506570+n*128+0x78, b'\1\0')
    return uc,ARR,VF
def npc_stubs(uc,VF):
    c=dict(ctr=0,vcalls=[],clothes=[])
    def resolve(u,r):
        c['ctr']+=1; d(u,r['rdi'],0x10000|(0x10+c['ctr'])); d(u,r['rsi'],1)
    def vf(u,r): c['vcalls'].append(r['rdi']); return 1
    c['st']=Stubs(uc,{0x401000:lambda u,r:None,0x401050:lambda u,r:None,0x2da9870:resolve,0x2dac4b0:lambda u,r:1,
                      0x2dabd90:lambda u,r:None,0x3b764f0:lambda u,r:1,VF:vf,
                      0x6048470:lambda u,r:c['clothes'].append((r['rdi']&0xffffffff,r['rsi']&0xffffffff))})
    return c
def npc_run(uc,c,combo):
    P=0xe463630
    for k in range(4): d(uc,P+k*0x5c0+0x30,0x8400 if combo else 0); d(uc,P+k*0x5c0+0x34,0)
    c['vcalls'].clear(); c['clothes'].clear(); c['st'].misaligned.clear()
    SENT=0x20009000; rsp=0x7f080008; q(uc,rsp,SENT)   # entered by a jmp at a frameless tail call: rsp % 16 == 8
    init,xm=seed(uc,rsp)
    uc.emu_start(0x936ae80,SENT,count=300000)
    ok=uc.reg_read(UC_X86_REG_RSP)==rsp+8 and all(uc.reg_read(GPR[k])==init[k] for k in ('rbx','rbp','r12','r13','r14','r15'))
    return ok,c['st'],c['vcalls'],c['clothes']
print('== No clothing (Nearby NPCs)')
uc,ARR,VF=npc_world(); ctx=npc_stubs(uc,VF)
ok,st,vc,cl=npc_run(uc,ctx,False)
check(ok and not st.misaligned and rd(uc,0xebc7d00)==0 and not vc and not cl, 'npcs: no combo -> only the replayed unlock call, nothing touched, stack/callee-saved ok')
ok,st,vc,cl=npc_run(uc,ctx,True)
check(sorted(vc)==[ARR+0x100,ARR+0x200], 'npcs: only the two NPCs inside 25 m are selected (not the player, not the one 100 m away)')
check(ok and not st.misaligned and rd(uc,0xebc7d00)==2 and len(cl)==2, 'npcs: combo -> 2 NPCs stripped and remembered, stack/callee-saved ok, calls aligned')
ok,st,vc,cl=npc_run(uc,ctx,True)
check(ok and not st.misaligned and rd(uc,0xebc7d00)==0 and len(cl)==2, 'npcs: combo again -> both dressed again, list cleared, stack/callee-saved ok, calls aligned')

# ---------------- Infinite Stamina ----------------
print('== Infinite Stamina')
def stamina(vt=0xa54e640, field8=1, aligned=True, hi=True):
    uc=new_uc(); map_pages(uc,[0x0325dcd2])
    uc.mem_map(0x1000000000,0x10000)
    for a,b in entry('Infinite Stamina'):
        if a>=0x09360000: uc.mem_write(a,b)
    S=0x20000000; OBJ=0x1000001000 if aligned else 0x1000001001
    if not hi: OBJ=0x20002000
    q(uc,S+0x10,OBJ)
    if aligned and hi: q(uc,OBJ,vt); q(uc,OBJ+8,field8)
    d(uc,S+0x4c,0x42c80000); d(uc,S+0x50,0x11111111)
    RB=0x7f080100; d(uc,RB-0x2c,0x3f800000)
    init,xm=seed(uc,0x7f080008,0x293)
    uc.reg_write(UC_X86_REG_R14,S); uc.reg_write(UC_X86_REG_RBP,RB); init['r14']=S; init['rbp']=RB
    uc.emu_start(0x936bf80,0x325dcd2,count=1000)
    out={k:uc.reg_read(GPR[k]) for k in GPR}
    keep=all(out[k]==init[k] for k in GPR if k!='rbp') and uc.reg_read(UC_X86_REG_RSP)==0x7f080008 and (uc.reg_read(UC_X86_REG_EFLAGS)&0x8d5)==(0x293&0x8d5)
    xmm2=uc.reg_read(UC_X86_REG_XMM2)&0xffffffff
    return rd(uc,S+0x50),keep,xmm2
cur,keep,x2=stamina()
check(cur==0x42c80000 and keep and x2==0x3f800000, 'stamina: player object -> current stamina set to the maximum, GPRs/flags/stack kept, replayed vmovss xmm2 loaded')
for lbl,kw in (('other object type',dict(vt=0x1234)),('empty object',dict(field8=0)),('unaligned pointer',dict(aligned=False)),('pointer outside the object range',dict(hi=False))):
    cur,keep,x2=stamina(**kw)
    check(cur==0x11111111 and keep and x2==0x3f800000, 'stamina: %s -> stamina untouched, state kept, resumes correctly'%lbl)

# ---------------- Smooth steering ----------------
print('== Smooth steering')
def f2i(v): return struct.unpack('<I',struct.pack('<f',v))[0]
def i2f(v): return struct.unpack('<f',struct.pack('<I',v&0xffffffff))[0]
def steering(rbx=0xe463630, vehicle=True, off=0, x=0.3, y=0.25):
    uc=new_uc(); map_pages(uc,[0x8812d3e,0xe463630,0xebc5f00,0xe0dbcb0,0xe0ece4c])
    for a,b in entry('Smooth steering'):
        if a>=0x09360000:
            # Unicorn has no 256-bit AVX: run the ymm14/ymm15 save/restore as the same-length 128-bit forms (VEX.L 1 -> 0).
            for old in (b'\xc5\x7e\x7f',b'\xc5\x7e\x6f'): b=b.replace(old,old[:1]+b'\x7a'+old[2:])
            uc.mem_write(a,b)
    PL=0x20001000; B=0x20008000; VEH=0x20004000; TAB=0x20003000
    q(uc,0xe0dbcb0,PL); d(uc,PL+0x9c,0x60001)                      # player in the right state, index 1
    d(uc,0xe0ece4c,2); q(uc,0xe0ece58,TAB); uc.mem_write(TAB+0x49*2,struct.pack('<H',5)); q(uc,0xe0ece68,B)
    q(uc,B+0x478,0x1000); q(uc,B+0x470,B)
    COMP=B+5*0x1000; d(uc,COMP+0x10,0x20 if vehicle else 0); q(uc,COMP+0x8a8,VEH); q(uc,COMP+0x8f8,VEH); uc.mem_write(VEH+0x30,b'\x02')
    d(uc,0xebc5f04,off)                                            # state: +4 = "off"
    init,xm=seed(uc,0x7f080008,0x293)
    uc.reg_write(UC_X86_REG_RBX,rbx); init['rbx']=rbx
    uc.reg_write(UC_X86_REG_XMM8,f2i(x)|(f2i(y)<<32))
    x14=uc.reg_read(UC_X86_REG_XMM14); x15=uc.reg_read(UC_X86_REG_XMM15)
    uc.mem_map(0xe463000,0x1000) if False else None
    uc.emu_start(0x9369380,0x8812d3e,count=2000)
    out={k:uc.reg_read(GPR[k]) for k in GPR}
    keep=all(out[k]==init[k] for k in GPR) and uc.reg_read(UC_X86_REG_RSP)==0x7f080008 and (uc.reg_read(UC_X86_REG_EFLAGS)&0x8d5)==(0x293&0x8d5) \
         and uc.reg_read(UC_X86_REG_XMM14)==x14 and uc.reg_read(UC_X86_REG_XMM15)==x15
    return i2f(rd(uc,rbx+0x38)),i2f(rd(uc,rbx+0x3c)),rd(uc,0xebc5f08),keep
want=0.3*(0.4+0.6*0.3*0.3)
sx,sy,fr,keep=steering()
check(abs(sx-want)<1e-5 and abs(sy-0.25)<1e-6 and fr==1 and keep, 'steering: in a vehicle x 0.30 -> %.4f (curve x*(0.4+0.6*x^2)), y untouched, frame counter 1, all state kept'%sx)
for lbl,kw in (('on foot',dict(vehicle=False)),('switched off in the state block',dict(off=1)),('another pad',dict(rbx=0xe463630+0x5c0))):
    sx,sy,fr,keep=steering(**kw)
    check(abs(sx-0.3)<1e-6 and abs(sy-0.25)<1e-6 and fr==0 and keep, 'steering: %s -> plain store of the stick, nothing changed, all state kept'%lbl)
sx,sy,fr,keep=steering(x=-1.0); check(abs(sx+1.0)<1e-6 and keep, 'steering: full lock stays -1.0')
print('FAILS:',fails)
sys.exit(1 if fails else 0)
