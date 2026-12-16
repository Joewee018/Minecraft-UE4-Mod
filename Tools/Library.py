"""Blender background builder. One editable mesh per registry name, centimetres."""
import bpy, math, random, struct, os
from mathutils import Vector as V
from pathlib import Path
from math import sin,cos,tau
root=Path(__file__).resolve().parents[1]
data=root/'Unreal/Content/Lapidary'
names=(data/'blocks.txt').read_text().splitlines()
palette="""70442d 815033 865131 704229 4d382e
797676 76716d a89f99 a25e4c c5c1b8
888783 403d42 686357 d8cbbd d9b477
bf5a28 837971 89808a e3ebfa 6fafd6
694327 422919 dfcfae 604124 59312a 39261f 6e312b 693441 91a337
b17a43 765030 e1c291 98663c c45e2a 51331f 803831 eca5a1
628328 254928 729445 47812f 86821a 3c611f 58712b ef93b5
67822d 211533 6c201d e4cea1 092329""".split()
wood="c68b4e a66935 edd2a7 ac7747 c65821 785036 aa5246 f7a4a3 d5be5d".split()
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
material=bpy.data.materials.new('Mineral and botanical pigment')
material.use_nodes=True
tree=material.node_tree
attr=tree.nodes.new('ShaderNodeVertexColor');attr.layer_name='Pigment'
tree.links.new(attr.outputs[0],tree.nodes.get('Principled BSDF').inputs['Base Color'])
tree.links.new(attr.outputs[1],tree.nodes.get('Principled BSDF').inputs['Roughness'])
rand=random.uniform
def rgb(h,m=1):
    if isinstance(h,str):h=bytes.fromhex(h)
    return tuple(max(1,min(255,round(c*m))) for c in h)
def poly(points,color,rough=78):
    if len(points)<3:return
    k=len(verts);verts.extend(points);faces.append(tuple(range(k,len(verts))))
    paint.append((*rgb(color),rough))
def local(u,v,h):
    return U*u+W*v+N*h
def plate(outline,tint,height,base=46,cut=.08,rough=78):
    # A recessed grout line, broken shoulder and sloped rim around each stone.
    n=len(outline)
    x=sum(a for a,b in outline)/n;y=sum(b for a,b in outline)/n
    rings=[]
    for j,(inset,z) in enumerate(((0,base),(.32*cut,height-.85),(cut,height))):
        ring=[local(a+(x-a)*inset,b+(y-b)*inset,z+(rand(-.24,.24) if j==2 else 0)) for a,b in outline]
        if j:
            for k in range(n):
                poly([rings[-1][k-1],rings[-1][k],ring[k],ring[k-1]],rgb(tint,rand(.48,.73) if j==1 else rand(.87,1.21)),rough)
        rings.append(ring)
    poly(rings[-1],tint,rough)
def rect(x,y,w,h):
    return [(x,y),(x+w,y),(x+w,y+h),(x,y+h)]
def cells(nx,ny,amount):
    pts=[(-50+100*(x+rand(.1,.9))/nx,-50+100*(y+rand(.1,.9))/ny*amount) for x in range(nx) for y in range(ny)]
    for a,b in pts:
        loop=rect(-50,-50,100,100*amount)
        for x,y in pts:
            if (x,y)==(a,b):continue
            def side(pt):return (pt[0]-(a+x)*.5)*(x-a)+(pt[1]-(b+y)*.5)*(y-b)
            out=[]
            for j,cur in enumerate(loop):
                prev=loop[j-1];s=side(prev);t=side(cur)
                if (s<0)!=(t<0):out.append(tuple(f+(g-f)*s/(s-t) for f,g in zip(prev,cur)))
                if t<=0:out.append(cur)
            loop=out
        yield a,b,loop
def sprig(start,direction,width,shade,rough=73):
    cross=direction.cross(U+N*.4).normalized()*width
    mid=start+direction*.43+N*width*.43
    tip=start+direction
    poly([start,mid-cross,tip,mid],shade,rough)
    poly([start,mid,tip,mid+cross],rgb(shade,.75),rough)
def bloom(pos):
    for j in range(6):
        a=tau*j/6
        sprig(pos,(U*cos(a)+W*sin(a))*2.5+N*.66,1.05,'f8f2d8',67)
    poly([pos+N*.85+U*cos(tau*k/6)+W*sin(tau*k/6) for k in range(6)],'ffb62e',45)
def rootlet(u,v,thick,length,shade):
    for j in range(8):
        x=u+rand(-3.2,3.2);y=v-length/8
        pos=local(u,v,50.2);end=local(x,y,50.3)
        for q in (-1,1):
            poly([pos+U*thick*q,pos+N*thick,end+N*thick*.84,end+U*thick*.84*q],rgb(shade,1 if q>0 else .59))
        u,v=x,y;thick*=.86
def twig(a,b,r):
    direction=(b-a).normalized()
    axis=direction.orthogonal().normalized()*r
    cross=direction.cross(axis)
    ring=[axis*cos(j*tau/4)+cross*sin(j*tau/4) for j in range(4)]
    for j in range(4):
        poly([a+ring[j-1],a+ring[j],b+ring[j]*.55,b+ring[j-1]*.55],rgb('654326',rand(.66,1.2)),86)
