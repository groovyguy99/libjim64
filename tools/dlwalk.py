import struct,sys
R=open('tests/dl_out.bin','rb').read()
seg=[0]*16
nt=0
def a2o(a):
    if a&0x80000000: return a&0x7FFFFF
    return (seg[(a>>24)&15]+(a&0xFFFFFF))&0x7FFFFF
def w(o): return struct.unpack('>II',R[o:o+8])
def walk(a,d):
    o=a2o(a)
    while True:
        hi,lo=w(o); op=hi>>24
        if op in (0xBF,0xB1):
            global nt; nt+=1 if op==0xBF else 2
        else:
            if nt: print('  '*d+'  [%d tris]'%nt); nt=0
            if op!=0x04: print('  '*d+'%08X %08X'%(hi,lo))
        if op==0xBC and (hi&0xFF)==6: seg[((hi>>8)&0xFFFF)//4&15]=lo&0xFFFFFF
        if op==0x06:
            walk(lo,d+1)
            if (hi>>16)&0xFF==1: return
        if op==0xB8: return
        o+=8
walk(0x80410000,0)
