import pickle,sys
F=pickle.load(open("asmidx.pkl","rb"))
f=sys.argv[1]; s=int(sys.argv[2]) if len(sys.argv)>2 else 0; n=int(sys.argv[3]) if len(sys.argv)>3 else 200
for a,i in F[f][s:s+n]: print(f"{a:08X} {i}")
