"""Build the Survival game's pixel-aligned atlas. Run on Windows with Pillow and NumPy."""
from pathlib import Path
import math, random
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
random.seed(782)
K=5
W,H=316*K,244*K
canvas=Image.new("RGBA",(W,H))
d=ImageDraw.Draw(canvas)
def xy(x,y):return round(K*x),round(K*y)
def line(points,c,t=.3):
 d.line([xy(*p) for p in points],fill='#'+c,width=max(1,round(K*t)),joint='curve')
def poly(points,c):
 d.polygon([xy(*p) for p in points],fill='#'+c)
def box(x,y,w,h,c):d.rectangle([xy(x,y),xy(x+w,y+h)],fill='#'+c)
def border(x,y,w,h,c,t=.25):line([(x,y),(x+w,y),(x+w,y+h),(x,y+h),(x,y)],c,t)
def diamond(x,y,a,b,bright='dfb36c',base='875530'):
 poly([(x-a,y),(x,y-b),(x+a,y),(x,y+b)],'07080b')
 poly([(x-a*.89,y),(x,y-b*.9),(x+a*.89,y),(x,y+b*.9)],base)
 poly([(x-a*.89,y),(x,y-b*.9),(x+a*.87,y),(x,y-.23*b)],bright)
 poly([(x-a*.8,y),(x,y+b*.8),(x,y)],'432725')
 line([(x-a*.63,y),(x,y-b*.66)],'fff1c3',.22)
def title(x,y,label,size,space=.8):
 font=ImageFont.truetype("C:/Windows/Fonts/georgia.ttf",round(size*K))
 offset=x*K-(sum(font.getlength(c) for c in label)+space*K*(len(label)-1))/2
 for c in label:
  d.text((offset+1,y*K+2),c,anchor='lm',font=font,fill='#060408',stroke_width=2,stroke_fill='#060408')
  d.text((offset,y*K),c,anchor='lm',font=font,fill='#f4dbab')
  offset+=font.getlength(c)+space*K
def wire(p,w=1):
 line(p,'070609',w+.55);line(p,'765238',w)
 line([(x,y-.16) for x,y in p],'e2c38c',w*.33)
def curl(x,y,a,b,turn=1):
 p=[]
 for k in range(62):
  t=k/61
  p.append((x+a*(1-t*.93)*math.cos(t*8.4),y+turn*b*(1-t*.93)*math.sin(t*8.4)))
 wire(p,.75)
def feather(x,y,u,v,wide):
 l=math.hypot(u,v);a=-v/l*wide;b=u/l*wide
 p=[(x,y),(x+.28*u+a,y+.28*v+b),(x+u,y+v),(x+.38*u-a*.65,y+.38*v-b*.65)]
 poly(p,'614531');line(p+[p[0]],'100c0c',.5)
 line(p[:3],'dcba81',.4);line([(x,y),p[2]],'bb8953',.28)
def slot(x,y,w=18.4):
 # Inset square with a deep upper lip, pewter edge and worn copper corners.
 for i,c in enumerate(['080709','856746','332623','0e0d10','201d1e']):
  z=i*.25;box(x+z,y+z,w-2*z,w-2*z,c)
 line([(x+.7,y+w-.65),(x+w-.65,y+w-.65),(x+w-.65,y+.65)],'b29a73',.38)
 for j in range(7):box(x+1,y+1+j*.45,w-2,.46,['090909','0c0b0c','100e11','141215','171618','1c191b','201d1e'][j])
 for i in (0,w):
  for j in (0,w):diamond(x+i,y+j,.52,.52)
def corner(x,y,s,t):
 def p(a,b):return (x+s*a,y+t*b)
 for a,b in [(24,1),(1,24),(13,4),(4,13),(7,7)]:
  feather(*p(0,0),s*a,t*b,1.8)
 for a,b in [(11,3.6),(3.6,11)]:curl(*p(a,b),s*2.5,2.1,t)
 diamond(x,y,3.9,4.4);diamond(x,y,2.5,3.2,'ffd7a2','992c22')
 for n in (17,20,27):
  diamond(*p(n,0),1,.8);diamond(*p(0,n),.8,1)
def wing(x,y,s):
 for j in reversed(range(7)):
  feather(x+s*4,y+j*.72,s*(29-j*3.25),-9+1.85*j,2.25)
 wire([(x+s*a,y+b) for a,b in [(3,5),(6,-1),(10,-4),(19,-4),(26,-6),(35,-11)]],1.3)
 curl(x+s*10,y-.3,3.8*s,3.1)
 for j in range(4):diamond(x+s*(16+j*3),y-2-j*.55,.7,.8)
def crest(x,y):
 for s in (-1,1):wing(x,y,s)
 diamond(x,y,7.8,10.5);diamond(x,y,6.3,8.7,'caad75','242024')
 diamond(x,y,4.6,6.7,'d47e50','681a21');diamond(x,y,2.8,4.6,'e2ad79','a63220')
 for s in (-1,1):
  feather(x+s*3,y-2,s*5,-11,1.65)
  feather(x+s*2,y+4,s*3,6,1)
# Embossed iron and leather case
for inset,c in [(0,'090709'),(.5,'6f5945'),(.9,'d1af77'),(1.15,'352924'),(2.4,'141216'),(2.8,'8d7657'),(3.1,'171618')]:
 box(116+inset,15+inset,195-2*inset,154-2*inset,c)
