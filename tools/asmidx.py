# Index EWJ3D spimdisasm output: function -> lines
import re,sys,json,pickle,os
SRC=r"C:/Users/Administrator/Music/EarthwormJimRe3D/analysis/asm/ewj3d.us_80000400.text.s"
OUT=os.path.join(os.path.dirname(__file__),"asmidx.pkl")
funcs={};cur=None
for ln in open(SRC,encoding="utf8"):
    m=re.match(r"glabel (func_\w+)",ln)
    if m: cur=m.group(1); funcs[cur]=[]; continue
    if cur and "*/" in ln:
        m=re.match(r"\s*/\* (\w+) (\w+) (\w+) \*/\s+(.*)",ln)
        if m: funcs[cur].append((int(m.group(2),16),m.group(4).strip()))
pickle.dump(funcs,open(OUT,"wb"))
print(len(funcs))