def canopy(i,c,face):
    # Open canopy. Stems fork out of the interior and carry folded, tapered leaf pairs.
    if face==5:return
    start=V((0,0,-39))
    if face==4:twig(V((0,0,-49)),V((0,0,15)),3.1)
    needle=i==38
    waxy=i in (40,43)
    count=4 if needle else 3
    for col in range(count):
        for row in range(3):
            u=-45+(col+rand(.25,.74))*90/count
            v=-46+(row+rand(.2,.8))*30
            hub=local(u*.72,v*.68,rand(21,32))
            twig(start.lerp(V((0,0,15)),(row+.35)/3 if face!=4 else .97),hub,rand(.82,1.32))
            for s in range(3 if needle else 4):
                angle=s*tau/(3 if needle else 4)+rand(-.64,.64)
                end=local(u+cos(angle)*rand(7,15),v+sin(angle)*rand(7,15),rand(40,49))
                if face!=4 and i in (40,43):end.z-=7
                twig(hub,end,.55)
                axis=(end-hub).normalized()
                lateral=axis.cross(W+.27*U).normalized()
                length=8.5 if needle else 12 if waxy else 9.7
                for j in range(8 if needle else 4):
                    for sign in (-1,1):
                        pos=hub.lerp(end,(j+rand(.13,.85))/(8 if needle else 4))
                        sweep=lateral*sign+axis*rand(.28,1.05)+N*rand(-.38,.48)-V((0,0,rand(.2,.94)))
                        blade=sweep.normalized()*length*rand(.75,1.42)
                        spread=blade.cross(V((.25,.21,1))+N*.28).normalized()*(
                            .65 if needle else rand(2.5,4.3) if i!=41 else rand(1.5,2.8))
                        ridge=pos+blade*.49+V((0,0,1.75))
                        tip=pos+blade
                        tint=rgb(c,rand(.66,1.41)*(.86+j*.056))
                        for side in (-1,1):
                            rim=ridge+spread*side-V((0,0,.88))
                            if needle:poly([pos,rim,tip],tint,56)
                            else:
                                edge=rim+blade*.22-spread*side*.28
                                poly([pos,rim,edge,tip,ridge],rgb(tint,.81 if side==1 else 1.),46 if waxy else 58)
                if i in (39,44) and rand(0,1)<(.38 if i==44 else .21):
                    bloom(end+N*1.2)
def build(i):
    global U,W,N
    c=palette[i]
    log=20<=i<=28
    leaf=37<=i<=44
    for face in range(6):
        N=V(((1,0,0),(0,1,0),(-1,0,0),(0,-1,0),(0,0,1),(0,0,-1))[face])
        U=V((0,0,1)).cross(N) if face<4 else V((1,0,0))
        W=N.cross(U)
        if leaf:
            canopy(i,c,face)
            continue
        # Solid dark interior closes cracks, including bevels at the cube corners.
        under={46:'572570',47:'ed3910',49:'047c88'}.get(i,rgb(c,.34))
        poly([local(a,b,47.6) for a,b in rect(-47.6,-47.6,95.2,95.2)],under,88)
        if face==5:
            plate(rect(-49.8,-49.8,99.6,99.6),c,50,cut=.035);continue
        if log and face==4:
            plate(rect(-50,-50,100,100),wood[i-20],50,cut=.045,rough=64)
        elif log:
            n=12 if i==28 else 9 if i!=22 else 5
            for x in range(n):
                y=-50
                while y<49:
                    h=min(50-y,rand(12,38) if i==22 else rand(32,94))
                    plate(rect(x*100/n-50,y,100/n,h),rgb(c,rand(.69,1.34)),rand(49.2,51),cut=.14 if i!=22 else .06,rough=60)
                    y+=h
            if i in (26,20,23):
                for j in range(4):rootlet(rand(-43,43),49,rand(2,5),rand(39,93),'79392a' if i==26 else '66712c')
            if i==27:
                for j in range(13):
                    u,v=rand(-47,47),rand(10,48)
                    for k in range(5):
                        a=k*tau/5
                        sprig(local(u,v,52),U*cos(a)*5+W*sin(a)*5+N*1.4,1.9,'ffa3c1')
        elif 29<=i<=36:
            for j in range(4):
                lo=-50+j*25
                cut=rand(-29,30) if (j+face)%3==0 else 50
                for a,b in ((-50,cut),(cut,50)):
                    if a>=b:continue
                    plate(rect(a,lo,b-a,25),rgb(c,rand(.84,1.12)),49.96,cut=.055,rough=59)
                    for x in (a+4,b-4):
                        poly([local(x+1.18*cos(k*tau/7),lo+6+1.18*sin(k*tau/7),50.32) for k in range(7)],'554941',32)
        else:
            dense=i in (0,1,2,3,4,16,45)
            count={5:2,6:4,7:1,11:3,13:4,14:2,15:2,18:1,19:2,46:3,47:4,48:5,49:3}.get(i,6 if dense else 3)
            layers={11:6,5:2,14:4,15:4,16:6}.get(i,count)
            finish={4:23,7:44,13:36,18:61,19:13,46:17,49:35}.get(i,83)
            if i==5:
                # Squared quarry courses, two staggered joints per face.
                for row in range(2):
                    x=rand(-25,25)
                    for start,stop in ((-50,x),(x,50)):
                        plate(rect(start,row*50-50,stop-start,50),rgb(c,rand(.93,1.12)),50,cut=.064)
                continue
            for a,b,loop in cells(count,layers,1):
                tint=rgb(c,rand(.63,1.27) if dense or i in (6,12,13) else rand(.86,1.12))
                if i==16:tint=rgb(random.choice(['635954','867465','7b8187','55483d','ada194']),rand(.8,1.1))
                if i in (0,45) and (face==4 or b>31+rand(-10,10)):tint=rgb('647a29',rand(.6,1.32))
                cut=.21 if dense or i==6 else .025 if i in (7,18,19) else .076
                if i in (0,1,2,3,4,16,45,6):
                    loop=[(a+(x-a)*.98,b+(y-b)*.98) for x,y in loop]
                    midpoints=[]
                    for k,(x,y) in enumerate(loop):
                        px,py=loop[k-1]
                        midpoints.extend([(px*.16+x*.84,py*.16+y*.84),(x*.87+loop[(k+1)%len(loop)][0]*.13,y*.87+loop[(k+1)%len(loop)][1]*.13)])
                    loop=midpoints
                plate(loop,tint,rand(48.7,52.4) if dense or i in (6,12,13) else 50,cut=cut,rough=finish)
            if i in (0,45):
                for j in range(330 if face==4 else 112):
                    a,b=rand(-49,49),rand(-48,48) if face==4 else rand(38,50)
                    delta=U*rand(-4,4)+W*rand(-4,4)+N*rand(4,12) if face==4 else -W*rand(6,20)+N*rand(1,5)
                    sprig(local(a,b,49),delta,rand(.52,1.92),rgb('849630',rand(.46,1.42)))
                if face==4:
                    for j in range(15):bloom(local(rand(-46,46),rand(-46,46),rand(54,58)))
            if i==3 and face<4:
                for j in range(10):rootlet(-45+j*10,50,rand(2,6),rand(52,96),'98663a')
            if i==49:
                for j in range(8):
                    x,y=rand(-43,43),rand(-43,43)
                    plate([(x+cos(k*tau/6)*2,y+sin(k*tau/6)*5) for k in range(6)],'24dfef',51.6,cut=.5,rough=19)
