// Minecraft renders the local player with its own renderer and equipped item layers.
{
    const double AimX=FMath::Clamp((MX-D.X-59*S)/(97.*S),-1.,1.);
    const double AimY=FMath::Clamp((MY-D.Y-51*S)/(96.*S),-1.,1.);
    F.Look+=(FVector2D(AimX,AimY)-F.Look)*Step*.78;
    CrbSurvival::Local(H).Gaze=F.Look;
    for(int i=0;i<5;i++){
        const int icon=13-i;
        const FString id=St.Slots.IsValidIndex(icon)?St.Slots[icon].Id:FString();
        if(id!=F.Gear[i]){F.Gear[i]=id;F.Equip[i]=Now;}
        if(id.IsEmpty())continue;
        ++Drawn.InventoryIcons;
    }
    UTexture2D* Portrait=H->Textures.Get(TEXT("crb:inventory_player"));
    if(CrbHudTexOk(Portrait)){
        DrawTexture(Portrait,D.X-5*S,D.Y+9*S,128*S,160*S,0,0,1,1,FLinearColor(1,1,1,t),BLEND_Translucent);
    }
    for(int i=0;i<5;i++){
        int slot=i==4?45:i+5;
        float age=FMath::Clamp(float((Now-F.Equip[i])/.32),0.f,1.f);
        float pulse=F.Gear[i].IsEmpty()?0:FMath::Sin(age*PI);
        if(Hover!=slot&&pulse<.01)continue;
        FVector2D mid,half;BodyZone(slot,mid,half);
        float radius=1.65+1.3*pulse;
        D.Gem(mid.X-half.X-4-3*pulse,mid.Y,radius,0xf2d398);
        D.Gem(mid.X+half.X+4+3*pulse,mid.Y,radius,0xf2d398);
    }
}
