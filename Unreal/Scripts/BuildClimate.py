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
 u.log('CLIMATE SAVED '+m.get_name())
def env():
 return {n:node('VectorParameter',parameter_name=n,default_value=u.LinearColor(*rgb,1)) for n,rgb in dict(Solar=(.25,.5,.85),Air=(.35,.6,1),Climate=(0,.25,0),Wind=(.4,.3,0),Anchor=(0,0,0)).items()}
noise="""
struct DensityField {
 float hash(float2 p){float3 a=frac(p.xyx*float3(.1031,.11369,.13787));a+=dot(a,a.yzx+19.19);return frac((a.x+a.y)*a.z);}
 float blend2(float2 p){float2 q=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(hash(q),hash(q+float2(1,0)),f.x),lerp(hash(q+float2(0,1)),hash(q+1),f.x),f.y);}
 float mist(float3 p){float z=floor(p.z);float t=frac(p.z);return lerp(blend2(p.xy+z*37),blend2(p.xy+(z+1)*37),t*t*(3-2*t));}
 // Folded curtains in azimuth and elevation. The poles of the projection
 // are faded out. Identical world directions drive the water and sky.
 float3 borealis(float3 dir,float seconds,float sun,float storm) {
    float visible=(1.-smoothstep(-.38,-.09,sun))*smoothstep(.045,.2,dir.z)
        *(1.-smoothstep(.84,.997,dir.z))*(1.-smoothstep(.33,.95,storm));
    [branch] if(visible<.001) return float3(0,0,0);
    float2 bearing=dir.xy/max(.01,length(dir.xy));
    float t=seconds*.077;
    float3 glow=0;
    [unroll] for(int i=0;i<2;i++){
        float offset=float(i)*2.47;
        float u=dot(bearing,float2(.31,.95))+offset;
        float v=dot(bearing,float2(.95,-.31));
        float phase=5.3*u+.73*sin(t+v*2.7)+t*.64+offset;
        float fold=.115*sin(phase)+.046*sin(phase*2.2-t)+.018*sin(phase*4.1+t*1.9);
        float base=.295+float(i)*.24+fold+.10*(1.-v);
        float altitude=dir.z-base;
        float along=u+altitude*(.047+.096*sin(phase+t))-.035*t;
        float weave=blend2(float2(along*18.,t*.82+v*2.));
        float strands=blend2(float2(along*115.,t*1.3+v*5.));
        float fine=blend2(float2(along*312.,t*1.75+v));
        float edge=altitude+.041*(weave-.5);
        float h=max(0.,edge);
        float arc=smoothstep(-.043,.023,edge)*exp(-h*(6.9-3.3*weave));
        float rays=(.34+.66*weave)*(.36+.84*strands+.36*fine);
        float pulse=.59+.41*sin(phase*.8-t*2.+weave*.9);
        float3 emission=lerp(float3(.046,.92,.39),float3(.015,.57,.80),saturate(.5+.5*sin(phase*.59+t*.82)));
        emission=lerp(emission,float3(.58,.12,.48),smoothstep(.088,.33,h));
        float3 hem=float3(.37,.058,.34)*exp(-abs(edge+.008)*76.);
        glow+=(emission*arc*rays+hem+float3(.012,.092,.075)*exp(-abs(edge)*6.))*
            (.075+.26*pulse)*(1.-.45*float(i));
    }
    return glow*visible;
 }
};
DensityField field;
"""
begin('M_CrbAtmosphere')
a=env()
a['ViewRay']=node('CameraVectorWS')
a['Vortex']=node('VectorParameter',parameter_name='Vortex')
a['CloudTrack']=node('VectorParameter',parameter_name='CloudTrack')
a['Cyclone']=node('VectorParameter',parameter_name='Cyclone')
sky=noise+"""
float3 d=-normalize(ViewRay), s=normalize(Solar);
float zen=saturate(d.z);
float daylight=smoothstep(-.15,.15,s.z);
float3 az=lerp(float3(.0014,.0048,.013),float3(.057,.18,.39),daylight);
float dusk=1-smoothstep(.01,.32,abs(s.z));
float3 horizon=lerp(Air, float3(1,.285,.076),dusk*pow(saturate(dot(s,d)),2)*(.83-.64*Climate.y));
float3 col=lerp(horizon,az,pow(zen,.53));
float twilight = (1.-smoothstep(.025,.24,abs(s.z+.055)))*(1.-Climate.y);
col=lerp(col,float3(.087,.054,.13),twilight*.58*smoothstep(.06,.35,zen));
col=lerp(col,float3(.014,.034,.072),twilight*.58*smoothstep(.38,.8,zen));
float3 moon=-s;
float sunR=length(d-s),moonR=length(d-moon);
float3 sunCol=lerp(float3(1,.38,.09),float3(1,.92,.78),smoothstep(.0,.42,s.z));
col+=sunCol*(18*(1-smoothstep(.014,.017,sunR))+.32*exp(-sunR*13)+.6*exp(-sunR*63));
col+=float3(.65,.79,1)*((1-smoothstep(.019,.021,moonR))*(.8+.35*field.blend2(d.xy*450))+.12*exp(-moonR*18));
float2 stars=d.xy/(.32+zen)*245;
col+=step(.997,field.hash(floor(stars)))*(1-smoothstep(.06,.28,length(frac(stars)-.5)))*(1-daylight)*zen;
// Integrate from below the cloud base toward the top. Curvature bounds
// grazing rays and aerial perspective hides undersampling at the horizon.
float mu=saturate(dot(d,s));
float3 haze=lerp(horizon,float3(.125,.165,.215)*(.07+.93*daylight),Climate.y*.84);
col=lerp(col,haze,exp(-zen*6.4));
col+=field.borealis(d,Climate.x,s.z,Climate.y);
col+=dusk*float3(.21,.072,.045)*pow(mu,4.)*exp(-zen*3.)*(1.-Climate.y);
col+=sunCol*(.17*exp(-sunR*4.5)+.88*exp(-sunR*26.))*smoothstep(-.12,.025,s.z);
return max(0,lerp(Air,col,smoothstep(0.,.125,zen))+Climate.z*.25)*3183.;
"""
put(custom(sky,a),'EMISSIVE_COLOR')
save()

# The atmosphere has no storm geometry. Draw the exit face of a world-space
# volume and clip the integration interval to the opaque scene depth.
begin('M_CrbCloud',False,True)
m.set_editor_property('disable_depth_test',True)
a=env()
for name in ['Vortex','CloudTrack','Cyclone','Deck','SkyCycle','Clearing']:
 a[name]=node('VectorParameter',parameter_name=name)
