    const float W=Canvas->ClipX,Hh=Canvas->ClipY;
    const double Now=FPlatformTime::Seconds();
    auto& F=FieldUI(this);
    const auto& Input=CrbSurvival::Local(H);
    float t=FMath::Clamp(float((Now-Input.Opened)/.32),0.f,1.f);
    float backwards=1-t;
    const bool Container=Input.Menu!=0;
    const int SlotCount=Container?Input.Cells.Num():45;
    auto& Altar=CrbRitual::Local(H);
    const bool Enchanting=Container && Altar.Open && Input.Menu==Altar.Menu;
    const float LayoutW=Enchanting?312.f:Container?192.f:316.f, LayoutH=Enchanting?226.f:Container?float(Input.Height):172.f;
    S=FMath::Min(W/(LayoutW+25.f),Hh/(LayoutH+29.f))*(.99f-.1f*backwards*backwards);
    InvScale=S;
    InvOrigin=FVector2D(W*.5f-S*LayoutW*.5f,Hh*.5f-S*LayoutH*.5f+S*14*backwards*backwards);
    FForge D{this,float(InvOrigin.X),float(InvOrigin.Y),S};
    auto* Library=Enchanting?H->Textures.Get(TEXT("crb:textures/gui/sanctum.png")):nullptr;
    if(CrbHudTexOk(Library)){
        float fit=FMath::Max(W/Library->GetSizeX(),Hh/Library->GetSizeY());
        float width=fit*Library->GetSizeX(),height=fit*Library->GetSizeY();
        DrawTexture(Library,(W-width)/2,(Hh-height)/2,width,height,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    }
    D.R(-W/S,-Hh/S,3*W/S,3*Hh/S,0x080709,Enchanting?.17f:.27f+.22f*t);
    const FLinearColor Ivory(FColor(241,215,167));
    UTexture2D* Atlas=H->Textures.Get(TEXT("crb:textures/gui/forge.png"));
    if(Enchanting){
        #include "CrbRitualDraw.inl"
    }else if(Container){
        D.Frame(0,0,LayoutW,LayoutH,0x171417,true);
        D.Frame(3,3,LayoutW-6,LayoutH-6,0x221c1b);
        D.R(6,6,LayoutW-12,13,0x151213);
        float LabelScale=FMath::Min(.88f,136.f/FMath::Max(1.f,float(McWidth(Input.Title))));
        float LabelW=McWidth(Input.Title)*LabelScale;
        McText(Input.Title,D.X+(LayoutW-LabelW)*.5*S,D.Y+9*S,Ivory,LabelScale*S);
        for(int sign:{-1,1}){
            D.Gem(96+sign*(LabelW*.5+9),12,1.6,0xe1bb78);
            D.R(sign<0?10:96+LabelW*.5+13,12,73-LabelW*.5,.43,0x8b6441);
        }
        if(Input.Table){
            D.Frame(33,23,62,62,0x130f11,true);
            D.Frame(126,40,28,28,0x332315,true);
            D.R(96,53.5,28,.5,0xbd8a51);
            for(int i=0;i<3;i++)D.Gem(102+8*i,54,i==1?2.4:1.4,0xdaa969);
        }
        if(SlotCount>=36)D.R(11,Input.Cells[SlotCount-36].Pos.Y-4,170,.48,0x926334);
    }else if(CrbHudTexOk(Atlas)){
        const float AtlasHeight=Atlas->GetSizeY()/5.f;
        DrawTexture(Atlas,D.X,D.Y,316*S,172*S,0,0,1,172.f/AtlasHeight,FLinearColor(1,1,1,.65+.35*t),BLEND_Translucent);
    }else{
        D.Frame(116,15,195,154,0x1c1818,true);
        McText(TEXT("Crafting"),D.X+129*S,D.Y+32*S,Ivory,.84*S);
    }
    float MX=0,MY=0;
    if(auto* PC=GetOwningPlayerController())PC->GetMousePosition(MX,MY);
    FVector2D Mouse(MX,MY);
    int Hover=CrbStacks::Local(H).Open?-1:InventorySlotAt(Mouse);
    float Step=1-FMath::Exp(-18.f*GetWorld()->GetDeltaSeconds());
    const bool Opened=F.Opened!=Input.Opened;
    if(Opened){
        F.Opened=Input.Opened;F.Dragging=false;F.Tilt=0;
        F.CraftSeq=Input.Crafted;F.Craft=-10;
    }
    if(F.CraftSeq!=Input.Crafted){
        F.CraftSeq=Input.Crafted;
        if(Input.CraftMenu==Input.Menu)F.Craft=Now;
    }
    auto Position=[&](int Slot){
        if(Container)return Input.Cells[Slot].Pos;
        FVector2D P(0,0);SlotPos(Slot,P);return P;
    };
    for(int Slot=0;Slot<SlotCount;Slot++){
        if(!Container && Slot>=5 && Slot<=8)continue;
        const int Icon=Input.Icon(Slot);
        if(!St.Slots.IsValidIndex(Icon))continue;
        const auto& Stack=St.Slots[Icon];
        if(Opened){F.Hover[Slot]=0;F.Placed[Slot]=-10;}
        else if(!Stack.Id.IsEmpty() && (Stack.Id!=F.Names[Slot] || Stack.Count>F.Counts[Slot]))F.Placed[Slot]=Now;
        F.Names[Slot]=Stack.Id;F.Counts[Slot]=Stack.Count;
        F.Hover[Slot]+=((Slot==Hover?1.f:0.f)-F.Hover[Slot])*Step;
        const auto P=Position(Slot);
        float x=P.X,y=P.Y,h=F.Hover[Slot];
        if(Enchanting && CrbHudTexOk(Atlas))
            DrawTexture(Atlas,D.X+(x-1.5f)*S,D.Y+(y-1.5f)*S,19*S,19*S,621.f/Atlas->GetSizeX(),366.f/Atlas->GetSizeY(),97.f/Atlas->GetSizeX(),97.f/Atlas->GetSizeY(),FLinearColor::White,BLEND_Translucent);
        else if(Container || !CrbHudTexOk(Atlas))D.Frame(x-1,y-1,18,18,0x171416);
        D.R(x-1,y-1,18,18,0xd7ab63,.19*h);
        D.R(x+8-9*h,y+16,18*h,.7,0xf0c486,h);
        if(Stack.Id.IsEmpty())continue;
        const float Age=FMath::Clamp(float((Now-F.Placed[Slot])/.37),0.f,1.f);
        const float Spring=FMath::Exp(-4.6f*Age)*FMath::Cos(10.f*Age)*(1-Age);
        float Scale=1+.055*h-.24*Spring;
        if(Enchanting && Slot==0 && Altar.Playing(Now)&&!Altar.Still){
            float pulse=FMath::Sin(PI*FMath::Frac(float((Now-Altar.Started)/1.38)));
            y-=pulse*1.7f;Scale+=pulse*.075f;
        }
        ItemIcon(Icon,D.X+(x+8*(1-Scale))*S,D.Y+(y+8*(1-Scale)-h-3*Spring)*S,S*Scale,true);
        ++Drawn.InventoryIcons;
        if(Age<1)for(int i=0;i<6;i++){
            float A=i*1.0472f,Dist=5+Age*7;
            D.R(x+8+Dist*FMath::Cos(A),y+8+Dist*FMath::Sin(A)-3*Age,.61,1.3,0xffd99a,(1-Age)*.84);
        }
    }
    if(!Container){
        #include "CrbPortrait.inl"
        if(Altar.Stage==TEXT("DORMANT")||Altar.Stage==TEXT("AWAKENED")){
            Altar.RingCenter=InvOrigin+FVector2D(16,157)*S;Altar.RingRadius=10*S;
            const bool OverRing=FVector2D::Distance(Mouse,Altar.RingCenter)<Altar.RingRadius;
            D.Frame(5,146,22,22,Altar.Ring?0x432635:0x141014,OverRing);
            D.Frame(28,146,84,22,0x21151f,true);
            for(int k=0;k<32;k++){
                float theta=k*.19634954f;
                D.R(15.53f+4.4f*cosf(theta),157.5f+5.1f*sinf(theta),.94f,1.12f,
                    Altar.Ring?(k>16?0xf1c477:0xb38143):0x715f4e);
            }
            D.Gem(16,152,2.7,Altar.Ring?0xffb955:0x877861);D.Gem(16,152,1.55,Altar.Ring?0xb33843:0x342327);
            bool Sleeping=Altar.Stage==TEXT("DORMANT");
            McText(OverRing?TEXT("Ash Ring"):Sleeping?TEXT("Black Magic - Dormant"):TEXT("Black Magic - Awakened"),D.X+31*S,D.Y+150*S,Ivory,S*.57f);
            McText(OverRing?(Altar.Ring?TEXT("Click to remove"):TEXT("Click to wear")):Sleeping?TEXT("Find the Sorcerer"):Altar.Ring?TEXT("Ring equipped"):TEXT("Ring unequipped"),D.X+31*S,D.Y+159*S,FLinearColor(FColor(199,148,172)),S*.57f);
        }
    }
    const float Age=float(Now-F.Craft);
    if(Age>=0 && Age<1.05f && (!Container || (Input.Table && SlotCount>=10))){
        const auto Out=Position(0)+FVector2D(8,8);
        // Pocket crafting stitches four short threads into the result.
        // Workbench crafting turns nine coals through two counter-rotating seals.
        const int N=Container?9:4;
        for(int i=0;i<N;i++){
            const auto In=Position(i+1)+FVector2D(8,8);
            for(int k=0;k<8;k++){
                float U=(Age-.022f*i-.014f*k)/(Container?.53f:.36f);
                if(U<=0||U>=1)continue;
                float Ease=U*U*(3-2*U);
                FVector2D P=In+(Out-In)*Ease;
                float Arc=FMath::Sin(U*PI);
                P.Y+=Arc*((i%2?1:-1)*(Container?15:8));
                if(Container)P.X+=Arc*FMath::Sin(PI*U*2+i)*6;
                D.R(P.X-.45,P.Y-.45,k?.9:1.6,k?.9:1.6,k?0xd29147:0xffedbd,(1-k*.115)*Arc);
            }
        }
        const float Q=FMath::Clamp((Age-(Container?.28f:.14f))/(Container?.76f:.52f),0.f,1.f);
        if(Q>0&&Q<1){
            const float Power=FMath::Sin(Q*PI);
            for(int i=0;i<(Container?64:24);i++){
                const float Spin=(i%2?1.f:-1.f)*Q;
                const float R=(Container?17.f:10.f)*(1.35f-Q*.65f)+(i%2?1.f:-1.f)*1.75;
                const float A=2*PI*i/(Container?64:24)+Spin;
                const float X=Out.X+R*FMath::Cos(A),Y=Out.Y+R*FMath::Sin(A);
                if(i%8==0)D.Gem(X,Y,Power*1.3,0xffe4a1);
                else D.R(X,Y,.65,.84,i%2?0xf0c789:0xbf813e,Power);
            }
        }
    }
    auto& Selection=CrbStacks::Local(H);
    if(Selection.Open && Selection.Matches(H)){
        using namespace CrbStacks;
        F.Dragging=false;
        auto& Box=Selection.Layout;
        const auto Center=InvOrigin+(Position(Selection.Slot)+FVector2D(8,8))*S;
        const float K=Box.Scale=FMath::Min(.62f*S,FMath::Min(W/420.f,Hh/227.f));
        const float PW=Panel::Width*K,PH=Panel::Height*K;
        const bool Left=Center.X+PW+16*S>W || Center.X>W*.6f;
        const float PX=FMath::Clamp(float(Center.X)+(Left?-PW-12*S:12*S),4*K,W-PW-4*K);
        const float PY=FMath::Clamp(float(Center.Y)-PH*.5f,20*K,Hh-PH-6*K);
        Box.Origin=FVector2D(PX,PY);
        FForge Card{this,PX,PY,K};
        const auto Over=Box.Hit(Mouse);
        const bool Waiting=!Selection.Request.IsEmpty();
        const auto& Item=Selection.Stack;
        const int N=Selection.Amount;
        const float Reveal=FMath::SmoothStep(0.f,.16f,float(Now-Selection.Started));
        const float Breath=.5f+.5f*FMath::Sin(float(Now-Selection.Started)*3.2f);
        auto Inlay=[&](float X,float Y,float SizeX,float SizeY,float U,float V,float DU,float DV,FLinearColor Tint=FLinearColor::White){
            if(!CrbHudTexOk(Atlas))return;
            DrawTexture(Atlas,PX+X*K,PY+Y*K,SizeX*K,SizeY*K,U/Atlas->GetSizeX(),V/Atlas->GetSizeY(),
                DU/Atlas->GetSizeX(),DV/Atlas->GetSizeY(),Tint,BLEND_Translucent);
        };
        auto Caption=[&](FString Text,float X,float Y,float Size,FLinearColor Color){
            McText(Text,PX+(X-McWidth(Text)*Size*.5f)*K,PY+(Y-3.5f*Size)*K,Color,Size*K);
        };
        // Leave the source and its original quantity visible beside the floating panel.
        D.R(-W/S,-Hh/S,3*W/S,3*Hh/S,0x080607,.23f*Reveal);
        const auto P=Position(Selection.Slot);
        D.R(P.X-1,P.Y-1,18,18,0xffb94c,.09f+.06f*Breath);
        for(float Y:{-1.f,16.5f})D.R(P.X-1,P.Y+Y,18,.46,0xffcf7b);
        for(float X:{-1.f,16.5f})D.R(P.X+X,P.Y-1,.46,18,0xffcf7b);
        for(float X:{-1.f,16.5f})for(float Y:{-1.f,16.5f})D.Gem(P.X+X,P.Y+Y,1.18,0xffde93);
        for(int I=1;I<=6;++I)Card.R(-I*.6f,2-I*.38f,116+I*1.2f,87+I*.85f,0x030203,.13f);
        Card.R(0,0,116,87,0x151114);
        // Sample untouched leather and nine-slice the brass rails from the inventory atlas.
        for(int I=0;I<3;++I)for(int J=0;J<3;++J)
            Inlay(1+38*I,1+28*J,38,28,660,226,180,87);
        for(int I=0;I<18;++I){
            Card.R(1,1+I,114,1,0x994c1c,(18-I)*.013f);
            Card.R(1,85-I,114,1,0x060306,(18-I)*.025f);
        }
        Inlay(12,-1,92,5,729,74,189,22);
        Inlay(12,83,92,5,729,818,189,24);
        Inlay(-1,12,5,63,581,166,21,350);
        Inlay(112,12,5,63,1533,166,21,350);
        Inlay(-2,-2,17,18,575,68,93,92);
        Inlay(101,-2,17,18,1466,68,94,92);
        Inlay(-2,71,17,18,575,760,93,92);
        Inlay(101,71,17,18,1466,760,94,92);
        // The crest rises out of the rail. Input bounds never move with the ornament.
        Inlay(27,-13+3*(1-Reveal),62,18,890,3,355,101,FLinearColor(1,1,1,Reveal));
        Inlay(6,5,19,19,1299,151,99,99);
        ItemIcon(Selection.Icon,PX+7.5f*K,PY+6.5f*K,K,false);
        FString Name=Item.Name;
        if(McWidth(Name)>88){
            while(Name.Len() && McWidth(Name)>80)Name.LeftChopInline(1);
            Name+=TEXT("...");
        }
        Caption(Name,63,14,.83,Ivory);
        Inlay(27,21,72,2,623,328,324,15);
        const FLinearColor Pale(FColor(255,235,192)),Dim(FColor(147,126,103));
        Caption(FString::Printf(TEXT("%d / %d"),N,Item.Count),58,33.5f,1.14f,Pale);
        // Inset glass measure. Keep the liquid below the bevel and end stones.
        float Span=58.f*N/Item.Count;
        Card.R(28,40,60,4,0x08070a);
        Card.R(29,40.8f,Span,2.6f,0x9e5421);
        Card.R(29,41,Span,1.25f,0xf4b85b);
        Card.R(29+Span-.6f,40.8f,.65f,2.6f,0xffedb0);
        for(float Y:{40.f,43.5f})Card.R(28,Y,60,.35f,0xb38c54);
        for(float X:{28.f,88.f})Inlay(X-1.7f,39.8f,3.4f,4.3f,321,1016,29,37);
        auto Stroke=[&](float X,float Y,float U,float V,FLinearColor Color,float Weight=.48f){
            DrawLine(PX+X*K,PY+Y*K,PX+U*K,PY+V*K,Color,Weight*K);
        };
        for(const auto& B:Controls){
            const bool Enabled=!Waiting && !(B.Kind==Action::Split && N==Item.Count)
                && !(B.Kind==Action::Less && N==1) && !(B.Kind==Action::More && N==Item.Count);
            const bool Hot=Enabled && Over==B.Kind;
            const float X=B.X+B.W*.5f,Y=B.Y+B.H*.5f;
            const bool Red=B.Kind==Action::Drop;
            const bool Main=Red || B.Kind==Action::Split;
            const auto Ink=!Enabled?Dim:Hot?FLinearColor::White:Ivory;
            if(B.Kind==Action::Cancel){
                Stroke(X-2,Y-2,X+2,Y+2,Ink,.65f);Stroke(X+2,Y-2,X-2,Y+2,Ink,.65f);
            }else if(B.Kind==Action::Less || B.Kind==Action::More){
                Inlay(B.X,B.Y,B.W,B.H,622,367,96,96,Hot?FLinearColor(1.4f,1.2f,1):FLinearColor::White);
                if(Hot)Card.R(B.X+.7f,B.Y+.7f,B.W-1.4f,B.H-1.4f,0xf4a447,.16f);
                Stroke(X-3,Y,X+3,Y,Ink,.88f);
                if(B.Kind==Action::More)Stroke(X,Y-3,X,Y+3,Ink,.88f);
            }else if(!Main){
                Inlay(B.X+2,B.Y+10,B.W-4,1.75f,623,328,324,15,Hot?Pale:Dim);
                Caption(B.Label,X,Y-.6f,.85f,Ink);
                if(Hot)for(float Sign:{-1.f,1.f})Card.Gem(X+Sign*16,Y-.35f,1.05f,0xffd78e);
            }else{
                // Faceted seals, warm bronze for a split and oxblood for a world drop.
                int Base=Red?0x5b1917:0x503622;
                for(int J=0;J<16;++J){
                    float Edge=FMath::Max(0.f,FMath::Abs(J-7.5f)-4);
                    Card.R(B.X+Edge,B.Y+J,B.W-Edge*2,1.1f,Enabled?Base:0x211c19);
                    Card.R(B.X+Edge,B.Y+J,B.W-Edge*2,1.1f,0xffb959,Enabled?((Hot?.14f:0.f)+.012f*(15-J)):0);
                }
                for(float Sign:{-1.f,1.f}){
                    float End=X+Sign*(B.W*.5f-.4f);
                    for(float Side:{-1.f,1.f}){
                        float V=Y+Side*7.5f;
                        Stroke(X,V,End-4*Sign,V,Ink,.32f);
                        Stroke(End-4*Sign,V,End,Y+Side*3.5f,Ink,.32f);
                    }
                    Stroke(End,Y-3.5f,End,Y+3.5f,Ink,.32f);
                    Card.Gem(End-Sign*2,Y,.84f,Hot?0xffeda2:0xaf7944);
                }
                float U=B.X+9;
                if(Red){
                    Stroke(U,Y-3,U,Y+1.5f,Ink,.7f);
                    for(float Side:{-1.f,1.f})Stroke(U,Y+1.7f,U+Side*2.4f,Y-.65f,Ink,.65f);
                    Stroke(U-3,Y+3.5f,U+3,Y+3.5f,Ink,.48f);
                }else for(float Side:{-1.f,1.f}){
                    Stroke(U,Y+3,U,Y,Ink);
                    Stroke(U,Y,U+Side*3,Y-3,Ink);
                    Stroke(U+Side*3,Y-3,U+Side*3,Y-.6f,Ink);
                    Stroke(U+Side*3,Y-3,U+Side*.6f,Y-3,Ink);
                }
                Caption(B.Label,X+4,Y,.97f,Ink);
            }
        }
    }else if(St.Slots.IsValidIndex(41)&&!St.Slots[41].Id.IsEmpty()){
        if(!F.Dragging){F.Pickup=Now;F.Cursor=Mouse;F.Tilt=0;}
        F.Cursor+=(Mouse-F.Cursor)*Step;
        F.Tilt+=Step*(FMath::Clamp(float((Mouse.X-F.Cursor.X)/S)*.76f,-15.f,15.f)-F.Tilt);
        FVector2D Follow=Mouse;
        for(auto& G:F.Ghost){
            if(!F.Dragging)G=Mouse;
            G+=(Follow-G)*(1-FMath::Exp(-31.f*GetWorld()->GetDeltaSeconds()));
            Follow=G;
        }
        F.Dragging=true;
        if(CrbHudTexOk(Items)&&IconCols>0)for(int i=3;i>=0;i--){
            if(FVector2D::DistSquared(Mouse,F.Ghost[i])<S*S)continue;
            float w=Items->GetSizeX(),h=Items->GetSizeY();
            DrawTexture(Items,F.Ghost[i].X-8*S,F.Ghost[i].Y-8*S,16*S,16*S,(41%IconCols)*IconCell/w,(41/IconCols)*IconCell/h,IconCell/w,IconCell/h,FLinearColor(1,.78,.51,.24f-i*.05f),BLEND_Translucent);
        }
        const float Lift=FMath::Clamp(float((Now-F.Pickup)/.28),0.f,1.f);
        const float Size=1.12f-.28f*FMath::Exp(-4*Lift)*FMath::Cos(9*Lift);
        if(CrbHudTexOk(Items) && IconCols>0){
            float w=Items->GetSizeX(), h=Items->GetSizeY();
            for(int Layer=0;Layer<2;Layer++){
                const float x=MX+(Layer?0:1.3f)*S,y=MY+(Layer?-1.f:1.6f)*S;
                DrawTexture(Items,x-8*Size*S,y-8*Size*S,16*Size*S,16*Size*S,(41%IconCols)*IconCell/w,
                    (41/IconCols)*IconCell/h,IconCell/w,IconCell/h,Layer?FLinearColor::White:FLinearColor(0,0,0,.52),
                    BLEND_Translucent,1,false,F.Tilt,FVector2D(.5,.5));
            }
            if(St.Slots[41].Count>1)McText(FString::FromInt(St.Slots[41].Count),MX+2*S,MY+2*S,Ivory,.9*S);
        }
    }else{
        F.Dragging=false;
        if(Hover>=0&&St.Slots.IsValidIndex(Input.Icon(Hover))){
            FString Label=St.Slots[Input.Icon(Hover)].Name;
            if(!Container&&Label.IsEmpty()&&((Hover>=5&&Hover<=8)||Hover==45)){
                const TCHAR* Parts[]={TEXT("Head"),TEXT("Chest"),TEXT("Legs"),TEXT("Feet"),TEXT("Off hand")};
                Label=Parts[Hover==45?4:Hover-5];
            }
            if(!Label.IsEmpty()){
                float f=.84f*S,w=McWidth(Label)*f;
                float tx=FMath::Max(3*S,FMath::Min(MX+9*S,W-w-6*S)),ty=FMath::Max(5*S,MY-14*S);
                D.Frame((tx-D.X)/S-3,(ty-D.Y)/S-3,w/S+6,13,0x171216);
                McText(Label,tx,ty,Ivory,f);
            }
        }
    }

    if(Enchanting && Altar.Guide>=0 && Altar.Ask<0 && !Altar.Playing(Now)){
        // Draw above item sprites and tooltips. Only the card intercepts clicks.
        const int page=Altar.Guide;
        const float left=Altar.GuideX();
        const float glow=Altar.Still?.9f:.8f+.18f*FMath::Sin(float(FMath::Fmod(Now,10.))*3.141593f);
        const int gold=0xeabb70;
        const float cx=page==0?45:page==1?159:247;
        const float cy=page==0?58:page==1?67:44;
        const float rx=page==0?22:page==1?11:55;
        const float ry=page==0?38:page==1?11:29;
        for(int h:{-1,1})for(int v:{-1,1}){
            const float x=cx+rx*h,y=cy+ry*v;
            D.R(h<0?x:x-6,y,6,.73,gold,glow);
            D.R(x,v<0?y:y-6,.73,6,gold,glow);
        }
        const float tx=FMath::Min(left+139.f,cx+rx-4);
        D.R(tx,cy+ry,.45,103-cy-ry,gold,.88);
        D.Gem(tx,cy+ry,1.65,gold);
        D.Frame(left,117,147,42,0x171017,true);
        D.Gem(tx,117,1.8,gold);
        const TCHAR* heads[]={TEXT("1 / 3   Worn armor"),TEXT("2 / 3   Lapis lazuli"),TEXT("3 / 3   Bind the enchantment")};
        const TCHAR* tips[]={TEXT("Leave the item slot empty. Double-click"),TEXT("Choose Yes, then add lapis here."),TEXT("Choose a tier to spend levels and lapis.")};
        const TCHAR* more[]={TEXT("a piece on your character to select it."),TEXT("Keep all 15 bookshelves unobstructed."),TEXT("Your armor stays equipped.")};
        auto Hint=[&](const TCHAR* Words,float x,float y,float scale,int color){
            FLinearColor C(FColor((color>>16)&255,(color>>8)&255,color&255));
            McText(Words,D.X+(left+x)*S,D.Y+y*S,C,FMath::Min(scale,135.f/FMath::Max(1.f,float(McWidth(Words))))*S);
        };
        Hint(heads[page],6,121,.68,gold);
        Hint(tips[page],6,130,.61,0xffedcb);
        Hint(more[page],6,137,.61,0xffedcb);
        D.R(left+5,145,137,.34,gold,.53);
        Hint(TEXT("Skip guide"),6,149,.61,0xc0a481);
        Hint(page==2?TEXT("Done"):TEXT("Next  >"),109,149,.66,gold);
    }
