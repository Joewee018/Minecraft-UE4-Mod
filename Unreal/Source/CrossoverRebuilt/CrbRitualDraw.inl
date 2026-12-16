// All coordinates share the inventory's animation, hit testing and scaling.
auto& R=Altar;
R.Origin=InvOrigin;R.Scale=S;
float px=0,py=0;
if(auto* PC=GetOwningPlayerController())PC->GetMousePosition(px,py);
int hit=R.Hit({px,py});
float clockTime=float(FMath::Fmod(Now,600.)),age=float(Now-R.Started);
bool play=R.Playing(Now);
float darkTime=age-1.38f*R.Results.Num();
bool dark=play&&R.Forbidden&&darkTime>=0;
// Replace only the three offer rows. All other models and slots stay live.
const bool discovery=dark && darkTime>=3.25f;
float dusk=dark?FMath::SmoothStep(0.f,1.4f,darkTime)*(1-FMath::SmoothStep(4.f,5.f,darkTime)):0;
float power=FMath::Max(0,R.Power)/15.f;
int index=int(age/1.38f);
bool casting=play&&R.Results.IsValidIndex(index);
auto* offer=casting?&R.Results[index]:!play&&hit>=0&&hit<3&&R.Power==15?&R.Offers[hit]:nullptr;
auto* seal=offer?CrbRitual::Find(offer->Key):nullptr;
const int Gold=0xe8bf79,Paper=0xffe5b0,Dim=0xb39877;
auto ink=[](int C,float A=1.f){FLinearColor V(FColor((C>>16)&255,(C>>8)&255,C&255));V.A=A;return V;};
auto label=[&](const FString& V,float x,float y,float Max,float size,int color,float opacity=1.f){
    float len=McWidth(V);
    size=FMath::Min(size,Max/FMath::Max(1.f,len));
    McText(V,D.X+(x-size*len*.5f)*S,D.Y+y*S,ink(color,opacity),size*S);
};
auto line=[&](float a,float b,float c,float d,int col,float alpha=1.f,float thick=.39f){
    if(alpha>0)DrawLine(D.X+a*S,D.Y+b*S,D.X+c*S,D.Y+d*S,ink(col,alpha),FMath::Max(.75f,S*thick));
};
auto arc=[&](float x,float y,float rx,float ry,int col,float alpha,float from=0,float angle=6.283185f,int steps=32){
    float a=x+rx*cosf(from),b=y+ry*sinf(from);
    for(int i=1;i<=steps;i++){
        float z=from+angle*i/steps,c=x+rx*cosf(z),d=y+ry*sinf(z);
        line(a,b,c,d,col,alpha);a=c;b=d;
    }
};
auto rune=[&](float a,float b,float v,int n,int col,float alpha){
    line(a,b-v,a,b+v,col,alpha);
    for(int k:{-1,1}){
        float dir=(n&(k<0?1:2))?1.f:-1.f;
        line(a,b-dir*v,a+.68f*k*v,b,col,alpha);
        if(n&4)line(a+.68f*k*v,b,a,b+dir*v,col,alpha);
    }
};
auto art=[&](float x,float y,float w,float h,float a,float b,float c,float d){
    if(CrbHudTexOk(Atlas))DrawTexture(Atlas,D.X+x*S,D.Y+y*S,w*S,h*S,a/Atlas->GetSizeX(),b/Atlas->GetSizeY(),
        c/Atlas->GetSizeX(),d/Atlas->GetSizeY(),FLinearColor::White,BLEND_Translucent);
};
auto light=[&](float x,float y,float w,float h,int color,float opacity,bool smoke=false,float rotation=0){
    if(opacity<=0 || !CrbRitual::Plume(smoke)->GetResource())return;
    DrawTexture(CrbRitual::Plume(smoke),D.X+(x-w*.5f)*S,D.Y+(y-h*.5f)*S,w*S,h*S,0,0,1,1,
        ink(color,opacity*(R.Soft&&!smoke?.44f:1.f)),BLEND_Translucent,1,false,rotation,FVector2D(.5,.5));
};
auto* lettering=H->Textures.Get(TEXT("crb:inscriptions"));
auto title=[&](int row,const FString& fallback,float x,float y,float w,float h,float opacity=1.f){
    if(CrbHudTexOk(lettering))DrawTexture(lettering,D.X+(x-w*.5f)*S,D.Y+y*S,w*S,h*S,0,row/8.f,1,.125f,ink(0xffffff,opacity),BLEND_Translucent);
    else label(fallback,x,y+1,w*.89f,h*.075f,Paper,opacity);
};
D.R(3,3,306,209,0x100d11);
for(int k=0;k<4;k++)for(int i=0;i<5;i++)art(4+i*61,5+k*51.5,61,51.5,655,225,158,99);
D.R(4,4,304,205,0x0b090e,.43f);
if(CrbHudTexOk(Library)){
    DrawTexture(Library,D.X+6*S,D.Y+9*S,77*S,95*S,.337,.07,.33,.78,ink(0xffffff,.47),BLEND_Translucent);
    DrawTexture(Library,D.X+85*S,D.Y+9*S,101*S,51*S,.26,.16,.48,.48,ink(0xffffff,.98),BLEND_Translucent);
}
art(0,-1,312,12,577,68,983,35);
art(0,199,312,15,577,804,983,50);
for(int i=0;i<3;i++)for(int k:{0,1})art(k?304:0,13+i*62,8,62,k?1533:577,238,26,225);
art(111,-15,90,23,891,1,354,98);
light(156,1,26,27,0xfb7326,.32);
for(int k:{0,1}){
    art(k?292:0,0,20,19,k?1488:577,69,70,65);
    art(k?294:0,196,18,18,k?1496:577,799,62,55);
}
art(12,107,288,11,618,318,903,40);
art(45,181,222,7,621,660,897,32);
for(int x:{84,187}){
    line(x,13,x,102,0x977345,.6);
    for(int y:{15,56,99})D.Gem(x,y,1.4,Gold);
}
light(45,68,76,112,0x7c418b,.31);
light(45,95,72,13,0xbf71e4,.67);
light(135,35,82,76,0xce76ac,.22f+.26f*power);
light(45,12,98,35,0x080507,.92f,true);
title(0,TEXT("ENCHANTING"),45,9,68,9);
if(!discovery)title(1,TEXT("ENCHANTMENT OPTIONS"),245,8,94,9);
float phase=R.Still?0:clockTime;
H->Textures.KeepPixels(TEXT("crb:inventory_player"));
const auto* SkinFrame=H->Textures.Pixels(TEXT("crb:inventory_player"));
float GripX=28,GripY=58;
const bool Tracked=CrbRitual::Grip(SkinFrame,GripX,GripY);
float swell=dark?FMath::SmoothStep(1.f,2.25f,darkTime)*(1-FMath::SmoothStep(3.1f,3.82f,darkTime)):0;
float lift=R.Still?0:6*swell+(seal&&seal->Motif==CrbRitual::EMotif::Feather?3*FMath::Square(sinf(PI*FMath::Frac(age/1.38f))):0);
float orbit=phase*.29f;
for(int k=0;k<14;k++){
    float q=FMath::Frac(k*.373f+phase*.23f);
    float x=45+(20+8*cosf(k*3))*sinf(orbit+k*2.4f),y=95-66*q;
    light(x,y,6,6,0xf1c3ff,sinf(q*PI)*.6);
    D.R(x,y,.5,.7,0xffd99a,sinf(q*PI));
}
arc(45,95,29,5,Gold,.76);arc(45,95,25,4,0xad7fb1,.92);
arc(45,58,32,39,0x986e91,.48);
for(int i=0;i<7+int(power*12);i++){
    float a=i*2.4f+orbit;
    rune(45+33*cosf(a),58+40*sinf(a),1.35f,i,Gold,.47f+.27f*cosf(3*a));
}
auto aim=FVector2D(FMath::Clamp((px-D.X-45*S)/(140.*S),-1.,1.),FMath::Clamp((py-D.Y-55*S)/(84.*S),-1.,1.));
if(dark && !R.Still){
    const double focus=FMath::SmoothStep(0.f,.56f,darkTime)*(1-FMath::SmoothStep(5.8f,7.55f,darkTime));
    const float settle=FMath::SmoothStep(3.1f,5.25f,darkTime);
    aim=FMath::Lerp(aim,FVector2D(.11*sin(darkTime*1.65)+.31*settle,.44-1.08*swell-.32*settle),focus);
}
else if(seal)aim=FVector2D(-.56+.32*sin(phase*3),.48);
F.Look+=(aim-F.Look)*(1.-FMath::Exp(-10.*GetWorld()->GetDeltaSeconds()));
CrbSurvival::Local(H).Gaze=F.Look;
auto* portrait=H->Textures.Get(TEXT("crb:inventory_player"));
if(CrbHudTexOk(portrait))DrawTexture(portrait,D.X+5*S,D.Y+(10-lift)*S,80*S,100*S,0,0,1,1,ink(0xffffff),BLEND_Translucent);
if(seal){
    light(135,34,47,35,seal->Color,casting?.29:.10);
    light(111,66,47,40,seal->Color,casting?.51:.15);
}
for(int k=0;k<9;k++){
    float q=phase*.66f+k*2.4f;
    if(sinf(q)>0)rune(45+25*cosf(q),91-lift+5*sinf(q),1.3f,k,0xe3aed9,.7);
}
int targetPart=play&&!R.Demo?R.CastPart:R.Worn;
int slot=targetPart>=0?13-targetPart:Input.Icon(0);
FString gear=St.Slots.IsValidIndex(slot)?St.Slots[slot].Id:FString();
float bookY=32+1.15f*sinf(phase*1.8f)-1.5f*swell;
auto book=[&](float x,float y,float v){
    auto* model=H->Textures.Get(TEXT("crb:ritual_book"));
    light(x,y,55*v,43*v,0xffbc6c,.25+.12*power);
    if(CrbHudTexOk(model)&&model->GetSizeX()==320&&model->GetSizeY()==224)DrawTexture(model,D.X+(x-26*v)*S,D.Y+(y-17*v)*S,52*v*S,36.4f*v*S,
        0,0,1,1,FLinearColor::White,BLEND_Translucent);
};
arc(135,46,27,4,Gold,.55);arc(135,46,23,3,0xca92ad,.67);
for(int i=0;i<5+power*22;i++){
    float f=FMath::Frac(phase*.22f+i*.619f);
    float a=i*2.4f+orbit;
    float x=135+cosf(a)*(41-29*f),y=51-35*f+sinf(a)*3;
    if(i%4==0)rune(x,y,1.55,i,Gold,sinf(f*PI));else D.R(x,y,.54,.8,Paper,sinf(f*PI));
}
book(135,bookY,1);
if(!dark && gear.EndsWith(TEXT("book")))book(46,64-lift,.61f);
D.R(85,50,101,8,0x120d11,.62);
label(targetPart>=0?R.Part(targetPart):TEXT("Item"),111,51,26,.56,Paper);label(TEXT("Lapis"),159,51,28,.56,Paper);
rune(135,67,4.5,7,Gold,1);
for(int i=0;i<15;i++)D.Gem(100+i*5,83,1.82,i<R.Power?Gold:0x4c3c36);
title(2,TEXT("Enchantment Power"),127,86,73,9);
label(FString::Printf(TEXT("%d/15"),FMath::Max(0,R.Power)),167,88,19,.65,Paper);
label(FString::Printf(TEXT("Your level  %d"),R.Xp),135,97,88,.63,0xabc482);
const int aimed=R.Body(FVector2D(px,py));
if(R.Ask>=0 && !play){
    D.Frame(193,18,109,59,0x21151f,true);
    label(R.Part(R.Ask),247,25,95,.82,Gold);
    label(TEXT("Do you want to enchant"),247,37,100,.67,Paper);
    label(TEXT("this item?"),247,45,99,.67,Paper);
    for(int i:{0,1}){
        D.Frame(198+i*50,56,48,16,hit==9+i?0x553416:0x1b1416,true);
        label(i?TEXT("Cancel"):TEXT("Yes"),222+i*50,61,43,.69,i?Dim:Gold);
    }
}
if(!discovery && R.Ask<0)for(int i=0;i<3;i++){
    const auto& O=R.Offers[i];
    float y=16+i*19;
    bool valid=O.Allowed&&R.Power==15;
    R.Focus[i]+=((hit==i && !play?1.f:0.f)-R.Focus[i])*(1.f-FMath::Exp(-17.f*GetWorld()->GetDeltaSeconds()));
    float h=R.Focus[i];
    D.Frame(193,y,109,18,valid?0x31201a:0x1b1719);
    art(194,y+1,107,16,649,235,190,51);
    D.R(194,y+1,107,16,valid?0x763916:0x0e0808,valid?.24f:.6f);
    for(int side:{0,1}){
        const int off=side?300:195;
        line(off,y+1,off+(side?-5:5),y+1,Gold,.81);
        line(off,y+16,off+(side?-5:5),y+16,Gold,.81);
    }
    for(int edge:{195,300})D.Gem(edge,y+9,1.35,valid?Gold:Dim);
    if(valid)light(203+37*h,y+9,60+85*h,26,0xe59532,.31f+h*.54f);
    D.R(194,y+1,107,16,valid?0xdc9231:0x906753,.24f*h);
    rune(202,y+9,4.1f,i==0?3:i==1?6:7,valid?Gold:Dim,1);
    label(O.Cost?O.Label.IsEmpty()?TEXT("Unknown"):O.Label:FString(TEXT("No inscription")),242,y+3,67,.81,valid?Paper:Dim);
    if(O.Cost){
        label(FString::Printf(TEXT("%d lapis   %d level%s"),i+1,i+1,i?TEXT("s"):TEXT("")),242,y+11,67,.53,Dim);
        label(FString::Printf(TEXT("Lv %d"),O.Cost),288,y+6,23,.76,valid?0xc1d98c:Dim);
    }
}
if(play){
    if(!discovery)label(dark?TEXT("The seal breaks"):R.Blessing&&!R.Demo?TEXT("Ash blessing bound"):casting?R.Results[index].Label:R.Item,247,78,104,.75,Paper);
    if(dark && !discovery && !R.Still){
        D.R(192,8,111,80,0x100c13,FMath::SmoothStep(2.95f,3.25f,darkTime));
    }
    label(TEXT("Skip"),247,92,56,.62,hit==8?Paper:Dim);
}else if(R.Ask>=0){
    label(TEXT("Choose a tier after confirming"),247,84,106,.57,Dim);
}else if(R.Worn>=0){
    label(R.Part(R.Worn),247,78,101,.72,Paper);
    label(R.Offers[0].Cost?TEXT("Cancel selection"):TEXT("Unavailable  /  Cancel"),247,90,105,.62,hit==8?Gold:Dim);
}else if(R.Power<0)label(TEXT("Listening to the table..."),248,82,106,.68,Dim);
else if(R.Power<15){
    label(TEXT("Unable to use do to incomplete build"),247,78,104,.65,0xefaf88);
    label(TEXT("Leave one clear block between"),247,87,108,.59,Dim);
    label(TEXT("the table and each bookshelf"),247,94,108,.59,Dim);
}else if(aimed>=0 && St.Slots.IsValidIndex(13-aimed) && !St.Slots[13-aimed].Id.IsEmpty()){
    label(R.Part(aimed),247,79,104,.73,Gold);
    label(gear.IsEmpty()?TEXT("Double-click to enchant"):TEXT("Clear the item slot first"),247,90,106,.61,Paper);
}else if(offer){
    label(seal?seal->Meaning:TEXT("Place an enchantable item"),247,79,108,.66,Paper);
    label(offer->Allowed?R.Free?TEXT("Creative  /  No cost"):TEXT("Select to enchant"):offer->Cost?TEXT("Check level and lapis"):TEXT("No offer"),247,90,106,.63,Dim);
}else if(R.Stage==TEXT("DORMANT")||R.Stage==TEXT("AWAKENED")){
    rune(201,87,6,7,0xc395af,1);
    label(R.Stage==TEXT("DORMANT")?TEXT("Black Magic - Dormant"):TEXT("Black Magic - Awakened"),252,78,96,.74,0xc09dc9);
    label(R.Stage==TEXT("DORMANT")?FString(TEXT("Find the Sorcerer")):R.Ring?FString::Printf(TEXT("Ash blessing   %d%%"),R.Chance):FString(TEXT("Equip the Ash Ring")),252,90,95,.6,Dim);
}else label(gear.IsEmpty()?TEXT("Place an item and lapis"):TEXT("Hover to read an inscription"),247,83,108,.65,Dim);
D.R(6,214,156,11,0x0e090c,.86);
if(R.Lab)D.R(165,214,141,11,0x0e090c,.88);
label(R.Still?TEXT("Motion   Reduced"):TEXT("Motion   Full"),45,217,73,.7,hit==3?Paper:Dim);
label(R.Soft?TEXT("Flash   Reduced"):TEXT("Flash   Full"),123,217,72,.7,hit==4?Paper:Dim);
if(R.Lab){
    label(TEXT("Next"),178,217,23,.68,hit==5?Paper:Gold);
    label(TEXT("Preview"),226,217,56,.68,hit==6?Paper:Gold);
    label(TEXT("Oath"),286,217,35,.68,hit==7?Paper:Gold);
}
if(!R.Lab && !play){
    D.Frame(165,214,45,11,0x181017);
    label(TEXT("Help"),187,217,37,.66,hit==11?Paper:Gold);
}
const FString metal=gear.IsEmpty()?R.Item:gear;
const int Alloy=metal.Contains(TEXT("netherite"))?0xa8a3ac:metal.Contains(TEXT("diamond"))?0x53adff:
    metal.Contains(TEXT("gold"))?0xffc344:metal.Contains(TEXT("leather"))?0xd28a52:
    metal.Contains(TEXT("chain"))?0xacbcd1:metal.Contains(TEXT("turtle"))?0x68cd96:
    metal.Contains(TEXT("copper"))?0xed8c57:metal.Contains(TEXT("wood"))?0xde995d:
    metal.Contains(TEXT("stone"))?0xb2aeae:metal.Contains(TEXT("iron"))?0xf7fbff:0xcca1ef;