a['VaporMap']=node('TextureObjectParameter',parameter_name='VaporMap',texture=u.load_asset('/Engine/EngineResources/DefaultTexture'))
a['Grid']=node('VectorParameter',parameter_name='Grid')
a.update(ViewRay=node('CameraVectorWS'),Origin=node('CameraPositionWS'),ExitPos=node('WorldPosition'),SceneZ=node('SceneDepth'),FaceDepth=node('PixelDepth'),Facing=node('TwoSidedSign'))
volume=custom(noise+"""
// A smooth union of local updraft domes. Centres and heights vary per cell,
// so the cloud top breaks into towers and saddles instead of a flat lid.
struct CloudShape {
 float crown(float2 coord) {
    float2 cell=floor(coord);
    float2 f=frac(coord);
    float value=-1.;
    [unroll] for(int j=0;j<2;j++) [unroll] for(int k=0;k<2;k++){
        float2 index=float2(k,j);
        float3 rnd=frac(float3(cell+index,(cell.x+cell.y+k+j))*float3(.1031,.11369,.13787));
        rnd+=dot(rnd,rnd.yzx+19.19);
        rnd=frac((rnd.xxy+rnd.yzz)*rnd.zyx);
        float2 offset=(f-index+(rnd.xy-.5)*.36)*float2(.91,1.09);
        float peak=.26+.57*rnd.z-1.24*dot(offset,offset);
        float overlap=max(0.,.13-abs(peak-value));
        value=max(value,peak)+overlap*overlap/.52;
    }
    return value;
 }
};
CloudShape billow;
if(Facing>0.)return float4(0,0,0,0);
float3 d=-normalize(ViewRay);
float path=length(ExitPos-Origin)*.01;
float limit=min(path,path*SceneZ/max(.01,FaceDepth));
float elevation=Origin.z*.01+Deck.y;
float seconds=Climate.x;
float cloudHeight=Deck.x;
float3 s=normalize(Solar);
float daylight=smoothstep(-.15,.15,s.z);
// Shared solar elevation and weather fade from the host sky controller.
float3 stormLight=lerp(float3(.048,.074,.145),float3(.97,.965,.95),smoothstep(-.19,.19,s.z));
float twilight=1.-smoothstep(.015,.30,abs(s.z));
float skylight=smoothstep(-.24,.075,s.z);
float3 sunset=lerp(float3(1.,.31,.121),float3(1.,.955,.88),SkyCycle.y);
float2 center=72.*float2(Vortex.x,CloudTrack.z)-Origin.xy*.01;
float maturity=Vortex.y,strength=Cyclone.y,reach=1.-maturity;
float top=cloudHeight+65.;
float bottom=cloudHeight-12.;
float dz=abs(d.z)<.0001?.0001:d.z;
float start=max(0.,min((bottom-elevation)/dz,(top-elevation)/dz));
float endRay=min(limit,max((bottom-elevation)/dz,(top-elevation)/dz));
float3 key=s.z>=0.?s:-s;
float forward=pow(saturate(dot(key,d)),9.);
float3 tint=lerp(float3(.52,.68,1.),sunset,skylight);
float beam=smoothstep(.002,.16,abs(s.z))*(1.-SkyCycle.z*.47);
float3 skyBounce=lerp(float3(.34,.34,.51),float3(.44,.59,.83),daylight);
float transmittance=1.;
float3 light=0;
if(endRay>start){
 // Short steps close to the eye, then expand into the distant cloud field.
 // Fade individual samples before the cutoff. A fixed number of equally
 // spaced samples across the entire slab produces horizontal contours.
 endRay=min(endRay,1450.);
 // Anchor samples to spherical distances from the eye. Intersecting the
 // deck first and starting the steps there aligns every ray to a plane.
 // Jump directly to the first occupied interval without evaluating
 // empty space below the clouds. All interval boundaries stay aligned.
 float rayT=start<96.?floor(start/2.4)*2.4:96.+floor((min(start,336.)-96.)/4.8)*4.8;
 float over=smoothstep(-80.,-5.,elevation-cloudHeight);
 float range=lerp(1340.,850.,over);
 endRay=min(endRay,range);
 // Use midpoint quadrature with bounded vertical travel, including
 // distant oblique rays. Screen-space dithering is visible without TAA.

 [loop]for(int i=0;i<190;i++){
    if(rayT>=endRay) break;
    float spacing=rayT<95.99?2.4:4.8+lerp(14.,7.5,over)*smoothstep(336.,685.,rayT);
    float stride=min(endRay-rayT,spacing);
    float t=rayT+stride*.5;
    rayT+=stride;
    if(t<start)continue;
    float3 samplePos=float3(Origin.xy*.01,elevation)+d*t;
    float2 rel=d.xy*t-center;
    float r=length(rel);
    float radial=exp(-r*r/(Deck.z*Deck.z));
    float h=(samplePos.z-cloudHeight)/65.;
    float2 adv=(samplePos.xy+CloudTrack.xy)/102.;
    float rotation=radial*(Cyclone.x*.93+Vortex.z)*(.95+.24*sin(seconds*.17));
    float sn=sin(rotation),cs=cos(rotation);
    float2 rotary=float2(cs*rel.x-sn*rel.y,sn*rel.x+cs*rel.y);
    adv+=(rotary-rel)/102.;
    float spiral=sin(atan2(rel.y,rel.x)*3.+r*.089-seconds*.32);
    // Trilinear reconstruction of the simulated water and velocity field.
    float2 g=(samplePos.xy+Grid.xy)/16.+20.;
    float blend=saturate(Grid.z)*(1.-smoothstep(14.,19.,max(abs(g.x-20.),abs(g.y-20.))));
    float3 gas=0;
    [branch] if(blend>.001){
        float layer=clamp((samplePos.z-cloudHeight+12.)*.2,0.,14.999);
        float2 texel=(g+.5+float2(0.,40.*floor(layer)))/float2(40.,640.);
        float4 sampleGas=lerp(Texture2DSampleLevel(VaporMap,VaporMapSampler,texel,0),
            Texture2DSampleLevel(VaporMap,VaporMapSampler,texel+float2(0.,.0625),0),frac(layer));
        gas=sampleGas.rgb;
        gas.r=lerp(sampleGas.a,sampleGas.r,saturate(Grid.z-1.));
    }
    float3 uv=float3(adv+h*float2(.32,-.17),h*1.58-seconds*.017);
    uv+=float3(.23,-.14,-.19)*(field.mist(uv*1.85+seconds*.014)-.5);
    uv.z-=blend*.13*(gas.b-.5);
    float n=field.mist(uv),fine=field.mist(uv*3.53+n*.67);
    float rough=field.mist(uv*10.18+fine*.68);
    // Attenuate frequencies too small for this integration interval.
    rough=lerp(rough,fine,smoothstep(5.,15.,stride));
    fine=lerp(fine,n,.42*smoothstep(12.,32.,stride));
    float vapor=.59*n+.28*fine+.13*rough;
    // Broad banks with gaps between them. Keep small breakup below the
    // scale of the individual towers, with less erosion in overcast air.
    float bankNoise=field.blend2(adv*.39+float2(.72,-.18));
    float storm=max(SkyCycle.x,Cyclone.x)*(.56+.44*exp(-r*r/(Deck.z*Deck.z*2.4)));
    float anvil=max(Cyclone.x,Vortex.z)*exp(-r*r/(Deck.z*Deck.z*9.));
    float saturation=vapor-.595+.33*storm+.19*anvil+.075*spiral*storm
      -.33*Vortex.z*exp(-r*.052)+.33*Cyclone.x*exp(-r*.021);
    float2 warp=float2(n-.5,field.blend2(adv*1.21+8.)-.5);
    float2 domeUV=adv*1.49+.49*warp+.14*float2(fine,n)+float2(.23,-.11)*h;
    float dome=billow.crown(domeUV);
    float wet=lerp(saturate(saturation*5.),saturate(1.76*gas.r+.21*gas.g+.45*(vapor-.5)),blend*.78);
    wet=saturate(wet+(bankNoise-.49)*.69+.31*storm-.051);
    float lift=blend*(gas.b-.5);
    float roof=clamp(dome+.17*storm+.29*lift+.19*(bankNoise-.5)+.25*(n-.48)+.12*wet,.085,.90);
    float margin=roof-h+.23*(fine-.51)+.12*(rough-.52);
    float soften=smoothstep(185.,815.,t);
    float edge=smoothstep(-.115-.14*soften,.13+.12*soften,margin);
    float baseMask=smoothstep(-.118,.115,h+.11*storm+.107*(fine-.5)+.072*(n-.5));
    float rho=smoothstep(.07,.86,wet-.68*saturate(Clearing.x)+.33*(fine-.5)+.24*(rough-.5))*edge*baseMask;
    rho*=smoothstep(-.18,-.039,h)*(1.-smoothstep(.84,.99,h))*(1.-smoothstep(range*.69,range,t));
    if(rho<.001)continue;
    // March towards the light at increasing distances for soft internal
    // shadows. Include blue skylight and a forward-scattering silver edge.
    float optical=0.;
    [unroll] for(int tap=0;tap<3;tap++){
        float travel=tap==0?4.:(tap==1?13.:31.);
        float3 q=uv+key*travel*float3(.0098,.0098,.0243);
        float plume=field.mist(q);
        float roofAhead=billow.crown(domeUV+key.xy*travel*.01461)+roof-dome;
        float inside=smoothstep(-.12,.14,roofAhead-h-key.z*travel/65.+.23*(plume-.5));
        optical+=inside*saturate(wet+(plume-n)*1.48)*(tap==0?.54:(tap==1?.92:1.44));
    }
    float direct=exp(-optical*1.42-rho*.26);
    float bounce=.16+.28*saturate(h)+.14*exp(-optical*.52);
    float silver=forward*exp(-optical*.82)*(1.-.75*rho);
    float3 color=stormLight*(skyBounce*bounce+tint*(beam*(direct*.85+silver*1.34)+.06));
    float horizonGlow=pow(saturate(.5+.5*dot(d,s)),3.);
    float rim=exp(-optical*.85)*(.4+.6*(1.-rho));
    color+=sunset*twilight*rim*(.15+.85*horizonGlow)*skylight;
    color+=float3(.18,.057,.08)*twilight*bounce;
    color*=(1.-.21*anvil)*(1.-storm*(.31+.45*(1.-direct)));
    color=lerp(color,Air,.63*smoothstep(190.,range,t));
    float alpha=1.-exp(-rho*stride*.076);
    light+=color*transmittance*alpha;
    transmittance*=1.-alpha;
    if(transmittance<.004)break;
 }
}

if(Cyclone.x>.001){
 float3 curtain=Air;
 // Integrate extinction along the view ray. Adaptive steps approach the
 // tapered edge closely even for a narrow funnel far from the viewer.
 float dist=max(.1,length(center)-cloudHeight-95.);
 if(d.z<-.001)dist=max(dist,(cloudHeight+16.-elevation)/d.z);
 if(d.z>.001)dist=max(dist,-elevation/d.z);
 float through=1.;
 float3 scatter=0;
 float cloudTop=cloudHeight+16.;
 float rangeLimit=min(limit,length(center)+105.);
 float randOffset=field.hash(floor(d.xy*920.));
 [loop] for(int j=0;j<58;j++){
    if(dist>rangeLimit || through<.018)break;
    float3 pos=d*dist+float3(0,0,elevation);
    if(pos.z>cloudTop+.25 || pos.z<-.25)break;
    float h=saturate(pos.z/cloudHeight);
    float taper=smoothstep(.0,.14,h-reach+.05);
    float2 bend=float2(sin(h*4.6+seconds*.11),cos(h*5.7+seconds*.14))*h*(1.-h)*(.105*cloudHeight+6.-strength*.78);
    bend.y+=3.2*h*(.45+.55*cos(seconds*.091));
    float2 rel=pos.xy-center-bend;
    float rad=length(rel);
    float baseWidth=(.92+strength*.93)*(.71+.5*h);
    float broadening=pow(saturate(h-reach),2.25)*(.065*cloudHeight+strength*.75);
    float lip=smoothstep(.0,.12,h-reach+.018);
    float funnelWidth=(baseWidth+broadening+4.2*h*h)*(.13+.36*lip+.51*taper);
    float skirt=pow(h,5.4)*(34.+strength*1.7);
    float envelope=funnelWidth+skirt;
    float gap=rad-envelope;
    if(gap>3. && !(pos.z<12. && maturity>.91 && rad<19.)){
        dist+=clamp(gap*.40,.42,15.);
        continue;
    }
    float phi=atan2(rel.y,rel.x)-seconds*(.53+.058*strength)+h*3.6;
    float2 rot=float2(cos(phi),sin(phi));
    float3 coord=float3(rot*rad*.53,pos.z*.24-seconds*.62);
    float n0=field.mist(coord*.71);
    float n1=field.mist(coord*2.53+n0*.95);
    float n2=field.blend2(coord.xy*8.8+coord.z*1.4+n1);
    float textureV=.52*n0+.33*n1+.15*n2;
    float helical=.5+.5*cos(phi*4.+pos.z*.68+textureV*3.);
    float erosion=(textureV-.5)*.42+(helical-.5)*.071;
    float edge=rad/max(.1,envelope);
    float foot=cloudHeight*reach-1.25;
    float cond=smoothstep(foot-1.,foot+2.1,pos.z+erosion*5.);
    float deck=smoothstep(.76,1.03,h+erosion*.11);
    float density=saturate((1.-edge+erosion)*2.85)*max(deck,cond);
    float debris=0.;
    if(pos.z<12. && maturity>.91){
        float lift=smoothstep(.91,.993,maturity);
        float fan=(5.7+strength*2.42)*(1.+.43*sin(h*14.));
        debris=lift*(1.-smoothstep(.17,.98,rad/fan+.3*(n1-.5)))*(1.-smoothstep(.0,10.,pos.z))*(.21+.54*textureV);
        density=max(density,debris);
    }
    float ds=clamp(.21*envelope,.29,2.85);
    if(gap>2.)ds=max(ds,1.15);
    float rim=saturate(.48+.52*dot(rel/max(rad,.01),normalize(float2(-center.y,center.x)+.01)));
    float light=.031+.114*rim*rim+.017*helical+.047*textureV;
    light*=.52+.61*saturate(edge);
    float3 ink=stormLight*float3(.94,.89,.83)*light;
    ink=lerp(ink,curtain,(.06+.17*(1.-h)));
    ink=lerp(ink,stormLight*float3(.13,.096,.071)*(.51+textureV),saturate(debris*2.7));
    ink=lerp(ink,float3(.124,.086,.057)*(.3+textureV),.72*(1.-smoothstep(0.,6.,pos.z)));
    float absorb=1.-exp(-density*ds*.89);
    scatter+=through*ink*absorb;
    through*=1.-absorb;
    dist+=ds*(.96+.08*randOffset);
 }

 light=light*through+scatter*Cyclone.x;
 transmittance*=lerp(1.,through,Cyclone.x);
}
// Rain extinction is limited to the cell and clipped by visible terrain.
float bank=max(Cyclone.x,Vortex.z)*exp(-dot(center,center)/(Deck.z*Deck.z));
float mist=bank*(1.-exp(-limit*.0048))*(1.-smoothstep(.05,.94,d.z)*.28);
float curtainNoise=field.mist(d*float3(6.,6.,2.)+float3(CloudTrack.xy*.013,seconds*.023));
float3 hazeColor=lerp(Air,float3(.07,.092,.12)*(.14+.86*daylight),smoothstep(.0,.55,d.z))*(.76+.47*curtainNoise);
light+=hazeColor*transmittance*mist;
transmittance*=1.-mist;
float opacity=saturate(1.-transmittance)*(1.-smoothstep(.72,1.,Clearing.x));
return float4((light/max(.001,opacity)+Climate.z*.41)*3183.,opacity);
""",a,'4')
for name,alpha in [('EMISSIVE_COLOR',False),('OPACITY',True)]:
 mask=node('ComponentMask',r=not alpha,g=not alpha,b=not alpha,a=alpha)
 assert L.connect_material_expressions(volume,'',mask,'')
 put(mask,name)