# Sheet 201-250. Front is local -X (towards the player), depth increases away.
def frame(face):
    global U,W,N
    N=V(((1,0,0),(0,1,0),(-1,0,0),(0,-1,0),(0,0,1),(0,0,-1))[face])
    U=V((0,0,1)).cross(N) if face<4 else V((1,0,0))
    W=N.cross(U)
def box(x,y,z,sx,sy,sz,tint,finish=68,bevel=1):
    # x is horizontal across the front, y runs into the block
    center=V((y,x,z))
    for face in range(6):
        frame(face)
        w,h,d=[(sx,sz,sy),(sy,sz,sx),(sy,sx,sz)][face%2 if face<4 else 2]
        a=min(bevel,w*.2,h*.2,d*.2)
        p=[center+local(i,j,d*.5) for i,j in rect(-w*.5+a,-h*.5+a,w-2*a,h-2*a)]
        poly(p,tint,finish)
        if not a:continue
        q=[center+local(i,j,d*.5-a) for i,j in rect(-w*.5,-h*.5,w,h)]
        for k in range(4):poly([q[k-1],q[k],p[k],p[k-1]],rgb(tint,1.11 if k%2 else .92),finish)
def rod(a,b,radius,hue,finish=51,n=10):
    a=V(a);b=V(b);ax=(b-a).normalized()
    t=ax.orthogonal().normalized()*radius
    v=ax.cross(t)
    loop=[t*cos(j*tau/n)+v*sin(j*tau/n) for j in range(n)]
    for j in range(n):
        poly([a+loop[j-1],a+loop[j],b+loop[j],b+loop[j-1]],rgb(hue,.96+sin(j)*.09),finish)
    poly([a+p for p in reversed(loop)],hue,finish)
    poly([b+p for p in loop],hue,finish)
def rim(z,w,d,h,c,r=52,t=5):
    for k in (-1,1):
        box(0,k*(d-t)*.5,z,w,t,h,c,r)
        box(k*(w-t)*.5,0,z,t,d-t*2,h,c,r)
def fasteners(width,z):
    for x in (-width,width):rod((-50,x,z),(-52,x,z),1.55,'bcb09b',27,6)
def book(z,length):
    box(0,0,z,length,33,3,'68251b',56)
    for side in (-1,1):
        for page in range(7):
            p=z+2+page*.92
            edge=side*length*.46
            poly([V((x,y,p+(3+page*.63)*abs(y/edge))) for x,y in ((-15,0),(-15,edge),(15,edge),(15,0))],'efd192' if page==6 else 'b99761',74)
        for j in range(8):
            a=rand(.53,.88)
            x=-11+j*3
            poly([V((v,u*edge,z+7.65+6.78*u)) for v,u in ((x,.14),(x,a),(x+.66,a),(x+.66,.14))],'76512d')