#include "CrbInvocation.inl"
if(play && !R.Still && !R.Results.IsEmpty()){
    float burst=age-1.38f*(R.Results.Num()-1)-.82f;
    if(burst>0 && burst<.89f){
        for(int i=0;i<72;i++){
            float drift=FMath::Clamp((burst-.12f*FMath::Frac(.618f*i))/.77f,0.f,1.f);
            float wave=sinf(drift*PI)*(R.Soft?.38f:.8f);
            float d=5+10*drift+2*sinf(i*23);
            float along=(i/4+.5f)/18.f;
            float x=i%4<2?8+296*along:(i%4==2?d:312-d);
            float y=i%4>=2?10+190*along:(i%4==0?d:212-d);
            light(x,y,19+drift*18,12+drift*16,Alloy,wave*.59f,true,27*i+55*drift);
            light(x,y,13,8,Alloy,wave*.4f);
        }
    }
}
// Restore the opaque metal lips after all translucent deposits.
art(0,-1,312,9,577,68,983,26.25);
art(0,204,312,10,577,820.67,983,33.33);
for(int i=0;i<3;i++)for(int k:{0,1})art(k?306:0,13+i*62,6,62,k?1539.5:577,238,19.5,225);
art(111,-15,90,23,891,1,354,98);
for(int k:{0,1}){
    art(k?292:0,0,20,19,k?1488:577,69,70,65);
    art(k?294:0,196,18,18,k?1496:577,799,62,55);
}
art(12,107,288,11,618,318,903,40);