for x in range(122,309,4):
 diamond(x,17,1,.66);diamond(x,167,1,.66)
for x in [118,309]:
 for y in range(20,165,4):diamond(x,y,.58,.93)
for x in (119,308):
 for y in (18,166):corner(x,y,1 if x==119 else -1,1 if y==18 else -1)
for i in range(36):
 a=i*math.pi/18
 line([(270+math.cos(a)*15,40+math.sin(a)*15),(270+math.cos(a+.48)*16,40+math.sin(a+.48)*16)],'55402b',.18)
for i in range(5):
 line([(270+math.cos(v*math.tau/5)*15,40+math.sin(v*math.tau/5)*15) for v in (i,i+2)],'675335',.2)
crest(213.5,14)
title(149,33,"CRAFTING",4.8,.7)
title(149,43,"2 \u00d7 2",4.1,1.1)
for i in range(4):slot(179.8+20*(i%2),20.8+19*(i//2))
wire([(222,40),(252,40)],.7)
for s in (-1,1):feather(251,40,-7,s*3,1.2)
diamond(234,40,3,2)
slot(260.8,30.8)
for i in range(36):
 slot(124.8+(i%9)*20,73.8+(i//9)*19 if i<27 else 141.8)
for x in [126,239]:
 wire([(x,67),(x+62,67)],.55)
 for n in [0,62]:diamond(x+n,67,1.4,1.4)
title(213.5,67,'INVENTORY',5.65,1.12)
title(213.5,135,'QUICK SLOTS',3.6,1.1)
for x in (125,238):wire([(x,135),(x+63,135)],.45)
# Transparent header over the world
title(58,16,'EQUIPMENT',7.5,1.18)
for s in (-1,1):
 wire([(58,23),(58+s*29,23),(58+s*39,21)],.55)
 feather(58+s*29,23,s*14,-4,1.2)
diamond(58,23,3.5,3.5)
# Hotbar, carved clasp and XP well
for x,y,w,h,c in [(62,211,192,29,'090809'),(63,212,190,27,'8f6c46'),(64,213,188,25,'271e19')]:box(x,y,w,h,c)
for i in range(9):slot(68+i*20,216,19)
# Track the cutouts before the gold filigree crosses into the item wells.
wells=np.array(canvas)
for x in [64,252]:
 for y in [213,237]:corner(x,y,1 if x==64 else -1,1 if y==213 else -1)
for i in range(37):diamond(68+5*i,237,.68,.45)
# A small jewel with room for the experience level
for side in (-1,1):
 feather(158+side*5,192,side*9,-6,1.8)
 feather(158+side*4,195,side*9,-3,1.65)
diamond(158,194,10,10)
diamond(158,194,8.7,8.7,'463320','261e17')
box(152.5,190,11,8,'261e17')
for s in (-1,1):
 x=158+s*53
 for j,c in enumerate(['100d0d','967145','3a2821','d0ac76','120e10']):
  box(x-40+j*.3,190+j*.3,80-j*.6,8-j*.6,c)


box(67,204,182,6,'100d0e');border(67,204,182,6,'9d8257',.45)
for x in (67,249):diamond(x,207,3,4)
def icon(x,rows,palette):
 for y,row in enumerate(rows):
  for i,c in enumerate(row):
   if c!='.':box(x+i,188.7+y,1,1,palette[int(c)])
icon(58,['.0000.0000.','01221012210','02321221220','02122222210','01222222110','.012222110.','..0122110..','...01110...','....010....','.....0.....'],['170c0c','962426','e84a40','ffc8a2'])
icon(247,['.....0000..','....012210.','...01233210','..012322210','..012222210','..01122210.','...011110..','..040000...','00440......','0540.......','.00........'],['1b0f0b','843619','c86529','ffae55','ebcc94','fff3da'])
# Hammered grain, leather mottling, grazing highlights and scattered abrasions.
rng=np.random.default_rng(1724)
arr=np.asarray(canvas).copy()
v=arr[:,:,:3].astype(np.float32)
for k,gain in [(1,.064),(3,.066),(14,.065),(42,.076)]:
 a=rng.normal(128,gain*128,(H//k,W//k)).clip(0,255).astype('uint8')
 v*=np.array(Image.fromarray(a).resize((W,H),Image.Resampling.BICUBIC),dtype='f')[:,:,None]/128
y,x=np.mgrid[:H,:W]
v*=(.86+.25*np.sin(x*.013+y*.009)**4+.17*np.cos(x*.005-y*.014)**8)[:,:,None]
arr[:,:,:3]=v.clip(0,255).astype('uint8')
out=Path(__file__).resolve().parents[1]/'Bridge/src/main/resources/assets/crb/textures/gui/forge.png'
out.parent.mkdir(parents=True,exist_ok=True)
# Repeat the raised rails as an alpha overlay for the final HUD pass.
rim=arr[208*K:].copy()
mask=np.any(np.asarray(canvas)[208*K:]!=wells[208*K:],axis=2)
for i in range(9):
 x=(69+i*20)*K
 opening=rim[9*K:26*K,x:x+17*K,3]
 opening[~mask[9*K:26*K,x:x+17*K]]=0
Image.fromarray(np.concatenate([arr,rim])).save(out)
