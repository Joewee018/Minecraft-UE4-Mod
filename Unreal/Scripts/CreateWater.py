import unreal as ue
lib=ue.MaterialEditingLibrary
path='/Game/Crb/M_CrbWater'
if ue.EditorAssetLibrary.does_asset_exist(path):
    m=ue.load_asset(path)
    lib.delete_all_material_expressions(m)
else:
    m=ue.AssetToolsHelpers.get_asset_tools().create_asset('M_CrbWater','/Game/Crb',ue.Material,ue.MaterialFactoryNew())
def node(cls,x,y,**kw):
    e=lib.create_material_expression(m,cls,x,y)
    for k,v in kw.items():e.set_editor_property(k,v)
    return e
def link(a,b,pin='',out=''):
    assert lib.connect_material_expressions(a,out,b,pin),pin
def prop(a,p):
    assert lib.connect_material_property(a,'',p)
def constant(x,y,v):return node(ue.MaterialExpressionConstant,x,y,r=v)
def mult(a,b,x,y):
    n=node(ue.MaterialExpressionMultiply,x,y)
    link(a,n,'A');link(b,n,'B')
    return n
mp=ue.MaterialProperty
m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',True)
m.set_editor_property('translucency_lighting_mode',ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_DEFAULT_LIT)
# Visible water at 589 nm. F0 is normal-incidence reflectance in air.
ior=1.333
f0=((ior-1)/(ior+1))**2
fres=node(ue.MaterialExpressionFresnel,-930,-250,exponent=5.0,base_reflect_fraction=f0)
water=node(ue.MaterialExpressionVertexColor,-930,100)
sky=node(ue.MaterialExpressionVectorParameter,-930,-100,parameter_name='WaterSky',default_value=ue.LinearColor(0.28,0.48,0.7,1))
mix=node(ue.MaterialExpressionLinearInterpolate,-630,0)
link(water,mix,'A');link(sky,mix,'B','RGB');link(fres,mix,'Alpha')
intensity=node(ue.MaterialExpressionScalarParameter,-600,210,parameter_name='WaterRadiance',default_value=1200.0)
prop(mult(mix,intensity,-250,0),mp.MP_EMISSIVE_COLOR)
prop(mult(water,constant(-660,390,0.1),-310,350),mp.MP_BASE_COLOR)
prop(constant(-250,520,0.15),mp.MP_ROUGHNESS)
prop(constant(-250,640,f0/0.08),mp.MP_SPECULAR)
depth=node(ue.MaterialExpressionDepthFade,-930,810,opacity_default=1.0,fade_distance_default=235.0)
tint=node(ue.MaterialExpressionLinearInterpolate,-670,800,const_a=0.16,const_b=0.83)
link(depth,tint,'Alpha')
opacity=node(ue.MaterialExpressionLinearInterpolate,-360,830,const_b=0.96)
link(tint,opacity,'A');link(fres,opacity,'Alpha')
prop(opacity,mp.MP_OPACITY)
# The Windows cook compiles the saved graph.
assert ue.EditorAssetLibrary.save_asset(path,False)
ue.log('CRB WATER saved')
