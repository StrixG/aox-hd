# dx.py <va> [n]: disassemble n instructions of the game exe
import sys,pefile,capstone
from paths import game_exe
pe=pefile.PE(game_exe(),fast_load=True)
img=pe.get_memory_mapped_image(); B=0x400000
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
def strat(va):
    try:
        o=va-B; s=img[o:o+60]; s=s[:s.index(b'\0')]
        if len(s)>=3 and all(32<=c<127 for c in s): return s.decode()
    except: pass
def dis(va,n):
    o=va-B
    for i in md.disasm(img[o:o+n*16],va):
        extra=''
        for tok in i.op_str.replace('[',' ').replace(']',' ').replace(',',' ').split():
            if tok.startswith('0x'):
                v=int(tok,16)
                if 0x9a0000<=v<0xa80000:
                    s=strat(v)
                    if s: extra+=' ; "%s"'%s
        print('%08x: %-30s %s%s'%(i.address,i.mnemonic+' '+i.op_str,'',extra))
        n-=1
        if n<=0: break
if __name__=='__main__': dis(int(sys.argv[1],16),int(sys.argv[2]) if len(sys.argv)>2 else 60)
