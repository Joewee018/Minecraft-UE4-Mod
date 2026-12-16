from pathlib import Path
from struct import unpack_from,iter_unpack
import math,json
root=Path(__file__).resolve().parents[1]
d=root/'Unreal/Content/Lapidary'
names=(d/'blocks.txt').read_text().splitlines()
assert len(set(names))==148 and len(names)==150
fixture=(root/'Bridge/src/main/java/crb/Fixtures.java').read_text().split('Block[] samples={')[-1].split('};')[0]
second=(root/'Bridge/src/main/java/crb/Fixtures.java').read_text().split('if(second)samples=new Block[]{')[-1].split('};')[0]
third=(root/'Bridge/src/main/java/crb/Fixtures.java').read_text().split('if(a.kind==Kind.GALLERY3)samples=new Block[]{')[-1].split('};')[0]
assert [v.strip().split('.')[-1].lower() for v in (fixture+','+second+','+third).split(',')]==names
buf=(d/'blocks.bin').read_bytes()
pos=0;report={}
for idx,name in enumerate(names):
    n,=unpack_from('<i',buf,pos)
    pos+=4
    assert 0<n<=18000
    low=[100]*3;high=[-100]*3;finishes=set()
    page=set()
    for tri in iter_unpack('<9f4B',buf[pos:pos+n*40]):
        assert all(math.isfinite(v) and abs(v)<80 for v in tri[:9]),name
        assert 0<tri[-1]<=100
        finishes.add(tri[-1])
        if name=='enchanting_table' and tri[-1]==73:
            assert all(0<=y<=32 for y in tri[1:9:3])
            page.update(tri[1:9:3])
        for j in range(3):
            low[j]=min(low[j],*tri[j:9:3]);high[j]=max(high[j],*tri[j:9:3])
    assert min(high)>47 and max(low)<-47 if idx<50 else min(b-a for a,b in zip(low,high))>=10
    if name=='enchanting_table':
        assert set(range(69,74))<=finishes and set(range(0,33,2))<=page
    if name=='sticky_piston':
        assert low[2]<=-49 and high[2]>=49
    pos+=n*40
    report[str(idx+201 if idx>=100 else idx+151 if idx>=50 else idx+1)+"_"+name]=dict(triangles=n,finish=sorted(finishes),spanCm=[round(b-a,1) for a,b in zip(low,high)])
assert pos==len(buf)
print(json.dumps(report,indent=1))
