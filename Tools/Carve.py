# blender -b --factory-startup -P Carve.py
import bpy,math,random
from pathlib import Path
bpy.ops.wm.read_factory_settings(use_empty=True)
out=['// Blender export from Tools/Carve.py. Local tangent frame, in centimeters.']
def export(name,verts,faces):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    mesh.calc_loop_triangles()
    out.append('static const FVector '+name+'[]={')
    for tri in mesh.loop_triangles:
        out.append(''.join('FVector(%.4f,%.4f,%.4f),'%tuple(mesh.vertices[i].co) for i in tri.vertices))
    out.append('};')
verts=[]; faces=[]
for k in range(5):
    a=k*math.tau/5
    verts.extend([(8*math.cos(a),6*math.sin(a),-.24),(4*math.cos(a+.2),3*math.sin(a+.2),3.1)])
    i=k*2;j=(i+2)%10
    faces.append((i,j,j+1,i+1))
export('OreCut',verts,faces+[(1,3,5,7,9)])
verts=[];faces=[]
rng=random.Random(173)
for k in range(7):
    a=k*2.4
    x,y=math.cos(a),math.sin(a)
    h=rng.uniform(7,18)
    i=len(verts)
    verts.extend([(3*x-y,3*y+x,-.13),(3*x+y,3*y-x,-.13),(6*x+y*.7,6*y-x*.7,h*.66),(6*x-y*.7,6*y+x*.7,h*.66),(10*x,10*y,h)])
    faces.extend([(i,i+1,i+2,i+3),(i+3,i+2,i+4)])
export('Meadow',verts,faces)
root=Path(__file__).resolve().parents[1]
(root/'Unreal/Source/CrossoverRebuilt/CrbCarved.inl').write_text(chr(10).join(out)+chr(10))
bpy.ops.wm.save_as_mainfile(filepath='D:/CRB59/ArtPass/Carved.blend')
