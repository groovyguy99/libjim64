import pickle,sys,re
F=pickle.load(open("asmidx.pkl","rb"))
for t in sys.argv[1:]:
  c={}
  for f,ins in F.items():
    for a,i in ins:
      if t in i: c.setdefault(f,[]).append(a)
  print(t, {f:len(v) for f,v in c.items()})
