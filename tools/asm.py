import re,glob,sys
# python tools/asm.py func_XXXXXXXX : full asm (from recomp comments) of one function, nops dropped
name=sys.argv[1]
for f in glob.glob('gen/funcs_*.c'):
    s=open(f,encoding='utf8',errors='ignore').read()
    i=s.find('RECOMP_FUNC void %s('%name)
    if i<0: continue
    j=s.find('\nRECOMP_FUNC',i+10); body=s[i:j if j>0 else len(s)]
    seen=set()
    for m in re.finditer(r'// 0x([0-9A-F]+): (.*)',body):
        if m.group(1) in seen or m.group(2).strip()=='nop': continue
        seen.add(m.group(1)); print(m.group(1),m.group(2))
