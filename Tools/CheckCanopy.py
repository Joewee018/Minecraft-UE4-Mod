"""Project shipped triangles along three directions, checking for open paths through each bush."""
from pathlib import Path
import struct, math, json
d=Path(__file__).resolve().parents[1]/'Unreal/Content/Lapidary'
raw=(d/'blocks.bin').read_bytes()
offset=0
report={}
for name in (d/'blocks.txt').read_text().splitlines():
    n,=struct.unpack_from('<i',raw,offset)
    start=offset+4
    offset=start+40*n
    if not name.endswith('_leaves'):continue
    result={}
    for angle,project in [('front',lambda x,y,z:(y,z)),('overhead',lambda x,y,z:(x,y)),('sun_45',lambda x,y,z:(x,(y+z)/math.sqrt(2)))]:
        # Scan the central 80 cm only so that light beside the cube cannot count.
        masks=[0]*160
        for tri in struct.iter_unpack('<9f4B',raw[start:offset]):
            a,b,c=[project(*tri[i:i+3]) for i in (0,3,6)]
            (x0,y0),(x1,y1),(x2,y2)=sorted([a,b,c],key=lambda pair:pair[1])
            for row in range(max(0,math.ceil(y0*2+79.5)),min(160,math.ceil(y2*2+79.5))):
                y=(row-79.5)*.5
                left=x0+(x2-x0)*(y-y0)/(y2-y0)
                right=x0+(x1-x0)*(y-y0)/(y1-y0) if y<y1 else x1+(x2-x1)*(y-y1)/(y2-y1)
                lo=max(0,math.ceil(min(left,right)*2+79.5))
                hi=min(160,math.ceil(max(left,right)*2+79.5))
                if hi>lo:masks[row]|=((1<<(hi-lo))-1)<<lo
        result[angle]=round(100*(1-sum(v.bit_count() for v in masks)/25600),2)
    report[name]=result
print(json.dumps(report,indent=2))
assert len(report)==8 and all(min(v.values())>0 for v in report.values())
