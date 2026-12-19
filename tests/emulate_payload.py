# Emulator test of the payload's weather mailbox cave (payload/patches.h). Must print FAILS: 0.
import os, sys
import re
from unicorn import *
from unicorn.x86_const import *
t=open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'payload', 'patches.h')).read()
cave=bytes(int(x,16) for x in re.search(r'XP_WX_CAVE\[\d+\] = \{ (.*?) \}',t).group(1).split(', '))
CAVE=0x936a400; MBOX=0xebc7f40; FLAG=0xb3d2400
fails=0
def run(pending, flagval):
    uc=Uc(UC_ARCH_X86,UC_MODE_64)
    for a in [0x401000,0x936a000,0xebc7000,0xb3d2000,0x57ba000,0xeab6000,0x7f000000,0x191b000]:
        uc.mem_map(a,0x2000)
    uc.mem_write(CAVE,cave)
    for a in [0x401000,0x401050,0x57bacd0]: uc.mem_write(a,b'\xc3')
    uc.mem_write(MBOX,pending.to_bytes(4,'little')+(0x6c51f409).to_bytes(4,'little')+(0xb0f34e0c).to_bytes(4,'little'))
    uc.mem_write(FLAG,flagval.to_bytes(4,'little'))
    calls=[]
    def hk(uc,addr,size,u):
        if addr in (0x401000,0x401050,0x57bacd0):
            rsp=uc.reg_read(UC_X86_REG_RSP)
            calls.append((addr,uc.reg_read(UC_X86_REG_RDI),uc.reg_read(UC_X86_REG_RSI),(rsp+8)%16==0))
    uc.hook_add(UC_HOOK_CODE,hk)
    regs={r:0x1111*(i+1) for i,r in enumerate([UC_X86_REG_RAX,UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_RSI,UC_X86_REG_RDI,UC_X86_REG_R8,UC_X86_REG_R9,UC_X86_REG_R10,UC_X86_REG_R11,UC_X86_REG_RBX])}
    for r,v in regs.items(): uc.reg_write(r,v)
    uc.reg_write(UC_X86_REG_RSP,0x7f001008); uc.reg_write(UC_X86_REG_RBP,0x4242)
    uc.emu_start(CAVE,0x191bf2c)
    ok=all(uc.reg_read(r)==v for r,v in regs.items()) and uc.reg_read(UC_X86_REG_RSP)==0x7f001008 and uc.reg_read(UC_X86_REG_RBP)==0x4242
    zf=bool(uc.reg_read(UC_X86_REG_EFLAGS)&0x40)
    return calls, ok, zf, int.from_bytes(uc.mem_read(MBOX,4),'little')
def check(c,msg):
    global fails
    print(('ok   ' if c else 'FAIL ')+msg); fails+= not c
calls,ok,zf,mb=run(0,0)
check(calls==[] and ok and zf, 'no request: no calls, regs kept, replayed cmp (ZF=1 for 0)')
calls,ok,zf,mb=run(0,5)
check(calls==[] and ok and not zf, 'no request: replayed cmp gives ZF=0 for nonzero flag')
calls,ok,zf,mb=run(1,0)
check([c[0] for c in calls]==[0x401050,0x57bacd0,0x401000], 'request: lock, set weather, unlock in order')
check(calls[0][1]==0xeab6f10 and calls[2][1]==0xeab6f10, 'request: lock object passed to lock/unlock')
check(calls[1][1]==0x6c51f409 and calls[1][2]==0xb0f34e0c, 'request: set hash in edi, cycle hash in esi')
check(all(c[3] for c in calls), 'request: stack 16-byte aligned at every call')
check(ok and zf and mb==0, 'request: mailbox cleared, regs/rsp/rbp kept, cmp replayed')
print('FAILS:',fails)
sys.exit(1 if fails else 0)