save()
begin('M_CrbHydro',True,True)
m.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property('tangent_space_normal',False)
m.set_editor_property('screen_space_reflections',True)
a=env()
a.update(Pos=node('WorldPosition'),Data=node('VertexColor'),DepthKind=node('TextureCoordinate'))
# DepthKind.x depth in metres, y 1 inland, 2 river, 3 ocean, negative cascade.
put(custom("""
float2 p=Pos.xy*.01+Anchor.xy;
float t=Climate.x,depth=DepthKind.x;
float ocean=step(2.5,abs(DepthKind.y)),river=1-step(.45,abs(abs(DepthKind.y)-2));
float2 w=Wind.xy/max(.5,length(Wind.xy));
float td=Wind.z*ocean;
float k=6.283185/lerp(3.5,12.,ocean);
// A wave train keeps a common frequency when crossing a depth change.
float referenceDepth=lerp(1.25,8.,ocean);
float wave=sin(dot(p,w)*k-t*sqrt(9.80665*k*tanh(k*referenceDepth)))+.45*sin(dot(p,float2(-w.y,w.x))*k*1.86-t*sqrt(9.80665*k*1.86*tanh(1.86*k*referenceDepth)));
float edge=smoothstep(.0,.37,Data.b)*(.37+.63*smoothstep(1.95,7.,depth));
float2 crossWind=float2(-w.y,w.x);
wave+=.21*sin(dot(p,.83*w+.56*crossWind)*k*3.41-t*sqrt(9.80665*k*3.41)+1.7);
wave+=.11*sin(dot(p,.53*w-.85*crossWind)*k*5.13-t*sqrt(9.80665*k*5.13)+.68);
float amp=(.031+.036*river+ocean*.182)*(.45+min(4.,length(Wind.xy)*.074));
float surge=Anchor.z*ocean*exp(-pow(abs(dot(p,w)-t*4.-floor((dot(p,w)-t*4.)/180.+.5)*180.)/7.,2));
return float3(0,0,100*(td*smoothstep(.0,.37,Data.b)+edge*(wave*amp+surge))*step(0,DepthKind.y));
""",a),'WORLD_POSITION_OFFSET')
a['ViewRay']=node('CameraVectorWS')
a['Geo']=node('VertexNormalWS')
# Pixel-stage derivatives of displaced position, plus two scales of travelling capillary detail.
del a['Geo']
normal=custom(noise+"""
float3 p=Pos*.01;
float3 n=normalize(cross(ddy(p),ddx(p))+float3(0,0,1e-7));
n*=dot(n,ViewRay)<0?-1:1;
float2 flow=Wind.xy*.029+float2(Data.r*2-1,Data.g*2-1)*.92;
float2 uv=p.xy+Anchor.xy;
if(DepthKind.y<0)uv=float2(uv.x+uv.y,p.z+Climate.x*2.7);
float2 q=uv*3-flow*Climate.x*2.6;
float2 v=uv*9+float2(-flow.y,flow.x)*Climate.x*3;
float2 grad=float2(field.blend2(q),field.blend2(q+8))-.5;
grad+=.32*(float2(field.blend2(v),field.blend2(v+25))-.5);
float2 ring=frac(uv*1.6)-.5;
float a=frac(Climate.x*2.+field.hash(floor(uv*1.6)));
grad+=Climate.y*.52*ring*sin(55*(length(ring)-.4*a))*exp(-90*pow(abs(length(ring)-.4*a),2));
return normalize(n+float3(grad*(.069+Climate.y*.129+step(0,-DepthKind.y)*.3),0));
""",a)
put(normal,'NORMAL')
a['Surf']=normal
a['Fade']=node('DepthFade',opacity_default=1.0,fade_distance_default=240.0)
a['Wake']=(a['Data'],'A')
color=custom(noise+"""
float2 p=Pos.xy*.01+Anchor.xy;
float3 n=normalize(Surf);
float3 ray=normalize(ViewRay);
float3 r=reflect(-ray,n);
float f=.02037+.97963*pow(1-saturate(dot(n,ray)),5);
float noon=smoothstep(-.15,.2,Solar.z);
float3 deep=lerp(float3(.008,.095,.09),float3(.002,.042,.105),step(2.5,abs(DepthKind.y)));
float3 shallow=float3(.027,.39,.36);
float3 water=lerp(shallow,deep,saturate(Fade*.9+DepthKind.x*.054));
float3 reflected=lerp(Air,lerp(float3(.006,.017,.05),float3(.09,.28,.59),noon),saturate(r.z));
float clouds=smoothstep(.44,.71,field.blend2(r.xy*7./max(.2,r.z)-Wind.xy*Climate.x*.0009)+Climate.y*.28);
reflected=lerp(reflected,lerp(float3(.91,.94,1),float3(.16,.22,.31),Climate.y)*(.06+.94*noon),clouds);
// Broaden the glint as the air roughens the surface and filter distant highlights.
float cone=saturate(length(fwidth(r))*3.+.62*Climate.y);
reflected+=field.borealis(r,Climate.x,Solar.z,Climate.y)*(1.-.78*clouds);
float sparkle=pow(saturate(dot(r,normalize(Solar)*sign(Solar.z))),lerp(810.,85.,cone))*(1.-.78*cone);
float foamNoise=.68*field.blend2(p*5+Climate.x*.7)+.32*field.blend2(p*17-Climate.x*1.17);
float coast=1-smoothstep(.04,.38,Data.b);
float breaker=coast*pow(.5+.5*sin(Climate.x*2.6+dot(p,float2(1.9,.91))+3*foamNoise),2.);
float cascade=step(0.,-DepthKind.y);
float ribbons=field.blend2(float2((p.x+p.y)*5.8,Pos.z*.006+Climate.x*2.5));
float froth=lerp(saturate(Wake+breaker*.78+Climate.y*max(0.,.98-n.z)*1.3),.09+.42*ribbons,cascade);
float foam=smoothstep(.78,1.07,lerp(foamNoise,ribbons,cascade)+froth*.64)*saturate(froth*2.1);
float3 col=lerp(water*(.03+.97*noon)*(1-.5*Climate.y),reflected,f);
col+=float3(1,.94,.83)*sparkle*(.3+6*noon)*(1-Climate.y*.92);
col=lerp(col,lerp(float3(.014,.075,.093),float3(.12,.37,.39),ribbons)*(.12+.88*noon),cascade*.77);
col=lerp(col,float3(.74,.84,.89)*(.08+.92*noon),foam);
return (col+Climate.z*.56)*3183.;
""",a)
put(color,'EMISSIVE_COLOR')
put(custom("""
float3 at=Pos*.01-Hull;
float2 local=float2(dot(at.xy,Keel.xy),dot(at.xy,float2(-Keel.y,Keel.x)));
float2 box=abs(local)-float2(.775,.505);
float hull=length(max(box,0.))+min(max(box.x,box.y),0.)-.075;
float inside=Keel.z*(1.-smoothstep(-.015,.026,hull))*(1.-smoothstep(.44,.74,abs(at.z)));
float opacity=saturate(.2+.68*Fade+.6*pow(1-saturate(dot(Surf,normalize(ViewRay))),4)+Wake*.5);
return (1.-inside)*lerp(opacity,.39+.13*Fade,step(0.,-Kind.y));
""",dict(Fade=a['Fade'],Surf=normal,ViewRay=a['ViewRay'],Wake=a['Wake'],Pos=a['Pos'],Kind=a['DepthKind'],Hull=node('VectorParameter',parameter_name='Hull'),Keel=node('VectorParameter',parameter_name='Keel')),'1'),'OPACITY')
put(custom('return clamp(.085+.105*Climate.y+.29*Wake+.21*step(0.,-Kind.y)+.19*saturate(length(fwidth(Surf))*3.),.085,.68);',
    dict(Climate=a['Climate'],Wake=a['Wake'],Kind=a['DepthKind'],Surf=normal),'1'),'ROUGHNESS')