def lode(i,host,gem):
    # Clip both rock and ore from a single warped 3D mineral field. Shared edge samples
    # give every vein the same thickness and elevation on both sides of the corner.
    seed=i*1.317
    n=V((cos(seed),sin(seed),.63+.35*sin(seed*4))).normalized()
    m=V((sin(seed),-cos(seed),.33)).normalized()
    cache={}
    def sample(p):
        key=tuple(round(t,3) for t in p)
        if key in cache:return cache[key]
        x,y,z=key
        wave=sin(.105*x+.086*y+seed)+.56*sin(.178*y-.153*z)+.36*cos(.207*x+.29*z)
        grain=sin(13.78*x+52.38*y+18.45*z+seed)
        d=p.dot(n)+5.2*wave+grain*2.5
        cross=p.dot(m)+wave*4+grain+11
        richness=sin(.112*y+.165*z+seed)+.65*cos(.19*x-.12*z)+.63*grain
        thickness=(4.4 if i<4 else 2.9)+2.65*richness
        v=max(thickness-abs(d-6),.62*thickness-abs(d+36),.54*thickness-abs(cross)-abs(d)*.027)
        if i<4:v=max(v,.74*thickness-abs(cross-38))
        # Stone slumps into a narrow selvage. Ore extrudes only in rich pockets.
        h=.79*wave+grain*.78-2.85*math.exp(-abs(v)*.54)+min(max(v,0),4)*.42
        core=V(tuple(min(45,max(-45,t)) for t in p))
        q=core+(p-core).normalized()*(5+h)
        cache[key]=(q,v)
        return q,v
    def fragment(tri):
        for mineral in (False,True):
            loop=[]
            for j,(p,a) in enumerate(tri):
                prev,b=tri[j-1]
                if (a>0)!=(b>0):
                    hit=prev.lerp(p,b/(b-a))
                    loop.append(hit-hit.normalized()*1.08)
                if (a>0)==mineral:loop.append(p)
            if len(loop)<3:continue
            mid=sum(loop,V((0,0,0)))/len(loop)
            x,y,z=mid
            if mineral:
                colour=gem
                if i==2 and sin(.086*x+.14*z-.1*y)>.4:colour='58ac8c'
                strength=.9+.22*sin(.17*x+.085*z)+rand(-.17,.24)
                finish=rand(14,34) if i!=14 else rand(38,56)
            else:
                colour=host
                strength=.96+.12*sin(z*.43+.67*sin(x*.14)+y*.06)+rand(-.105,.105)
                if max(pt[1] for pt in tri)>0:strength*=.68
                finish=rand(65,86)
            poly(loop,rgb(colour,strength),round(finish))
    for face in range(6):
        frame(face)
        size=14
        grid=[[sample(local(100*a/size-50,100*b/size-50,50)) for a in range(size+1)] for b in range(size+1)]
        for j in range(size):
            for k in range(size):
                quad=[grid[j][k],grid[j][k+1],grid[j+1][k+1],grid[j+1][k]]
                if (k+j)%2:quad=quad[1:]+quad[:1]
                fragment(quad[:3]);fragment([quad[2],quad[3],quad[0]])
    if i==7:
        for p,v in cache.values():
            if v<2.76 or rand(0,1)>.38:continue
            vec=p.normalized()
            rod(p-vec*3,p+vec*rand(3,10),rand(1.6,3.1),'bc81ec',17,5)

def pumpkin(i):
    # Polar fluting, dimpled shoulders, scalloped lip on carved cuts.
    n=104; m=42
    def skin(j,k):
        t=tau*j/n
        a=math.pi*k/m
        rr=47*(sin(a)**.69)*(1-.096*((1+cos(10*t+.34*sin(a*2)))*.5)**2)
        z=-7-42*cos(a)+(1 if k<m/2 else -1)*10*abs(cos(a))**14
        return V((-rr*cos(t),rr*sin(t),z))
    def hole(j,k):
        if i==25:return False
        p=skin(j+.5,k+.5);x=abs(p.y);y=p.z+7
        return p.x<-20 and ((4<y<22 and abs(x-18)<(22-y)*.6) or (-6<y<3 and x<(4-y)*.56) or
            (x<32 and -24+.015*x*x<y<-12+.014*x*x and not (8<x<14 and y>-16) and not (18<x<24 and y<-14)))
    for k in range(m):
        for j in range(n):
            corners=[skin(j,k),skin(j+1,k),skin(j+1,k+1),skin(j,k+1)]
            if hole(j,k):
                inner=[p*.82 for p in corners]
                poly(inner,'ffce4b' if i==27 else '1b0b06',47)
                for l,(dj,dk) in enumerate(((0,-1),(1,0),(0,1),(-1,0))):
                    if not hole(j+dj,k+dk):
                        h=(l+1)%4
                        poly([corners[l],corners[h],inner[h],inner[l]],'ec8524' if i==27 else '713110')
                continue
            shade=.88-.16*cos(10*tau*(j+.5)/n)+rand(-.035,.035)
            poly(corners,rgb('ed7314',shade),49)
    for j in range(9):
        t=j*tau/9
        rod((0,0,26),(16*cos(t),16*sin(t),30),2.1,'645027',74,5)
    points=[(0,0,24),(1,0,33),(5,1,40),(7,5,46)]
    for j in range(3):rod(points[j],points[j+1],6-j,'76552b',71,8)
def piston():
    # Short exposed stroke with a turned brass gland, polished ram and ties.
    box(0,0,-30,98,98,40,'383638',57,2)
    for z in (-46,-12):rim(z,100,100,8,'25222a',33,7)
    for k in (-1,1):
        for j in range(5):
            c=rgb('706d68',rand(.7,1.2))
            box(j*17-34,k*48,-29,16,4,25,c,66)
            box(k*48,j*17-34,-29,4,16,25,c,66)
        for y in (-40,40):
            box(40*k,y,-29,13,14,42,'a66c31')
            rod((40*k,y,-10),(40*k,y,27),4,'bbb9ad',21)
            for z in (-9,20):rod((40*k,y,z),(40*k,y,z+6),6,'67553f',35,8)
    for z,h,r,c in [(-10,6,37,'252329'),(-4,5,32,'ae7432'),(1,3,25,'38323a'),(4,17,19,'d5d7d0'),(21,5,26,'836343')]:
        rod((0,0,z),(0,0,z+h),r,c,21,32)
    box(0,0,26,99,99,7,'393439',34)
    for j in range(4):
        box(0,(j-1.5)*24.7,36,99,24.5,15,rgb('daad64',rand(.78,1.06)))
    for k in (-38,38):
        box(k,0,36,10,101,17,'a9a499',28)
        for y in (-38,38):rod((y,k,43),(y,k,47),3,'3b3c3d',28,6)
    rim(44,99,99,4,'f1c684',46,6)
    box(0,0,45,86,86,6,'467421',18)
    # Continuous slime pad with a raised, irregular meniscus.
    def gel(x,y):
        return V((x,y,48.7+1.55*sin(x*.11+cos(y*.12))*cos(y*.17)+1.2*(max(abs(x),abs(y))/43)**8))
    for i in range(16):
        for j in range(16):
            a,b,c,d=[gel((i+x-8)*5.375,(j+y-8)*5.375) for x,y in [(0,0),(1,0),(1,1),(0,1)]]
            col=rgb('8fc646',.94+.12*sin(i*.75)*cos(j*.55))
            poly([a,b,c,d],col,13)
            for p,q,edge in [(a,b,j==0),(b,c,i==15),(c,d,j==15),(d,a,i==0)]:
                if edge:poly([q,p,V((p.x,p.y,45)),V((q.x,q.y,45))],'72a339',16)

