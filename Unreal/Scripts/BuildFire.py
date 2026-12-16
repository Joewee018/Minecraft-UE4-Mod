import unreal as u
L=u.MaterialEditingLibrary
P=u.MaterialProperty
def begin(name,lit=False,trans=False):
 global m,idx
 idx=0
 path='/Game/Crb/'+name
 if u.EditorAssetLibrary.does_asset_exist(path):
  m=u.load_asset(path)
  L.delete_all_material_expressions(m)
 else:m=u.AssetToolsHelpers.get_asset_tools().create_asset(name,'/Game/Crb',u.Material,u.MaterialFactoryNew())
 m.set_editor_property('two_sided',True)
 m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_DEFAULT_LIT if lit else u.MaterialShadingModel.MSM_UNLIT)
 if trans:m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
def node(c,**k):
 global idx
 idx+=1
 e=L.create_material_expression(m,getattr(u,'MaterialExpression'+c),-1500,idx*190-900)
 for a,b in k.items():e.set_editor_property(a,b)
 return e
def custom(code,inputs,typ='3'):
 a=[]
 for name in inputs:
  v=u.CustomInput()
  v.set_editor_property('input_name',name)
  a.append(v)
 out=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+typ)
 e=node('Custom',inputs=a,code=code,output_type=out)
 for name,t in inputs.items():
  w,port=t if isinstance(t,tuple) else (t,'')
  assert L.connect_material_expressions(w,port,e,name),name
 return e
def put(e,p):
 assert L.connect_material_property(e,'',getattr(P,'MP_'+p)),p
def save():
 L.layout_material_expressions(m)
 assert u.EditorAssetLibrary.save_loaded_asset(m,False)
 u.log('FIRE SAVED '+m.get_name())

from pathlib import Path
begin('M_CrbFire',False,True)
m.set_editor_property('disable_depth_test',True)
args=dict(ViewRay=node('CameraVectorWS'),Origin=node('CameraPositionWS'),
          ExitPos=node('WorldPosition'),SceneZ=node('SceneDepth'),FaceDepth=node('PixelDepth'),
          Facing=node('TwoSidedSign'),Clock=node('Time'),Fuel=node('VertexColor'))
for i,key in enumerate(('PlaneXY','HeightBorn','Travel','Vertical')):
    args[key]=node('TextureCoordinate',coordinate_index=i)
volume=custom(Path(__file__).with_name('Fire.ush').read_text(),args,'4')
for name,alpha in [('EMISSIVE_COLOR',False),('OPACITY',True)]:
    mask=node('ComponentMask',r=not alpha,g=not alpha,b=not alpha,a=alpha)
    assert L.connect_material_expressions(volume,'',mask,'')
    put(mask,name)
save()