put(node('Constant',r=.255),'SPECULAR')
save()
begin('M_CrbMist',False,True)
vc=node('VertexColor')
put(custom('return Ink*3183.;',dict(Ink=vc)),'EMISSIVE_COLOR')
put(custom('return Weight*saturate((.5-length(UV-.5))*3.8);',dict(Weight=(vc,'A'),UV=node('TextureCoordinate')),'1'),'OPACITY')
save()

# Snow depth and free water are continuous vertex fields. Noise is fixed
# in world space so flakes and retreating edges never swim with the camera.
begin('M_CrbSnow',False,True)
a=dict(Layer=node('VertexColor'),UV=node('TextureCoordinate'),Ray=node('CameraVectorWS'))
a['Crust']=(a['Layer'],'A')
put(custom(noise+"""
float fine=field.blend2(UV*94);
float ridges=field.blend2(UV*3.1+fine*.18);
float dune=field.blend2(UV*float2(.83,1.7)+ridges*.36);
float daylight=Layer.b;
float snow=smoothstep(.002,.029,Layer.r);
float glint=pow(saturate(dot(normalize(Ray),normalize(float3(.32,.21,.89)))),18);
float sparkle=smoothstep(.86,.99,fine)*(.14+glint*.64);
float3 ice=lerp(float3(.46,.61,.81),float3(.93,.976,1),.19+.51*dune+.22*ridges+.08*fine);
float slush=saturate(Layer.g*6.)*snow;
ice=lerp(ice+sparkle,ice*float3(.57,.69,.78),slush*.82);
float frost=field.blend2(UV*19.+ridges*.56);
float3 facets=normalize(float3(.14*(fine-.5),.17*(frost-.5),1));
float3 ref=reflect(-normalize(Ray),facets);
float shine=pow(saturate(dot(ref,normalize(float3(.15,-.48,.87)))),80.);
float edge=pow(1-saturate(dot(normalize(Ray),facets)),4.);
float3 glaze=lerp(float3(.16,.29,.39),float3(.66,.81,.94),.27*frost+.66*edge);
glaze+=.76*shine+.15*smoothstep(.79,.93,frost);
float3 sky=lerp(float3(.053,.10,.14),float3(.32,.48,.71),pow(1-abs(Ray.z),3));
return lerp(lerp(sky,ice,snow),glaze+ice*.25*snow,Crust)*daylight*3183.;
""",a),'EMISSIVE_COLOR')
put(custom(noise+"""
float drift=field.blend2(UV*1.37+field.blend2(UV*6)*.32);
float feather=field.blend2(UV*14.3)*.008;
float snow=smoothstep(.002,.074,Layer.r+drift*.039+feather-.036)*saturate(Layer.r*65.);
float wet=smoothstep(.005,.125,Layer.g-drift*.16-feather)*.63;
return max(max(snow,wet),Crust*.76)*saturate((RangeM-length(Pos.xy*.01-Eye.xy*.01))*.09);
""",dict(RangeM=node('ScalarParameter',parameter_name='RangeM',default_value=96.),Layer=a['Layer'],Crust=a['Crust'],UV=a['UV'],Pos=node('WorldPosition'),Eye=node('CameraPositionWS')),'1'),'OPACITY')
save()