def bench():
    box(0,0,-4,94,94,91,'472618')
    for k in (-1,1):
        for j in range(5):
            c=rgb('bb8046',rand(.77,1.14))
            box(j*15-30,k*46,-5,14.9,4,70,c)
            box(k*46,j*15-30,-5,4,14.9,70,c)
        for y in (-41,41):
            box(k*41,y,-6,15,15,86,'60301e')
            for z in (-41,31):box(k*41,y,z,17,17,10,'352e2e',29)
    rim(-45,98,98,10,'683c24')
    rim(32,98,98,10,'804522')
    box(0,0,42,100,100,11,'351814')
    rim(46,100,100,8,'964728',55,10)
    for i in (-1,0,1):
        for j in (-1,0,1):
            box(i*26,j*26,48,23,23,4,rgb('db8848',rand(.89,1.1)),62,.65)
        for k in (-45,45):
            rod((k,i*39,49),(k,i*39,51),2,'d89c45',25,8)
    # Forged hammer, saw and chisel hang on the front apron.
    for x in (-24,0,24):
        box(x,-50,16,9,5,11,'75371e')
        rod((-51,x,-29),(-51,x,19),3,'e2aa68',57)
    box(-24,-52,18,21,8,11,'a9a7a1',29)
    box(-32,-52,18,6,10,14,'656268',26)
    box(0,-52,15,14,7,11,'64311b')
    box(0,-52,-9,11,5,38,'d0cec2',28)
    for n in range(10):poly([V((-55,x,z-n*3.7)) for x,z in [(5,9),(9,6),(5,5)]],'bbb7ae',31)
    box(24,-52,-14,7,6,31,'959799',28)
    box(24,-52,5,9,8,6,'d9a143',26)
    for k in (-1,1):
        for y in (-19,19):
            rod((y,k*50,-27),(y,k*50,20),3.4,'e2b471')
            box(y,k*50,17,22,6,11,'969693',30)
    for z in (-41,31):fasteners(41,z)

def kiln():
    # Recessed firebox, voussoirs and ash grate. The back wall stops behind the mouth.
    box(0,10,0,98,78,98,'434042',83)
    for x in (-42,42):box(x,-34,0,15,30,98,'625e5c',76)
    for j in range(4):
        for k in (-49,49):
            for i in range(3):box(k,i*32-32,24*j-36,2,31.8,23.6,rgb('706d68',rand(.76,1.1)),80)
        for i in range(3):box(i*32-32,j*24-36,48,31.6,23.5,4,rgb('817d7a',rand(.78,1.08)),77)
    for z,h in [(-44,12),(-17,9),(42,13)]:
        for x in (-24,24):box(x,-36,z,47.8,27,h,rgb('797470',rand(.78,1.1)),77,1.4)
    box(0,-30,-4,69,4,73,'0f0c10')
    box(0,-39,-13,69,22,4,'27201e')
    for x in range(-30,31,10):box(x,-42,-30,4,6,16,'393536',39)
    for x in (-31,31):box(x,-42,-4,9,17,17,'8d8580')
    for i in range(11):
        def corner(t,r,depth):return V((depth,r*cos(t),3+.75*r*sin(t)))
        a=i*math.pi/11+.009;b=(i+1)*math.pi/11-.009
        p=[corner(t,r,-50) for t,r in [(a,27),(a,41),(b,41),(b,27)]]
        q=[v+V((17,0,0)) for v in p]
        poly(p,rgb('958d83',rand(.8,1.13)),80)
        for j in range(4):poly([p[j-1],p[j],q[j],q[j-1]],'534d49')
    for k in (-1,1):
        for j in range(3):box(k*(18+j*6),-39,33-j*3,12,16,6+j*6,'696361')
    for j in range(9):box(-24+j*6,-40,-9,6,8,rand(3,7),random.choice(['30272a','423635','272326']))
    box(0,-50,-16,77,6,5,'494143',37)
    box(0,-50,-39,77,5,4,'363237',34)

