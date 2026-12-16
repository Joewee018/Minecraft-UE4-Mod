        const bool Custom=(St.GameMode==TEXT("survival")||St.GameMode==TEXT("adventure"))&&!bAvatar;
        if(Custom&&!H->bInventoryOpen){
            auto& F=FieldUI(this);
            const auto& Air=CrbSurvival::Local(H);
            const double Now=FPlatformTime::Seconds();
            FForge D{this,HX,HY-3*S,S};
            Drawn.bHotbar=true;Drawn.Selected=St.Selected;
            UTexture2D* Atlas=H->Textures.Get(TEXT("crb:textures/gui/forge.png"));
            if(CrbHudTexOk(Atlas)){
                const float AtlasHeight=Atlas->GetSizeY()/5.f;
            DrawTexture(Atlas,D.X-67*S,D.Y-36*S,316*S,65*S,0,179.f/AtlasHeight,1,65.f/AtlasHeight,FLinearColor::White,BLEND_Translucent);
            }else{
                D.Frame(-3,0,188,24,0x241b18,true);
                for(int i=0;i<9;i++)D.Frame(1+i*20,1,19,20,0x231d1b);
                if(Icons){Sprite(Icons,D.X-9*S,D.Y-25*S,52,0,9,9,S);Sprite(Icons,D.X+181*S,D.Y-25*S,52,27,9,9,S);}
            }
            if(F.Target<0){F.Slot=F.Start=St.Selected;F.Target=St.Selected;}
            if(St.Selected!=F.Target){F.Start=F.Slot;F.Target=St.Selected;F.Change=Now;}
            float t=FMath::Clamp(float((Now-F.Change)/.36),0.f,1.f);
            F.Slot=FMath::Lerp(F.Start,float(F.Target),FMath::SmoothStep(.1f,.72f,t));
            float orb=FMath::SmoothStep(0.f,.24f,t)*(1-FMath::SmoothStep(.57f,.84f,t));
            float bounce=t>.73f?FMath::Sin((t-.73f)*23.27f)*(1-t)*7:0.f;
            float r=9.35f-5.85f*orb+bounce,x=10.5f+20*F.Slot;
            if(orb>.65f){
                for(int j=-5;j<=5;j++){
                    float w=r*FMath::Sqrt(1-j*j/30.25f);
                    D.R(x-w,10.5f+(j-.5f)*r/5.5f,2*w,r/5.5f+.2f,j<-2?0xffdb8a:j<3?0xd4933b:0x7b4929);
                }
            }else{
                D.Frame(x-r,10.5f-r,2*r,2*r,0x493322,false);
                D.R(x-r+1,9.5f+r,2*r-2,1,0xf0c176);
            }
            for(int i=0;i<9;i++)if(St.Slots.IsValidIndex(i)&&!St.Slots[i].Id.IsEmpty()){
                ItemIcon(i,HX+(3+i*20)*S,HY,S,true);++Drawn.HotbarIcons;
            }
            // Composite the carved metal over the selector, its bounce and the stacks.
            if(CrbHudTexOk(Atlas)&&Atlas->GetSizeY()==280*5){
                DrawTexture(Atlas,D.X-67*S,D.Y-7*S,316*S,36*S,0,244.f/280,1,36.f/280,FLinearColor::White,BLEND_Translucent);
            }
            if(St.Slots.IsValidIndex(9)&&!St.Slots[9].Id.IsEmpty()){
                D.Frame(-29,0,22,22,0x292222);ItemIcon(9,HX-26*S,HY,S,true);
            }
            const int hp=FMath::CeilToInt(St.Health),food=St.Food;
            Drawn.HeartContainers=FMath::Min(10,FMath::CeilToInt(St.MaxHealth/2.f));
            Drawn.FullHearts=hp/2;Drawn.HalfHearts=hp%2;Drawn.FoodFull=food/2;Drawn.FoodHalf=food%2;
            Drawn.ArmorFull=St.Armor/2;Drawn.ArmorHalf=St.Armor%2;Drawn.ArmorEmpty=10-Drawn.ArmorFull-Drawn.ArmorHalf;
            Drawn.Hearts={HX,HY-19*S};Drawn.Food={HX+182*S,HY-19*S};Drawn.Armor={HX,HY-24*S};
            auto Gauge=[&](float left,float value,int base,int edge){
                D.R(left,-23.8,77,5.6,0x1c1110);
                float n=74*FMath::Clamp(value,0.f,1.f);
                D.R(left+1.5,-23,n,4,base);D.R(left+1.5,-23,n,1,edge);
                D.R(left+1.5,-19.5,n,.65,0x150d0a,.5);
                for(int i=1;i<10;i++)D.R(left+1.5+i*7.4,-23,.42,4,0x150d0a,.66);
            };
            Gauge(4,St.Health/FMath::Max(1.f,float(St.MaxHealth)),0xb33231,0xfa8261);
            Gauge(101,food*.05f,0xb57629,0xf1ce72);
            if(St.Absorb>0)D.R(5,-23,74*FMath::Min(1.f,St.Absorb/20.f),2,0xf6cc73);
            if(St.Armor)for(int i=0;i<10;i++){
                D.R(5+i*7.55,-28,6.5,2.6,0x241d1c);
                D.R(5.5+i*7.55,-27.6,5.5*FMath::Clamp((St.Armor-i*2)*.5f,0.f,1.f),1.6,0xc1c5bc);
            }
            if(Air.Submerged||Air.Air<.999f){
                D.Frame(101,-31,77,6,0x111a22);D.R(102.5,-29.5,74*Air.Air,3,0x5286aa);
                for(int i=0;i<10;i++)if(Air.Air*10>i){
                    float q=105.8+i*7.4,v=-28+.28*FMath::Sin(Now*4+i);
                    D.R(q-1.5,v-1.45,3,3,0xb9e2ed);D.R(q-1,v-.95,2,2,0x386585);D.R(q-.9,v-.95,.8,.8,0xffffff);
                }
            }
            // The travelling crest distends the channel as the new XP settles.
            if(F.Level<0){F.LastXP=St.XpProgress;F.Level=St.XpLevel;}
            if(St.XpProgress!=F.LastXP||St.XpLevel!=F.Level){
                bool gained=St.XpLevel>F.Level||(F.Level==St.XpLevel&&St.XpProgress>F.LastXP);
                F.Gain=gained?Now:-10.;F.OldXP=St.XpLevel==F.Level?F.LastXP:0;
                F.LastXP=St.XpProgress;F.Level=St.XpLevel;
            }
            float a=FMath::Clamp(float((Now-F.Gain)/.69),0.f,1.f);
            float travel=FMath::SmoothStep(.11f,.96f,a)*F.LastXP;
            float fill=FMath::Lerp(F.OldXP,F.LastXP,FMath::SmoothStep(.22f,.96f,a));
            D.R(1,-10.5,180,5,0x101613);
            D.R(1.5,-9.5,179*fill,3,0x63853a);D.R(1.5,-9.5,179*fill,.8,0xc2d979);
            if(a<1){
                float wave=FMath::Sin(a*PI);
                float px=1.5+179*travel;
                for(int k=-6;k<=6;k++){
                    float h=wave*FMath::Exp(-.094f*k*k);
                    D.R(px+k,-9.5-1.7*h,1.1,3+3.4*h,0xe4e88b,h);
                }
                D.Gem(px-6*FMath::Square(1-a),-8-6*FMath::Sin(a*PI)*(1-a),2*wave,0xffecae);
            }
            Drawn.XpBar={HX,HY-11*S};Drawn.XpFillPixels=int(St.XpProgress*183);Drawn.XpLevel=St.XpLevel;

            FString LevelText=FString::FromInt(St.XpLevel);
            float FS=S*(LevelText.Len()>2?.62f:.82f);
            McText(LevelText,HX+91*S-McWidth(LevelText)*FS*.5,HY-27*S,FLinearColor(FColor(244,214,146)),FS);
        }else if(!Custom){