# The UV range [2,3] is reserved for sockets and flight trails.
begin('M_CrbGate',False,True)
# Socket eye only. The local ellipsoid preserves volume while the support
# point at the base stays planted during the damped recoil.
eye_shape="""
float elapsedEye=max(0.,Gate.y-.478);
float eyeMode=1.-step(.5,abs(Gate.x-4.));
float recoil=sin(elapsedEye*30.)*exp(-7.4*elapsedEye)*(1.-smoothstep(.45,.66,elapsedEye));
float stretch=.056*smoothstep(.20,.37,Gate.y)*(1.-smoothstep(.40,.478,Gate.y));
float axial=1.+eyeMode*(stretch-.273*recoil);
float3 deformation=float3(rsqrt(axial),rsqrt(axial),axial);
"""
gateParams=dict(UV=node('TextureCoordinate'),Gate=node('VectorParameter',parameter_name='Gate'))
put(custom(eye_shape+"""
if(Gate.x<3.5 && UV.x<1.5){
    float2 s=UV*2.-1.;
    float sec=Gate.y;
    float pin=saturate((1.-s.x*s.x)*(1.-s.y*s.y));
    float radius=length(s);
    float tidal=sin(8.1*s.y-sec*2.44+1.36*sin(4.1*s.x+sec*.97));
    float secondary=sin(5.2*s.x+2.17*s.y+sec*1.62);
    float rise=sin(12.*radius-sec*2.97+secondary*.69);
    float wind=smoothstep(.38,2.15,sec)*pin;
    float depth=wind*(13.*tidal+6.7*secondary+2.7*rise);
    if(Gate.x>2.5)return float3(0.,0.,wind*(13.+9.2*rise+3.4*secondary));
    return Gate.x<1.5?float3(depth,0.,0.):float3(0.,depth,0.);
}
if(eyeMode<.5 || UV.x<3.5 || UV.x>5.5)return float3(0.,0.,0.);
float lon=(UV.x-4.)*6.2831853,lat=(UV.y-.5)*3.14159265;
float3 unitEye=float3(cos(lon)*cos(lat),sin(lon)*cos(lat),sin(lat));
float3 offsetEye=20.*(unitEye+float3(0.,0.,1.))*(deformation-1.);
// Absorb most of the rigid rise into the socket, leaving a short elastic lift.
offsetEye.z-=4.1*sin(clamp((Gate.y-.54)*13.,0.,3.14159265));
return offsetEye;
""",gateParams),'WORLD_POSITION_OFFSET')
from pathlib import Path
gate=custom(noise+eye_shape+Path(__file__).with_name('Gate.ush').read_text(),dict(gateParams,RealmMap=node('TextureObjectParameter',parameter_name='RealmMap',texture=u.load_asset('/Engine/EngineResources/DefaultTexture')),RealmOrigin=node('VectorParameter',parameter_name='RealmOrigin'),Approach=node('VectorParameter',parameter_name='Approach'),Aperture=node('VectorParameter',parameter_name='Aperture'),Resonance=node('VectorParameter',parameter_name='Resonance'),Clock=node('Time'),ViewRay=node('CameraVectorWS'),FocusDirection=node('VectorParameter',parameter_name='FocusDirection'),Center=node('ObjectPositionWS')),'4')
for output,alpha in [('EMISSIVE_COLOR',False),('OPACITY',True)]:
 mask=node('ComponentMask',r=not alpha,g=not alpha,b=not alpha,a=alpha)
 assert L.connect_material_expressions(gate,'',mask,'')
 put(mask,output)