def altar():
    gold='b48a50'
    box(0,0,-14,95,95,67,'251732',29,3)
    rim(-44,100,100,11,'392744',32,9)
    rim(-36,97,97,3,gold,25)
    rim(10,99,99,5,'623058',35)
    rim(14,99,99,3,gold,21)
    box(0,0,20,99,99,9,'691c26',67)
    rim(24,88,88,2,gold,28,2)
    for x in (-40,40):
        for y in (-40,40):
            box(x,y,16,20,20,22,'a26b31',26)
            box(x,y,20,17,17,19,'70515e',17,3)
            box(x,y,30,9,9,2,'d09b62',16)
    for side in range(4):
        frame(side)
        def stroke(x,z,u,v,c):
            rod(local(x,z,48.5),local(u,v,48.5),1.18,c,19,6)
        for j in range(-2,3):
            x=j*16
            stroke(x,-22,x,0,gold)
            stroke(x,-2,x+6,-8,'ceb787')
            stroke(x+6,-8,x,-14,'ceb787')
            stroke(x,-13,x-5,-9 if j%2 else -18,'b26c55')
    for r in (25,30):
        for j in range(32):
            a=j*tau/32;b=a+.18
            rod((r*cos(a),r*sin(a),25),(r*cos(b),r*sin(b),25),.66,gold,28,5)
    # Finishes 69..72 mark the bound volume. 73 is a subdivided turning leaf.
    box(0,0,43,72,45,4,'69182a',69)
    rod((-24,0,45),(24,0,45),3.5,gold,70)
    for k in (-1,1):
        box(k*34,0,45,3,45,3,gold,70)
        for x in (-20,20):box(k*31,x,45,9,5,3,gold,70)
        for n in range(6):
            edge=(34-.4*n)*k
            poly([V((x,y,46+n*.8+(3+n*.58)*abs(y/edge))) for x,y in ((-20,0),(-20,edge),(20,edge),(20,0))],'e1cfaa' if n==5 else 'bc905d',71)
        for j in range(10):
            x=-16+j*3.4
            for a,b in ((3,rand(10,14)),(16,rand(21,29))):
                poly([V((v,k*u,50.22+5.9*u/32)) for v,u in ((x,a),(x,b),(x+.85,b),(x+.85,a))],'731d26' if j==0 else '56342f',72)
    for j in range(16):
        y=j*2
        poly([V((x,t,51+.185*t)) for x,t in ((-20,y),(-20,y+2),(20,y+2),(20,y))],'fff2c2',73)
        if 1<j<14 and j!=7:
            for x in range(-16,16,4):
                poly([V((v,t,51.12+.185*t)) for v,t in ((x,y),(x,y+2),(x+.8,y+2),(x+.8,y))],'784233',73)

def sheet3(i):
    if i<=10:
        colour='1c191b f1ae87 d38248 ffbf17 eb2419 2864d2 28e776 5df3ff d2713d d391ff'.split()[i-1]
        return lode(2 if i in (3,9) else 7 if i==10 else 14 if i==1 else i+27,
                    '827c77' if i<9 else '3e3a3f' if i==9 else '713da2',colour)
    if i==39:return lode(39,'292431','ffc32e')
    c=('716b62 827c75 727265 766d68 76706b 39353d 434147 48444c 393640 4f4b50 '
       'a84e36 ddb479 d6b474 e1c590 bc5625 518d80 528e85 21433e bbfaeb f4b74f '
       'ede4d6 e1d8c9 e7dccf ddd3c8 cdb596 504a51 625e61 2c2930 2b2630 39323e '
       '401b26 8f2021 632431 562625 261631 b56541 976957 508679 478973 b96547').split()[i-11]
    box(0,0,0,96,96,96,'ff7111' if i==44 else '843ec6' if i==45 else rgb(c,.43),82)
    for face in range(6):
        frame(face)
        if i in (11,16,26,30,38,44,45):
            for x,y,loop in cells(4,4,1):
                plate(loop,rgb(c,rand(.62,1.31)),rand(49,51),cut=.18,rough=27 if i==45 else 76)
        elif i in (12,13,14,18,19,21,27,28,32,40,41,42,50):
            rows=4 if i in (18,19,21,40,41,42) else 2
            for j in range(rows):
                x=-50
                while x<49:
                    width=min(100/rows*(1 if i in (28,50) or (j%2 and x==-50) else 2),50-x)
                    plate(rect(x,-50+100*j/rows,width,100/rows),rgb(c,rand(.78,1.18)),rand(49.5,50.2),cut=.089,rough=38 if i==50 else 74)
                    x+=width
            if i in (14,19):
                for j in range(3):rootlet(rand(-40,40),49,rand(1,2),rand(20,69),'21191a')
        elif i in (34,36,37) and face<4:
            for j in range(9):plate(rect(-50+j*100/9,-50,100/9,100),rgb(c,rand(.74,1.23)),rand(49,51),cut=.08)
        else:
            plate(rect(-50,-50,100,100),c,50,cut=.064,rough=32 if i>=46 or i in (17,29,31,37) else 62)
            if i in (15,20,23,29,33,35,43):
                for j in range(3):
                    t=46-j*10
                    hue=rgb(c,[.67,1.09,.55][j])
                    for x,y,w,h in [(-t,-t,t*2,6),(-t,t-6,t*2,6),(-t,-t,6,t*2),(t-6,-t,6,t*2)]:
                        plate(rect(x,y,w,h),hue,51.1,49,.073)
                if i in (20,23,43):
                    for x in (-13,13):plate(rect(x-7,-4,14,14),rgb(c,.32),51)
                    plate(rect(-9,-18,18,8),rgb(c,.33),51)
            if i>=46:
                for x in (-43,43):
                    for y in (-43,43):
                        plate([(x+cos(k*tau/8)*2.2,y+sin(k*tau/8)*2.2) for k in range(8)],rgb(c,.62),51,49,.32,22)
        if i in (11,13):
            for j in range(43):
                x,y=rand(-46,46),rand(-41,48)
                if sin(.094*x)+cos(.081*y)<.14:continue
                sprig(local(x,y,51),U*rand(-3,3)-W*rand(4,12)+N*3,rand(2,4),random.choice(['60842b','758b32','485b1e']))

