"""Image regression check for the three superflat gallery camera paths.
Requires Pillow. The sky is never expected below 55 percent of frame height.
"""
import sys
from pathlib import Path
from PIL import Image
def sky_leak(path):
    with Image.open(path) as image:
        w,h=image.size
        thumb=image.convert('RGB').crop((0,int(h*.55),w,int(h*.79))).resize((400,92),Image.Resampling.NEAREST)
        samples=list(thumb.get_flattened_data() if hasattr(thumb,"get_flattened_data") else thumb.getdata())
        # A hole exposes a continuous patch of sky. Reject isolated glints on ice.
        sky=[b>=229 and b-r>=46 and 9<=b-g<=66 and r>=138 and g>=171 for r,g,b in samples]
        return sum(sky[i] and sky[i+1] and sky[i+400] and sky[i+401]
                   for i in range(len(sky)-401) if i%400!=399)/len(samples)
if __name__=='__main__':
    for folder in sys.argv[1:]:
        captures=[Path(folder)/f'{kind}{i:02}.png' for kind,step in [('row',5),('block',1)] for i in range(1,51,step)]
        missing=[p.name for p in captures if not p.is_file()]
        if missing:sys.exit(f'Missing gallery captures in {folder}: {missing}')
        leaks=sorted([(sky_leak(p),p.name) for p in captures],reverse=True)
        print(Path(folder).name,len(captures),'captures,',sum(v>.001 for v,p in leaks),'suspect',[(p,round(v*100,3)) for v,p in leaks[:3]])
        if leaks[0][0]>.001:sys.exit(1)