save()

# Post-tonemap travel, independent of the aperture mesh lifetime.
begin('M_CrbPassage')
m.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property('blendable_location',u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
src=node('SceneTexture',scene_texture_id=u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
put(custom(noise+"""
float seconds=Journey.y;
float age=seconds*.4;
float nearing=saturate(Journey.z);
float2 p=(ViewportUV.xy-.5)*2.;
p.x*=Dimensions.x/max(1.,Dimensions.y);
float d=length(p);
float live=1.-step(2.24,age);
float t=min(age,2.24);
float dive=smoothstep(.0,1.42,t);
float2 center=float2(.16*sin(t*3.6),.08*sin(t*4.4))*sin(3.14159*dive)*live;
float2 q=p-center;
float r=max(.001,length(q));
float2 dir=q/r;
float turn=atan2(q.y,q.x+.000001);
float edge=smoothstep(.12,1.43,d);
float pre=nearing*(.13+.72*edge);
float engage=smoothstep(.0,.29,t+.11*edge);
float reveal=smoothstep(1.38,2.21,t+.14-.21*min(d,1.65));
float intensity=lerp(pre,engage*(1.-reveal),live);
float3 scene=SourceColor.rgb;
float3 v=0.;
float beat=exp(-abs(t-1.42)*17.)*live;
float flashTime=smoothstep(1.34,1.63,t);
float shock=exp(-abs(r-flashTime*2.25)*18.)*live*(1.-smoothstep(1.57,1.67,t))*smoothstep(1.32,1.39,t);
float irisIn=live*(1.-smoothstep(.0,.48,t));
float lensGlare=exp(-abs(q.y)*88.)*exp(-abs(q.x)*1.9);
float clockTime=Clock*.22;
if(Journey.x<2.5){
    // Looking through nested planes of volcanic glass, each rotating at its own depth.
    float travel=live*(.12*t+1.05*dive)+clockTime*.28;
    float vortex=1.62*exp(-1.4*r)+.22*sin(2.8*r-3.7*t)*live;
    dir=float2(dir.x*cos(vortex)-dir.y*sin(vortex),dir.x*sin(vortex)+dir.y*cos(vortex));
    float3 hot=lerp(float3(1.,.24,.046),Resonance.rgb,.17);
    float3 dusk=float3(.146,.023,.063);
    v=float3(.029,.002,.069)+.11*hot*exp(-r*4.);
    [unroll]for(int i=0;i<7;i++){
        float z=frac(float(i)/7.-travel);
        float angle=1.63*z+1.93*dive+sin(z*3.+clockTime)*.27;
        float2 w=float2(dir.x*cos(angle)-dir.y*sin(angle),dir.x*sin(angle)+dir.y*cos(angle));
        float banks=field.blend2(w*3.+float2(clockTime,z*3.));
        float ragged=field.blend2(w*16.+banks*4.-clockTime);
        float radius=(.21+.22*banks+.045*ragged)/(z+.045);
        float signedDist=r/radius-1.;
        float face=smoothstep(-.014,.035,signedDist);
        float rim=exp(-abs(signedDist)*32.);
        float glaze=exp(-abs(signedDist)*6.);
        float cracks=pow(saturate(1.-abs(ragged-.53+.17*sin(12.*signedDist))*13.),3.);
        float fade=smoothstep(.0,.16,z)*(1.-smoothstep(.83,1.,z));
        float3 pigment=lerp(dusk,hot,smoothstep(.24,.78,banks));
        v=lerp(v,.047*pigment,face*fade*.58);
        v+=fade*pigment*(rim*(.33+ragged)+.28*glaze+cracks*face*.17);
    }
    float2 spiral=dir*(3.+.4*sin(9.*r-t*11.));
    float smoke=field.blend2(spiral+float2(r*3.-clockTime,r*2.-travel*6.));
    v+=dusk*(.15+.64*smoke*smoke);
    float2 emberUV=float2(turn*27.,log(r)*2.-travel*16.);
    float ember=step(.81,field.hash(floor(emberUV)))*exp(-dot(pow(abs(frac(emberUV)-.5),2.),float2(620.,24.)));
    v+=ember*(hot+float3(.56,.37,.14))*smoothstep(.1,.4,r);
    // Fine lava filaments and ash drift at different rates along the tunnel.
    float2 rockUV=dir*3.2+float2(.38,-.64)*(log(r)*1.4-travel*4.);
    float rocks=field.blend2(rockUV*1.73);
    float fissure=field.blend2(rockUV*5.+rocks*2.);
    float dust=field.blend2(rockUV*16.+fissure*1.45);
    float glow=exp(-abs(rocks-.46+.086*(fissure-.5)+.028*(dust-.5))*39.);
    float flow=smoothstep(.1,.42,r)*(.23+.77*smoke);
    v+=flow*(glow*(hot+float3(.38,.16,.064))*.84+.36*dusk*fissure*dust);
    float depth=log(r)-travel*2.6;
    [unroll]for(int k=0;k<3;k++){
        float2 g=float2(turn*(19.+k*5.)+k*5.,depth*(2.+k)+k*13.);
        float h=field.hash(floor(g));
        float2 a=frac(g)-.5;
        a.x+=a.y*(h-.5)*.63;
        float ash=exp(-a.x*a.x*(52.+365.*h)-a.y*a.y*24.)*smoothstep(.83,1.,h);
        v+=ash*flow*(hot+float3(.52,.31,.14));
    }
    float mouth=exp(-r*3.2);
    v+=hot*mouth*(.35+2.4*beat)+float3(.83,.36,.19)*lensGlare*(.23+beat);
    v+=beat*hot*exp(-abs(r-.55)*8.)+shock*float3(1.,.49,.23);
    v*=1.-.33*irisIn;
}else{
    // A tilted accretion disc shears and opens into a receding star corridor.
    float push=live*smoothstep(.45,1.59,t);
    float speed=clockTime*.18+push*3.2;
    float hole=.13+.15*smoothstep(0.,.75,t)+1.97*pow(smoothstep(1.39,1.78,t),3.);
    float2 bent=q*(1.-.043/(r*r+.032));
    float3 deep=float3(.012,.023,.082);
    float3 jade=float3(.92,.46,.159);
    float3 ice=float3(1.,.792,.58);
    float2 sky=bent*2.4+clockTime*.17;
    float gasA=field.blend2(sky);
    float gasB=field.blend2(sky*2.65+gasA*2.3);
    float gasC=field.blend2(sky*8.3+gasB*2.18);
    float gasD=field.blend2(sky*27.4+gasB*3.1);
    float nebula=.49*gasA+.26*gasB+.17*gasC+.08*gasD;
    v=deep*(.33+nebula)+float3(.265,.104,.242)*pow(nebula,3.);
    [unroll]for(int j=0;j<4;j++){
        float2 st=float2(turn*(32.+j*7.),log(r)*3.-speed*(j+2.)+j*7.);
        float h=field.hash(floor(st));
        float2 a=frac(st)-.5;
        float tail=lerp(135.,9.,smoothstep(.12,.79,push));
        float stars=exp(-a.x*a.x*610.-a.y*a.y*tail)*smoothstep(.69,.99,h);
        v+=lerp(ice,jade,h*.6)*stars;
    }
    float clouds=smoothstep(.36,.73,nebula)*(.29+.71*gasD);
    v+=lerp(float3(.072,.032,.104),float3(.22,.065,.38),gasB)*clouds;
    float2 pixels=bent*176.;
    float2 speck=frac(pixels)-.5;
    v+=ice*exp(-dot(speck,speck)*72.)*smoothstep(.972,1.,field.hash(floor(pixels)));
    float tilt=.17+.12*sin(t*1.29);
    float2 disc=float2(q.x-tilt*q.y,q.y+tilt*q.x);
    float bend=exp(-abs(disc.x)*3.6);
    disc.y-=.065*bend;
    float plume=disc.y+.055*bend;
    float glowWidth=.018+.042*abs(disc.x);
    float pathLight=exp(-abs(plume)/glowWidth)*exp(-abs(disc.x)*1.55);
    float detail=field.blend2(float2(disc.x*7.+speed*2.,plume*164.));
    v+=pathLight*(.36+.86*detail)*ice;
    float curved=length(float2(disc.x,disc.y*1.3))-.45;
    v+=jade*exp(-abs(curved)*49.)*smoothstep(-.12,.25,disc.y)*.54;
    float orbit=length(disc*float2(1.,4.8));
    float gas=field.blend2(dir*8.+float2(orbit*13.,clockTime*2.));
    v+=lerp(jade,ice,gas)*exp(-abs(orbit-hole*1.9)*6.)*(.32+.83*gas);
    float lens=r-hole-.009*sin(turn*3.+speed);
    v*=smoothstep(-.022,.012,lens);
    v+=ice*exp(-abs(lens)*131.)+jade*exp(-abs(lens)*18.)*.66;
    float photon=exp(-abs(lens-.028)*179.);
    float beads=.4+.6*field.blend2(dir*18.+speed*3.);
    v+=float3(.81,.59,1.)*(photon*beads*.58+.16*exp(-abs(lens)*7.));
    v+=beat*ice*.38+shock*ice*.47;
    intensity*=1.-live*smoothstep(1.23,1.89,t)*(1.-smoothstep(-.14,.04,lens));
}

// A continuous first-person crossing. Reveal the real destination from
// the optical center so the player never watches a second avatar.
if(live>.5){
    bool endTrip=Journey.x>2.5;
    float enter=smoothstep(.08,1.32,seconds);
    float emerge=smoothstep(4.05,5.48,seconds);
    float dissolve=smoothstep(5.02,5.48,seconds);
    float arrival=smoothstep(4.01,4.45,seconds);

    float gateWeight=1.-smoothstep(.65,1.44,seconds)+smoothstep(3.71,4.44,seconds)*(1.-dissolve);
    float3 lightHue=endTrip?float3(.98,.704,.47):lerp(float3(1.,.17,.024),Resonance.rgb,.27);
    if(!endTrip){
        // An aperture opens in the cinder storm. Its far side becomes the
        // live destination as the camera overtakes the traveler.
        float2 bounds=float2(.55,.81)*(1.+2.7*enter-3.22*arrival+3.9*emerge);
        float2 delta=abs(p)-bounds;
        float edgeDist=max(delta.x,delta.y);
        float noiseEdge=field.blend2(p*19.+seconds*.92);
        float fissures=field.blend2(p*9.+noiseEdge*.66);
        float seal=exp(-abs(edgeDist+.023*(noiseEdge-.5))*38.);
        float outside=smoothstep(-.025,.035,edgeDist);
        float3 ashSky=float3(.045,.012,.022)+float3(.46,.073,.017)*pow(fissures,2.)*(1.+p.y);
        ashSky+=lightHue*exp(-abs(edgeDist)*6.)*(.17+noiseEdge);
        float2 cinders=p*float2(46.,24.)+float2(2.*seconds,-seconds*6.);
        float2 fleck=frac(cinders)-.5;
        ashSky+=lightHue*step(.95,field.hash(floor(cinders)))*exp(-180.*fleck.x*fleck.x-51.*fleck.y*fleck.y);
        float3 surround=ashSky*(1.-.77*arrival);
        v=lerp(v,surround,outside*gateWeight);
        float through=(1.-outside)*smoothstep(4.24,4.62,seconds);
        v=lerp(v,scene,through);
        v+=gateWeight*(lightHue+.35)*seal;
        v+=gateWeight*lightHue*exp(-abs(p.y-bounds.y)*47.)*exp(-abs(p.x)*1.7);
    }
    intensity=max(intensity,(1.-smoothstep(4.43,5.44,seconds))*smoothstep(.0,.15,seconds));
    float3 world=lerp(scene,v*(1.-.26*smoothstep(.6,1.52,d)),intensity);
    if(endTrip){
        // The photon ring unwinds into two tapering streams as the camera
        // accelerates past the event horizon.
        float sweep=smoothstep(1.66,4.04,seconds);
        float theta=-2.46+sweep*6.8;
        float behind=frac((theta-turn)/6.2831853)*6.2831853;
        float trail=saturate(behind/3.9);
        float life=smoothstep(1.55,2.64,seconds)*(1.-smoothstep(3.59,4.48,seconds));
        float orbit=.32+.14*(1.-sweep)+behind*.046+.92*smoothstep(3.4,4.58,seconds);
        float split=.044*(1.-trail)*sin(behind*3.6-seconds*5.);
        float deltaR=abs(abs(r-orbit)-abs(split));
        float band=exp(-deltaR*49.)+.7*exp(-deltaR*192.);
        world+=lightHue*band*life*(1.-trail)*smoothstep(.0,.28,behind)*.77;
        float horizon=smoothstep(3.78,5.31,seconds)*2.65;
        float revealDisk=1.-smoothstep(horizon-.18,horizon+.05,r);
        float revealTime=smoothstep(3.78,4.28,seconds);
        world=lerp(world,scene,revealTime*revealDisk);
        world+=lightHue*exp(-abs(r-horizon)*22.)*revealTime*(1.-dissolve)*.37;
    }
    // Passing through layers of folded, backlit mist. The rear planes
    // roll against the nearer ones. All strands drift away before the exit.
    float travelLife=smoothstep(.43,1.42,seconds)*(1.-smoothstep(3.61,4.28,seconds));
    float accel=.13*seconds+.95*smoothstep(.29,3.95,seconds);
    float3 ashTint=endTrip?float3(.37,.18,.347):float3(.68,.124,.04);
    float3 shine=endTrip?float3(1.,.76,.483):float3(1.,.48,.108);
    float3 stackGlow=0.;
    [unroll]for(int k=0;k<5;k++){
        float z=frac(k*.2-accel);
        float spin=z*2.4+(k%2==0?1.:-1.)*seconds*.43;
        float2 local=float2(dir.x*cos(spin)-dir.y*sin(spin),dir.y*cos(spin)+dir.x*sin(spin));
        float folds=field.blend2(local*2.1+z*4.);
        float filaments=field.blend2(local*9.+folds*2.62+z*7.);
        float height=(.24+.135*folds+.029*filaments)/(z+.037);
        float gap=r-height;
        float cover=smoothstep(.014,.19,z)*(1.-smoothstep(.75,1.,z));
        float crest=exp(-abs(gap)*54.)+.26*exp(-abs(gap+.028)*117.);
        float stream=field.blend2(local*15.+r*6.+folds*4.+z*9.);
        float fiber=exp(-abs(gap+.14*stream)*45.);
        stackGlow+=(shine*(crest*.57+fiber*.21)+ashTint*exp(-abs(gap)*9.6)*1.34)
                     *cover*filaments*(.31+.79*stream);
    }
    float eclipseMask=endTrip?smoothstep(.25,.39,r):1.;
    world*=1.-.19*travelLife;
    world+=stackGlow*travelLife*eclipseMask;
    float contact=exp(-abs(seconds-3.64)*5.2);
    float blaze=exp(-r*8.)+exp(-abs(p.y)*137.-abs(p.x)*2.4);
    world+=shine*contact*blaze*.7;
    // Compress spell highlights only. The destination retains its exposure.
    world=lerp(world,world/(1.+.32*max(0.,world-.57)),travelLife);
    return world;
}

float falloff=1.-.28*smoothstep(.66,1.68,d);
v*=falloff;
v=v/(1.+.24*max(v,0.));
return lerp(scene,v,saturate(intensity));
""",dict(ViewportUV=node('ScreenPosition'),Dimensions=node('ViewSize'),SourceColor=src,Clock=node('Time'),Journey=node('VectorParameter',parameter_name='Journey'),Resonance=node('VectorParameter',parameter_name='Resonance'))),'EMISSIVE_COLOR')
save()

# Cut glass with real surface lighting and screen-space reflections.
begin('M_CrbCrystal',True,True)
m.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property('screen_space_reflections',True)
put(node('Constant',r=.105),'ROUGHNESS')
put(node('Constant',r=.77),'SPECULAR')
put(node('Constant',r=.14),'METALLIC')
uv=node('TextureCoordinate')
put(custom("return floor(UV.x)==4.?float3(.005,.003,.009):float3(.028,.003,.052);",dict(UV=uv)),'BASE_COLOR')
crystal=custom(noise+"""
float code=floor(UV.x),t=Gem.x;
float2 faceUV=float2(frac(UV.x),UV.y);
float3 n=normalize(FacetNormal),v=normalize(ViewRay);
float3 ref=reflect(-v,n);
float f=pow(1.-saturate(abs(dot(n,v))),3.);
float pulse=.5+.5*sin(t*3.);
float3 pink=float3(1.,.017,.26);
float3 violet=float3(.28,.027,.77);
float3 ice=float3(.46,.84,1.);
float3 white=float3(1.,.84,.97);
float3 col=0.;
float alpha=1.;
float3 band=.5+.5*cos(8.7*ref.z+ref.x*3.2+float3(0.,2.09,4.19));
float glint=pow(saturate(dot(ref,normalize(float3(.47,-.38,.8)))),81.);
float gleam=pow(saturate(1.-abs(ref.z+.24)),42.);
float2 edge=min(faceUV,1.-faceUV);
if(code<.5){
    float crease=exp(-min(min(edge.x,edge.y),abs(faceUV.x-faceUV.y)) * 106.);
    float3 through=refract(-v,faceforward(n,-v,n),.657);
    float3 caustic=0.;
    [unroll]for(int k=0;k<4;k++){
        float3 path=through*(1.8+k*.83)+float3(faceUV*1.12,t*.18);
        float lens=field.mist(path*1.9+sin(path.zxy+t*.26)*.49);
        float glimmer=exp(-abs(lens-.48)*49.);
        caustic+=lerp(float3(.08,.21,1.),pink,float(k)/3.)*glimmer;
    }
    float2 ray=faceUV*1.7+ref.xy*.45;
    float flow=field.blend2(ray*2.+float2(t*.26,-.42*t));
    float vein=field.blend2(ray*5.+flow*2.-t*.3);
    float fire=pow(saturate(1.-abs(vein-.51)*9.),3.);
    float cut=saturate(.5+.5*dot(ref,float3(.43,-.54,.72)));
    col=lerp(float3(.022,.003,.09),pink,cut*cut)*(.1+.34*flow+.33*fire);
    col+=caustic*.38+ice*pow(saturate(ref.z),12.)*.42;
    col+=ice*(.22*gleam+f*.52)+band*(.32*f+.28*crease)+white*(glint*2.3+crease*.26);
    alpha=.59+.31*f+.16*crease+.29*glint;
}else if(code<1.5){
    float depth=saturate(dot(n,float3(-.49,.19,.8))*.5+.5);
    float flame=field.blend2(faceUV*2.4+ref.xy+t*.36);
    col=lerp(float3(.18,.001,.041),pink,depth)*(.54+.36*pulse);
    col+=float3(.79,.28,.24)*pow(flame,3.)+white*(glint+.18*gleam);
    col+=float3(.31,.03,.052)*exp(-edge.y*19.);
}else if(code<2.5){
    col=violet*.068+band*(.11+.63*f)+ice*gleam*.92;
    col+=white*(glint*2.+.44*exp(-edge.y*16.));
    float rune=frac(faceUV.x*13.+t*.17);
    float dash=smoothstep(.22,.25,rune)*(1.-smoothstep(.62,.66,rune));
    col+=float3(.81,.29,.067)*dash*exp(-abs(faceUV.y-.5)*14.);
    col+=float3(.74,.32,.12)*exp(-edge.x*23.);
    alpha=.99;
}else if(code<3.5){
    col=lerp(ice,pink,.5+.5*sin(t*2.4+ref.y*3.))*(.37+glint+f+.23*pulse);
    alpha=.82;
}else if(code<4.5){
    float rock=field.blend2(faceUV*17.);
    col=violet*(.019+.048*rock)+pink*.27*exp(-abs(rock-.51)*68.)+band*f*.085;
}else{
    float beam=abs(faceUV.x-.5);
    col=lerp(white,pink,smoothstep(.0,.22,beam))*(1.1+.5*sin(t*5.-UV.y*36.));
    alpha=exp(-beam*8.);
}
return float4(col*2850.,saturate(alpha));
""",dict(UV=uv,FacetNormal=node('PixelNormalWS'),ViewRay=node('CameraVectorWS'),Gem=node('VectorParameter',parameter_name='Gem')),'4')
for output,alpha in [('EMISSIVE_COLOR',False),('OPACITY',True)]:
 mask=node('ComponentMask',r=not alpha,g=not alpha,b=not alpha,a=alpha)
 assert L.connect_material_expressions(crystal,'',mask,'')
 put(mask,output)
save()
