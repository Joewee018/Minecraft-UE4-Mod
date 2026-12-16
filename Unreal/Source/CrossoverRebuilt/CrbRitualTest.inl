if(Suite==TEXT("ritual")){
    auto Args=MakeShared<FJsonObject>();Args->SetStringField(TEXT("id"),TEXT("ritual"));
    AddCommand(TEXT("fixture.toggle"),Args,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Private enchanting laboratory"));});
    Wait(2);
    auto Lab=[this](FString Op){
        AddCommand(Op,nullptr,[this,Op](bool Ok,const FCrbResult*){Check(Ok,Op);});
        Wait(.65f);
    };
    Lab(TEXT("test.ritual.open"));
    Lab(TEXT("test.ritual.fill"));
    Lab(TEXT("test.ritual.block"));
    Lab(TEXT("test.ritual.reject"));
    Add(TEXT("check obstruction"),[]{},[this](float T){
        auto& R=CrbRitual::Local(Host);
        if(T<1)return false;
        Check(R.Open&&R.Lab&&R.Power>=0&&R.Power<15&&!R.Offers[2].Allowed && R.Lapis==64 && R.Xp==60,
            FString::Printf(TEXT("Obstructed shelf prevents payment. Power %d, lapis %d, levels %d"),R.Power,R.Lapis,R.Xp));
        Shot(TEXT("incomplete"));return true;
    },5);
    Lab(TEXT("test.ritual.clear"));
    Add(TEXT("inspect offers"),[]{},[this](float T){
        if(T<1.4)return false;
        auto& R=CrbRitual::Local(Host);
        Check(R.Power==15&&R.Offers[2].Allowed&&R.Offers[2].Cost==30,TEXT("Restored 15 bookshelves, level 30 offer"));
        Check(R.Scale>0&&R.Hit(R.Origin+FVector2D(220,61)*R.Scale)==2,TEXT("Tier three hit region"));
        Check(Host->Textures.Get(TEXT("crb:inventory_player"))!=nullptr,TEXT("Live portrait"));
        auto* Book=Host->Textures.Get(TEXT("crb:ritual_book"));
        Check(Book && Book->GetSizeX()==320 && Book->GetSizeY()==224,TEXT("Book target matches its independent capture dimensions"));
        Check(Host->Textures.Get(TEXT("crb:inscriptions")) && Host->Textures.Get(TEXT("crb:textures/gui/sanctum.png")),TEXT("Lettering and library resident"));
        Check(R.Ambient==15,TEXT("Nearby table light responds to restored shelves"));
        TSet<FString> Keys;TSet<int> Motifs;
        for(auto& E:CrbRitual::Seals){Keys.Add(E.Key);Motifs.Add(int(E.Motif));}
        Check(Keys.Num()==39 && Motifs.Num()==39,TEXT("39 unique enchantments and motifs"));
        Shot(TEXT("ritual-menu"));return true;
    },6);
    Add(TEXT("menu exposure"),[]{},[this](float T){
        if(T<.65)return false;
        Check(LastShotLuma.bOk && LastShotLuma.Blown<.006f,TEXT("No large clipped highlights in menu"));
        return true;
    },4);
    Add(TEXT("double submit"),[this]{
        auto& R=CrbRitual::Local(Host);
        auto Buy=MakeShared<FJsonObject>();
        Buy->SetNumberField(TEXT("menu"),R.Menu);Buy->SetNumberField(TEXT("revision"),R.Revision);
        Buy->SetNumberField(TEXT("option"),2);
        Host->SendCommand(TEXT("ritual.choose"),Buy);
        Host->SendCommand(TEXT("ritual.choose"),Buy);
    },[this](float T){return CrbRitual::Local(Host).Count>0||T>3;},6);
    Add(TEXT("receipt"),[]{},[this](float T){
        if(T<.65)return false;
        auto& R=CrbRitual::Local(Host);
        Check(R.Xp==57 && R.Lapis==61 && R.Count==1 && !R.Results.IsEmpty(),
            FString::Printf(TEXT("Single real payment. Levels %d, lapis %d, receipts %d, enchants %d"),R.Xp,R.Lapis,R.Count,R.Results.Num()));
        float X=0,Y=0;
        bool Tracked=CrbRitual::Grip(Host->Textures.Pixels(TEXT("crb:inventory_player")),X,Y);
        Check(Tracked,FString::Printf(TEXT("Grip projected into live portrait at %.2f %.2f"),X,Y));
        Shot(TEXT("receipt"));return true;
    },5);
    Wait(2.5);
    Add(TEXT("preview"),[this]{auto& R=CrbRitual::Local(Host);CrbRitual::Simulate(R,7,FPlatformTime::Seconds());},
        [this,Index=0,LastPose=0,LastPage=0,PoseUpdates=0,PageUpdates=0,Ordered=true](float T) mutable {
            auto& R=CrbRitual::Local(Host);
            if(T>3.5f && T<7.35f){
                auto CountUpdate=[&](const TCHAR* Key,int& Prior,int& Updates){
                    if(const auto* Frame=Host->Textures.Find(Key)){
                        if(Frame->Generation<Prior)Ordered=false;
                        if(Frame->Generation>Prior)++Updates;
                        Prior=Frame->Generation;
                    }
                };
                CountUpdate(TEXT("crb:inventory_player"),LastPose,PoseUpdates);
                CountUpdate(TEXT("crb:ritual_book"),LastPage,PageUpdates);
            }
            if(T>=Index*.16f && T<R.Duration() && PendingShot.IsEmpty())Shot(FString::Printf(TEXT("oath-%03d"),Index++));
            if(T<R.Duration()+.6f || !PendingShot.IsEmpty())return false;
            Check(!R.Playing(FPlatformTime::Seconds()) && R.Open,TEXT("Reveal ended and table remains open"));
            Check(Ordered && PoseUpdates>4 && PageUpdates>4,FString::Printf(TEXT("During discovery text, %d portrait and %d book updates, ordered=%d"),PoseUpdates,PageUpdates,int(Ordered)));
            Shot(TEXT("restored"));
            Check(Index>4 && R.Demo && R.Count==1 && R.Xp==57 && R.Lapis==61 && !Host->FramesRejected,
                FString::Printf(TEXT("Cosmetic discovery. %d samples, no new receipt or frame loss"),Index));
            return true;
        },18);
    Wait(.65f);
    Add(TEXT("uninterrupted discovery"),[this]{CrbRitual::Simulate(CrbRitual::Local(Host),7,FPlatformTime::Seconds());},
        [this,Frames=0,Poses=0,Books=0,P=0,B=0,Last=0.f,Gap=0.f](float T) mutable{
            if(T>=3.45f && T<7.45f){
                ++Frames;
                if(Last>0)Gap=FMath::Max(Gap,T-Last);
                Last=T;
                if(auto* Info=Host->Textures.Find(TEXT("crb:inventory_player"))){
                    if(Info->Generation>P)++Poses;
                    P=Info->Generation;
                }
                if(auto* Info=Host->Textures.Find(TEXT("crb:ritual_book"))){
                    if(Info->Generation>B)++Books;
                    B=Info->Generation;
                }
            }
            if(T<7.98)return false;
            Check(Poses>=12 && Books>=10 && Gap<.45f,FString::Printf(TEXT("4s no capture, %d game frames, %d poses, %d books, maximum gap %.3fs"),Frames,Poses,Books,Gap));
            return true;
        },15);
    Lab(TEXT("test.ritual.wear"));
    Add(TEXT("armor guide"),[this]{CrbRitual::Local(Host).Guide=0;},[this](float T){
        if(T<.46)return false;
        auto& R=CrbRitual::Local(Host);
        Check(R.Hit(R.Origin+FVector2D(130,151)*R.Scale)==12,TEXT("Guide Next button"));
        Shot(TEXT("guide"));return true;
    },4);
    Wait(.6);
    Add(TEXT("body confirmation"),[]{},[this](float T){
        auto& R=CrbRitual::Local(Host);
        if(T<.6)return false;
        R.Guide=-1;R.Ask=R.Body(R.Origin+FVector2D(45,31)*R.Scale);
        Check(R.Ask==0 && R.Hit(R.Origin+FVector2D(220,63)*R.Scale)==9,TEXT("Helmet and Yes targets"));
        Shot(TEXT("confirm"));return true;
    },4);
    Wait(.6);
    auto Request=[this](int Option){
        Add(TEXT("armor input"),[this,Option]{
            auto& R=CrbRitual::Local(Host);R.Ask=-1;
            auto Buy=MakeShared<FJsonObject>();
            Buy->SetNumberField(TEXT("menu"),R.Menu);Buy->SetNumberField(TEXT("revision"),R.Revision);
            Buy->SetNumberField(TEXT("option"),Option);
            Host->SendCommand(TEXT("ritual.choose"),Buy);
        },[](float T){return T>.45f;},5);
    };
    Request(3);
    Add(TEXT("helmet preview"),[]{},[this](float T){
        auto& R=CrbRitual::Local(Host);
        if(T<.5 || (R.Worn!=0 && T<3))return false;
        Check(R.Worn==0 && R.Offers[0].Allowed && R.Xp==57 && R.Lapis==61,TEXT("In-place preview spends nothing"));
        Shot(TEXT("worn-offers"));return true;
    },6);
    Wait(.4);Request(0);
    Add(TEXT("helmet payment"),[]{},[this](float T){
        auto& R=CrbRitual::Local(Host);
        if((R.Count<2 || FPlatformTime::Seconds()-R.Started<.73) && T<3)return false;
        Check(R.CastPart==0 && R.Count==2 && R.Xp==56 && R.Lapis==60,TEXT("One helmet receipt and one payment"));
        Shot(TEXT("worn-glow"));return true;
    },6);
    Lab(TEXT("test.ritual.worn"));
    Lab(TEXT("test.ritual.mage"));
    Add(TEXT("close"),[this]{if(Host->bInventoryOpen)Host->ToggleInventory();},[](float T){return T>.9;},4);
    Lab(TEXT("test.ritual.lesson"));
    Add(TEXT("ring appears"),[this]{if(!Host->bInventoryOpen)Host->ToggleInventory();},[this](float T){
        if(T<1.2)return false;
        auto& R=CrbRitual::Local(Host);
        Check(R.Stage==TEXT("AWAKENED") && R.Ring && R.RingRadius>0,TEXT("Lesson completed and ring equipped"));
        Shot(TEXT("ring"));return true;
    },5);
    Wait(.65);
    Lab(TEXT("oath.ring"));
    Add(TEXT("unequip"),[]{},[this](float T){
        if(T<.4)return false;
        Check(!CrbRitual::Local(Host).Ring,TEXT("Ring toggles off"));
        if(Host->bInventoryOpen)Host->ToggleInventory();
        return true;
    },5);
    AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
    Wait(.7);
    Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);
    return;
}