def sheet2(i):
    if 25<=i<=27:return pumpkin(i)
    if i==50:return piston()
    if i==28:
        box(0,0,-47,35,35,6,'72331f')
        rim(-32,36,36,30,'a44f33',78,4)
        rim(-16,41,41,7,'bf6a45',67,6)
        return
    metal='413b3b';gold='d59439';wooden='965324';dark='231f23';iron='918887'
    if i<=14:
        host=['605044','655948','5f5451','601b21','77211b','472921','241a31'][i-1] if i<=7 else '38343d'
        gem=['e7bf9c','f88242','ffca26','ffe2c3','ffbd20','bf8866','be6eff','22e9ff','2be265','345df5','ff2420','ffb322','ecad8c','19151b'][i-1]
        if i!=6:return lode(i,host,gem)
        box(0,0,0,97,97,97,rgb(host,.41),86)
        for face in range(6):
            frame(face)
            for _,_,loop in cells(3,3,1):
                plate(loop,rgb(host,rand(.68,1.29)),49.7,cut=.075,rough=73)
            if i==6:
                for k in range(5):
                    t=46-k*9
                    for x,y,w,h in [(-t,-t,2*t,4),(-t,t-4,2*t,4),(-t,-t,4,2*t),(t-4,-t,4,2*t)]:
                        plate(rect(x,y,w,h),rgb(gem,rand(.65,1.2)),50.9,49.2,.08,41)
                continue
    elif i<=18:
        box(0,0,0,99.9,99.9,99.9,['f6f4fa','bedfff','649cd7','2d80ce'][i-15],67 if i==15 else 15,1.55)
    elif i<=20:
        d=99 if i==19 else 12
        box(0,0,0,99,d,99,'6ba6ac',8,.74)
        for z in (-49,49):rim(z,100,d+1,2.4,'d0eeeb',16,2.2)
        for x in (-49,49):
            for y in (-d*.5,d*.5):box(x,y,0,2.3,1.8,98,'acdddf',14,.27)
    elif i<=27:
        hue=['d99926','a26826','42751a','62861d','dd6311','db6314','fb7b13'][i-21]
        width=44 if i==23 else 50
        box(0,0,0,width*2-3,width*2-3,98,rgb(hue,.55))
        for face in range(4):
            frame(face);n=28 if i<=22 else 9
            for k in range(n):
                w=2*width/n
                plate(rect(-width+k*w,-49,w,98),rgb(hue,rand(.72,1.25)),width+rand(-.5,.55),width-3,.09,69)
            if i==23:
                for k in range(17):
                    x=rand(-41,41);z=rand(-43,43)
                    poly([local(x-1,z,44),local(x+1,z,44),local(x,z+3,49)],'e1d694')
        frame(4)
        if i<=22:
            for x in range(10):
                for y in range(10):plate(rect(-50+x*10,-50+y*10,10,10),rgb(hue,rand(.67,1.3)),50,48,.25)
            if i==21:
                for z in (-28,28):rim(z,102,102,6,'873425')
        else:
            for k in range(16):
                a=k*tau/16;b=a+tau/16
                def end(t):return (width*cos(t)/max(abs(cos(t)),abs(sin(t))),width*sin(t)/max(abs(cos(t)),abs(sin(t))))
                plate([(0,0),end(a),end(b)],rgb(hue,rand(.88,1.19)),50,48,.04)
            if i>=25:box(0,0,52,12,11,6,'75542b')
        if i>=26:
            col='ffdd58' if i==27 else '20100c'
            for x in (-22,22):box(x,-50.8,11,22,2,22,col)
            box(0,-50.8,-19,68,2,13,col)
            for x in (-19,19):box(x,-52,-13,9,2,8,hue)
    elif i<=29:
        w=36 if i==28 else 76
        box(0,0,-45,w,w,10,'733423')
        rim(-11,w,w,66,'ae5538',73,5)
        rim(22,w+2,w+2,6,'cf7950',68,7)
        rim(31,w*.65,w*.65,18,'7e3221')
        rim(41,w*.76,w*.76,7,'c36a46')
        if i==29:
            for x in (-22,-11,0,11,22):
                box(x,-39,-11,7,2,45-abs(x),'3e6b64')
                box(x,-41,-11,3,2,31-abs(x),'d88752')
    elif i==30 or i==44:
        for side in (-1,1):
            for j in range(6):
                for axis in range(2):
                    t=-40+j*16
                    box(t if axis else 46*side,46*side if axis else t,0,16 if axis else 7,7 if axis else 16,98,rgb(wooden,rand(.69,1.21)))
        for z in (-32,0,32):rim(z,101,101,7,metal,32)
        if i==30:
            for j in range(6):box(-40+j*16,0,46,16,84,7,rgb(wooden,rand(.9,1.2)))
            box(22,-50,11,12,5,12,metal,34)
        else:box(0,0,-44,93,93,9,dark)
    elif i<=33:
        base=[wooden,'14363a','72347f'][i-31]
        trim=[metal,'081a23','52225e'][i-31]
        box(0,0,-21,87,87,58,base)
        box(0,0,23,88,88,28,rgb(base,1.16))
        for z in (-46,6,36):rim(z,90,90,5,trim,36)
        for x in (-42,42):
            for y in (-42,42):box(x,y,-5,6,6,84,trim,34)
        for j in range(5):
            box(0,(j-2)*16,37,79,15.6,3,rgb(base,rand(.84,1.18)))
        for k in (-37,37):
            for z in (-39,29):rod((-44,k,z),(-46,k,z),1.6,iron,36,7)
        if i<33:
            box(0,-46,3,14,6,27,iron if i==31 else gold,22)
            box(0,-50,1,3,2,8,dark)
        if i==32:
            for x in range(-32,33,16):box(x,0,38,6,6,3,'55ffec',19)
    elif i==34:return bench()
    elif i==35:return kiln()
    elif i in (36,37,47,48,49):
        box(0,0,0,99,99,99,'625856' if i==37 else '686669',61,3)
        for z in (-45,42):rim(z,101,101,8,wooden if i in (37,50) else metal,38)
        if i<=37:
            for z in (17,-23):
                box(0,-50,z,75,6,24,iron,42)
                box(0,-54,z,66,3,17,'141418')
            if i==36:
                for x in range(-30,32,12):box(x,-56,17,5,3,22,iron,28)
            if i==37:
                rim(50,51,51,4,metal);box(0,0,51,38,38,4,dark)
        else:
            for x in (-20,20):box(x,-50,11,14,4,12,dark)
            if i==47:box(0,-50,-17,29,4,7,dark)
            elif i==48:rod((-49,0,-16),(-54,0,-16),16,dark)
            else:box(0,-50,-14,29,5,23,dark)
        for z in (-40,38):fasteners(41,z)
        for x in (-48,48):
            for y in (-48,48):box(x,y,-1,6,6,80,'474241',35)
        if i in (35,36,37):
            for x in (-50,50):
                for j in range(5):box(x,0,j*12-25,2,70,5,metal,38)
            for j in range(4):box(-30+j*20,0,50,17,62,2,'4c4948',63)
    elif i==38:
        for z,w,d,h in ((-43,84,78,14),(-31,66,59,10),(-9,41,34,36),(12,73,44,11),(33,98,65,32)):
            box(0,0,z,w,d,h,metal,29,3)
    elif i==39:return altar()
    elif i==40:
        for z in (-46,0,46):box(0,0,z,100,100,8,wooden)
        for x in (-46,46):box(x,0,0,8,93,94,wooden)
        for level in (-42,4):
            for x in range(-37,40,9):
                h=rand(29,38)
                box(x,0,level+h/2,8.6,91,h,random.choice(['942431','26645e','805223','2d395e','45581d','b38839']))
                box(x,-46,level+7,8,1,2,gold)
    elif i==41:
        box(0,0,-45,96,96,10,wooden);box(0,0,-4,42,43,78,wooden)
        box(0,0,35,89,74,8,wooden);book(40,70)
        for x in (-12,0,12):box(x,-22,-21,8,5,31,random.choice([gold,'842219','283545']))
    elif i==42:
        for a in range(3):
            x,y=32*cos(tau*a/3),32*sin(tau*a/3)
            box(x,y,-44,29,29,12,'575357')
            rod((0,0,15),(y,x,15),3,metal)
            rod((y,x,15),(y,x,-15),3,metal)
        box(0,0,-40,32,32,15,metal);rod((0,0,-40),(0,0,44),6,gold)
        box(0,0,41,17,17,8,metal)
    elif i==43:
        for x in (-37,37):
            for y in (-37,37):box(x,y,-39,21,21,22,metal)
        rim(5,94,94,72,metal,42,10);rim(42,100,100,14,iron,31,12)
        box(0,0,29,78,78,5,'3389c1',12)
    elif i==45:
        box(0,0,-29,99,99,42,'968574');rim(-10,101,101,8,metal,35)
        rod((-4,0,-6),(4,0,-6),36,iron,29,32)
        for j in range(15):
            a=j*tau/15
            poly([V((-4,r*cos(t),-6+r*sin(t))) for t,r in [(a,35),(a+.34,35),(a+.42,42)]],'b9b6b5',31)
    elif i==46:
        for x in (-34,34):
            box(x,0,-18,15,23,66,wooden);box(x,0,8,20,31,26,metal)
        rod((0,-44,8),(0,44,8),6,iron,28)
        rod((0,-24,8),(0,24,8),39,'979189',78,24)

