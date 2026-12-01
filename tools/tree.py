import csv,bisect,sys
starts=[];names={}
for row in csv.DictReader(open(r'C:/Users/Administrator/Music/EarthwormJimRe3D/analysis/funcinfo.csv')):
  a=int(row['address'],16); starts.append(a); names[a]=int(row['length'],16)
starts.sort()
def owner(ra):
  i=bisect.bisect_right(starts,ra-8)-1
  return starts[i] if i>=0 else 0
def load(f):
  E={}
  for l in open(f):
    if l[0]=='E':
      _,c,ra,n=l.split(); E[(int(c,16),int(ra,16))]=E.get((int(c,16),int(ra,16)),0)+int(n)
  return E
if __name__=='__main__':
  E=load(sys.argv[1]); root=int(sys.argv[2],16); depth=int(sys.argv[3]) if len(sys.argv)>3 else 4
  kids={}
  for (c,p),n in E.items(): kids.setdefault(p,[]).append((c,n))
  seen=set()
  def show(f,d):
    if d>depth: return
    for c,n in sorted(kids.get(f,[])):
      print('  '*d+'%08X x%d sz%X'%(c,n,names.get(c,0)))
      if c not in seen: seen.add(c); show(c,d+1)
  show(root,0)