with (data/'blocks.bin').open('wb') as output:
    for i,name in enumerate(names):
        random.seed(451+i*173)
        verts=[];faces=[];paint=[]
        if i<50:build(i)
        elif i<100:sheet2(i-49)
        else:sheet3(i-99)
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(verts,[],faces);mesh.update();mesh.calc_loop_triangles()
        obj=bpy.data.objects.new('%02d %s'%(i+1 if i<50 else i+151 if i<100 else i+201,name),mesh)
        scene.collection.objects.link(obj);obj.location=((i%5)*146,-(i//5)*146,0)
        mesh.materials.append(material)
        colors=mesh.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='CORNER')
        for p in mesh.polygons:
            red,green,blue,rgh=paint[p.index]
            for k in p.loop_indices:colors.data[k].color_srgb=(red/255,green/255,blue/255,rgh/100)
        tris=[t for t in mesh.loop_triangles if t.area>.00001]
        assert 0<len(tris)<=18000
        output.write(struct.pack('<i',len(tris)))
        for t in tris:output.write(struct.pack('<9f4B',*(v for k in t.vertices for v in verts[k]),*paint[t.polygon_index]))
        print(name,len(tris))
bpy.ops.wm.save_as_mainfile(filepath=os.getenv('CRB_BLEND','D:/CRB59/ArtPass/Library.blend'),compress=True)
