// Private to CrbHost. The bridge, mesh pump and texture uploads keep running under this layer.
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "ImageUtils.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"

namespace CrbFront
{
enum class Page { Boot, Title, NewGame, Saves, Options, Credits, Network, Hosted, Error };
struct Rect { float X,Y,W,H; };
static constexpr Rect Buttons[]={
    {648,343,378,70},{657,416,358,64},{662,483,348,60},
    {665,547,342,61},{674,612,324,56},{676,671,320,59},{1300,22,352,80}
};
static constexpr const TCHAR* Graphics[]={TEXT("EnhancedLighting"),TEXT("DynamicShadows"),TEXT("ScreenReflections")};
static constexpr const TCHAR* Names[]={TEXT("Continue"),TEXT("Select World"),TEXT("New Game"),TEXT("Multiplayer"),TEXT("Settings"),TEXT("Credits"),TEXT("Quit")};
struct Layout
{
    float K,X,Y;
    explicit Layout(const FGeometry& G){
        auto Size=G.GetLocalSize();
        K=FMath::Max(.01f,FMath::Min(float(Size.X)/1672.f,float(Size.Y)/941.f));
        X=(Size.X-1672*K)*.5f;Y=(Size.Y-941*K)*.5f;
    }
};
class SFront final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFront){} SLATE_END_ARGS()
    void Construct(const FArguments&,ACrbHost* Owner,bool Automated){
        Host=Owner; Smoke=Automated;
        Host->Textures.KeepPixels(AtlasName);
        for(auto Name:{TEXT("Loading"),TEXT("Vale"),TEXT("Buttons"),TEXT("Hearth")}){
            auto* Tex=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Frontier")/(FString(Name)+TEXT(".png")));
            Keep.Emplace(Tex);
            FSlateBrush B;
            B.DrawAs=ESlateBrushDrawType::Image;
            B.SetResourceObject(Tex);
            Art.Add(B);
        }
        ForceVolatile(true);
    }
    FVector2D ComputeDesiredSize(float) const override {return FVector2D(1672,941);}
    bool SupportsKeyboardFocus() const override {return true;}
    bool Done=false;
    void Return(){
        if(Smoke)Stage=8;
        // The loaded world remains available to Continue. Minecraft's native pause saves singleplayer.
        Done=Joining=Changing=false;
        Info.Empty();Pending.Empty();Files.Reset();Offset=0;
        ExitTime=Finish=Speed=Stable=Progress=0;
        SetRenderOpacity(1.f);
        Pause(true);
        Returning=true;
        Message=TEXT("Reading saved worlds");
        Open(Page::Boot);
    }
    void Advance(float Dt){
        const auto& S=Host->GetState();
        const double Now=FPlatformTime::Seconds();
        Time+=Dt; Age+=Dt;
        UpdateFont();
        const bool Connected=Host->Link() && Host->Link()->GetState()==ECrbLinkState::Connected;
        if(!Connected && (View!=Page::Boot || Returning) && !Joining){
            Returning=false;
            Pending.Empty();Info.Empty();Joining=false;
            Open(Page::Boot);Finish=Speed=Stable=Progress=0;
        }
        if(!Pending.IsEmpty()){
            if(auto* R=Host->FindResult(Pending)){
                Pending.Empty();
                if(!R->bOk){Joining=false;Message=R->Message;Open(Page::Error);}
                else if(R->Op==TEXT("home.lan")){Message=R->Message;Open(Page::Hosted);}
                else {Stable=0;Age=0;}
            }else if(Now-Sent>(Joining?120.:30.)){Pending.Empty();Joining=false;Message=TEXT("Minecraft did not respond.");Open(Page::Error);}
        }
        if(View==Page::Boot){
            const bool Player=Connected && Pending.IsEmpty() && S.bValid && (Now-Host->LastStateTime<2.5 || (Joining && !Changing)) &&
                !S.MapWorld.IsEmpty() && (!Joining || !Changing ||
                    (!S.SaveId.IsEmpty() && S.SaveId!=OldId && (RequestedId.IsEmpty() || S.SaveId==RequestedId)));
            if(Joining && Age>120 && Pending.IsEmpty()){
                Joining=false;Message=TEXT("World did not finish opening.");Open(Page::Error);return;
            }
            const bool Atlas=Player && Host->Textures.Get(TEXT("minecraft:textures/atlas/blocks.png"));
            const int32 Count=Atlas?Host->World.NumMeshed():0;
            const bool Ready=(Count>=20 || (Count>0 && Age>5.f && Count==Host->World.NumSections())) &&
                Host->World.TotalTriangles()>0 && Host->Avatar.FramesApplied>0;
            Stable=Ready?Stable+Dt:0;
            if(Ready && Progress>.985f)Finish=FMath::Min(.48f,Finish+Dt);
            else if(!Ready)Finish=0;
            Message=Returning?TEXT("Reading saved worlds"):!Connected?TEXT("Waiting for Minecraft"):!Player?TEXT("Opening the world"):
                !Atlas?TEXT("Preparing materials"):!Ready?TEXT("Building the landscape"):TEXT("Entering the vale");
            float Goal=!Connected?.10f:!Player?.28f:!Atlas?.46f:.53f+.38f*FMath::Min(1.f,Count/20.f);
            if(Ready || Returning)Goal=1;
            // Critically damped, monotonic progress. Network jitter should not pull the gold back.
            Goal=FMath::Max(Goal,Progress);
            const float Step=FMath::Min(.075f,Dt);
            const float Distance=Progress-Goal, V=Speed+9.f*Distance;
            const float Decay=FMath::Exp(-9.f*Step);
            Progress=FMath::Clamp(Goal+(Distance+Step*V)*Decay,Progress,Goal);
            Speed=(Speed-Step*9.f*V)*Decay;
            if((Returning && Connected) || (Stable>.95f && Finish>=.48f && Host->Avatar.FramesReceived>10)){
                if(Joining){
                    ExitTime+=Step;
                    SetRenderOpacity(1-FMath::SmoothStep(0.f,.38f,ExitTime));
                    Done=ExitTime>=.38f;
                    return;
                }
                if(Info.IsEmpty()){Info=Host->SendCommand(TEXT("home.info"));Sent=Now;}
                if(auto* R=Host->FindResult(Info)){
                    Info.Empty();
                    if(R->bOk){
                        PlayerName=Str(R->Json,TEXT("player"));
                        ActiveId=Str(R->Json,TEXT("saveId"));
                        Files.Reset();
                        const TArray<TSharedPtr<FJsonValue>>* List=nullptr;
                        if(R->Json->TryGetArrayField(TEXT("files"),List))for(auto& Entry:*List)Files.Add(Entry->AsString());
                        if(!Returning)Pause(true);
                        Returning=false;
                        Open(Page::Title);
                        UE_LOG(LogTemp,Display,TEXT("Frontier title ready: %d meshed, %d saves"),Count,Files.Num());
                    }else {Returning=false;Message=R->Message;Open(Page::Error);}
                }else if(Now-Sent>6)Info.Empty();
            }
        }
        for(int I=0;I<7;++I)Glow[I]=FMath::FInterpTo(Glow[I],I==Pick?1.f:0.f,Dt,13.f);
        if(Smoke){
            if(Stage==0 && Time>.68f){Capture(TEXT("Loading"));Stage++;}
            else if(Stage==1 && View==Page::Title && Age>.9f){Capture(TEXT("Title"));Stage++;}
            else if(Stage==2 && Age>1.4f){Select(4);Stage++;}
            else if(Stage==3 && Age>.55f){Capture(TEXT("Settings"));Stage++;}
            else if(Stage==4 && Age>1.f){Back();Select(2);Stage++;}
            else if(Stage==5 && Age>.65f){Capture(TEXT("NewGame"));Stage++;}
            else if(Stage==6 && Age>1.f){Back();Select(0);Stage++;}
            else if(Stage==7 && Joining && Age>.62f){Capture(TEXT("Entering"));Stage++;}
            else if(Stage==8 && View==Page::Title && Age>.6f){
                Select(1);Stage++;
            }else if(Stage==9 && View==Page::Saves && Age>.7f){
                Capture(TEXT("Worlds"));Stage++;
            }else if(Stage==10 && View==Page::Saves && Age>1.2f){
                // Only a prepared disposable test save may be selected automatically.
                int Index=Files.IndexOfByKey(FString(TEXT("CRB-Menu-Test")));
                if(Index>=0){
                    Offset=(Index/5)*5;Open(Page::Saves);Select(Index-Offset);
                }else {Back();Select(0);}
                Stage++;
            }
        }
    }
    FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override {
        if(!E.GetCursorDelta().IsNearlyZero()){int I=Hit(G,E);if(I>=0)Pick=I;}
        return FReply::Handled();
    }
    FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override {
        int I=Hit(G,E);
        if(E.GetEffectingButton()==EKeys::LeftMouseButton && I>=0)Select(I);
        else if(E.GetEffectingButton()==EKeys::RightMouseButton)Back();
        return FReply::Handled();
    }
    FReply OnKeyDown(const FGeometry&,const FKeyEvent& E) override {
        const auto Key=E.GetKey();
        if(Key==EKeys::Up || Key==EKeys::W || Key==EKeys::Gamepad_DPad_Up)Pick=(Pick+CountRows()-1)%CountRows();
        else if(Key==EKeys::Down || Key==EKeys::S || Key==EKeys::Gamepad_DPad_Down)Pick=(Pick+1)%CountRows();
        else if(!E.IsRepeat()){
            if(Key==EKeys::Enter || Key==EKeys::SpaceBar || Key==EKeys::Gamepad_FaceButton_Bottom)Select(Pick);
            if(Key==EKeys::Escape || Key==EKeys::Gamepad_FaceButton_Right)Back();
        }
        return FReply::Handled();
    }
    void Pause(bool On){
        auto Args=MakeShared<FJsonObject>();Args->SetBoolField(TEXT("on"),On);
        Host->SendCommand(TEXT("game.pause"),Args);
    }
private:
    ACrbHost* Host=nullptr;
    TArray<TStrongObjectPtr<UTexture2D>> Keep;
    TArray<FSlateBrush> Art;
    Page View=Page::Boot;
    FString Info,PlayerName,Message,Pending,OldId,ActiveId,RequestedId;
    TArray<FString> Files,Rows;
    int32 Pick=0,Offset=0,Stage=0;
    float Time=0,Age=0,Progress=0,Stable=0,Finish=0,Speed=0,Glow[7]={};
    double Sent=0;
    bool Smoke=false,Joining=false,Changing=false,Returning=false;
    float ExitTime=0;
    FString Destination;
    const FString AtlasName=TEXT("minecraft:textures/font/ascii.png");
    TWeakObjectPtr<UTexture2D> Bitmap;
    uint8 AdvancePx[256]={};
    void UpdateFont(){
        UTexture2D* Tex=Host->Textures.Get(AtlasName);
        if(!Tex || Bitmap.Get()==Tex)return;
        const auto* Px=Host->Textures.Pixels(AtlasName);
        if(!Px || Px->Num()!=65536 || Tex->GetSizeX()!=128 || Tex->GetSizeY()!=128)return;
        for(int I=0;I<256;++I){
            int Width=0;
            for(int X=7;X>=0 && !Width;--X)for(int Y=0;Y<8;++Y)
                if((*Px)[((I/16*8+Y)*128+I%16*8+X)*4+3]){Width=X+1;break;}
            AdvancePx[I]=I==32?4:Width+1;
        }
        Bitmap=Tex;
    }
    static FString WorldLabel(FString Name){
        if(Name.StartsWith(TEXT("crb-superflat-")))Name=TEXT("Superflat");
        if(Name==TEXT("crb-woodland"))Name=TEXT("Woodland");
        return Name;
    }
    FString CurrentWorld()const{
        const auto& S=Host->GetState();
        return WorldLabel(S.SaveId==TEXT("crb-woodland")?S.SaveId:S.MapWorld);
    }
    void Enter(FString Target=FString()){
        Changing=!Target.IsEmpty();
        Destination=Changing?WorldLabel(Target):CurrentWorld();
        Joining=true;Finish=Speed=Stable=Progress=ExitTime=0;
        Message=TEXT("Opening the world");
        Open(Page::Boot);
    }
    void Capture(const TCHAR* Name){
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString(Name)+TEXT(".png")),true,false);
    }
    int CountRows()const{return View==Page::Title?7:FMath::Max(1,Rows.Num());}
    Rect Region(int I)const{
        if(View==Page::Title)return {646,347.f+I*64,380,54};
        if(View==Page::Boot)return {676,893,320,45};
        return {117,319.f+I*68.f,593,60};
    }
    int Hit(const FGeometry& G,const FPointerEvent& E)const{
        Layout L(G);auto P=G.AbsoluteToLocal(E.GetScreenSpacePosition());
        float X=(P.X-L.X)/L.K,Y=(P.Y-L.Y)/L.K;
        if(View==Page::Boot)return -1;
        if(View==Page::Title){
            const auto& R=Buttons[6];
            if(X>=R.X && X<=R.X+R.W && Y>=R.Y && Y<=R.Y+R.H)return 1;
        }
        for(int I=0;I<CountRows();I++){auto R=Region(I);if(X>=R.X && X<=R.X+R.W && Y>=R.Y && Y<=R.Y+R.H)return I;}
        return -1;
    }
    bool Setting(int I)const{
        bool On=true;GConfig->GetBool(TEXT("CrossoverGraphics"),Graphics[I],On,GGameUserSettingsIni);return On;
    }
    void Open(Page P){
        Age=0;Pick=0;View=P;Rows.Reset();
        switch(P){
            case Page::NewGame:Rows={TEXT("Campaign     /     Survival"),TEXT("Free Roam     /     Creative")};break;
            case Page::Options:Rows={TEXT("Enhanced lighting"),TEXT("Dynamic shadows"),TEXT("Screen reflections"),TEXT("Optimum Realism")};break;
            case Page::Saves:
                for(int I=Offset;I<FMath::Min(Offset+5,Files.Num());++I)
                    Rows.Add(WorldLabel(Files[I])+(Files[I]==ActiveId?TEXT("   /   Current"):TEXT("")));
                if(Files.Num()>5)Rows.Add(Offset+5>=Files.Num()?TEXT("First page"):TEXT("Next page"));
                break;
            case Page::Network:Rows.Add(TEXT("Open this world to LAN"));break;
            case Page::Hosted:Rows.Add(TEXT("Enter world"));break;
            default:break;
        }
        if(P!=Page::Boot && P!=Page::Title)Rows.Add(TEXT("Back"));
    }
    void Back(){
        if(!Pending.IsEmpty())return;
        if(View==Page::Boot){if(!Returning)Host->QuitGame();return;}
        if(View!=Page::Title)Open(Page::Title);
    }
    void Select(int I){
        if(Done || Host->bQuitting || !Pending.IsEmpty() || I<0 || I>=CountRows())return;
        if(View==Page::Boot)return;
        if(View==Page::Title){
            switch(I){
                case 0:Enter();break;
                case 1:Offset=0;Open(Page::Saves);break;
                case 2:Open(Page::NewGame);break;
                case 3:Open(Page::Network);break;
                case 4:Open(Page::Options);break;
                case 5:Open(Page::Credits);break;
                case 6:Host->QuitGame();break;
            }
        }else if(I==Rows.Num()-1)Back();
        else if(View==Page::Options){
            if(I<3){
                GConfig->SetBool(TEXT("CrossoverGraphics"),Graphics[I],!Setting(I),GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
            }else{
                auto& Pack=CrbSurvival::Local(Host);
                if(Pack.Installed && !Pack.Switching){
                    Pack.Switching=true;Pack.Requested=FPlatformTime::Seconds();
                    auto Args=MakeShared<FJsonObject>();Args->SetBoolField(TEXT("enabled"),!Pack.Optimum);
                    Host->SendCommand(TEXT("pack.optimum"),Args);
                }
            }
        }else if(View==Page::Hosted)Enter();
        else{
            if(View==Page::Saves && Files.Num()>5 && I==Rows.Num()-2){Offset=(Offset+5>=Files.Num()?0:Offset+5);Open(View);return;}
            OldId=Host->GetState().SaveId;
            RequestedId.Empty();
            if(View==Page::Saves){
                if(!Files.IsValidIndex(Offset+I))return;
                RequestedId=Files[Offset+I];
                if(RequestedId==OldId){Enter();return;}
            }
            auto Args=MakeShared<FJsonObject>();
            if(View==Page::Saves)Args->SetStringField(TEXT("id"),Files[Offset+I]);
            if(View==Page::NewGame)Args->SetStringField(TEXT("id"),I?TEXT("creative"):TEXT("survival"));
            Sent=FPlatformTime::Seconds();
            Pending=Host->SendCommand(View==Page::Network?TEXT("home.lan"):View==Page::Saves?TEXT("home.open"):TEXT("home.new"),Args);
            if(View==Page::Saves)Enter(Files[Offset+I]);
            else if(View==Page::NewGame)Enter(I?TEXT("Creative"):TEXT("Survival"));
        }
    }

    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool)const override{
        const float Alpha=Style.GetColorAndOpacityTint().A;
        Layout L(G);
        const auto White=FLinearColor::White;
        const FLinearColor Gold(1,.68,.30),Ivory(1,.862,.62),Night(.005,.006,.009,1);
        auto Geo=[&](Rect R){return G.ToPaintGeometry(FVector2f(R.W*L.K,R.H*L.K),FSlateLayoutTransform(FVector2f(L.X+R.X*L.K,L.Y+R.Y*L.K)));};
        auto Box=[&](Rect R,FLinearColor C){
            C.A*=Alpha;
            FSlateDrawElement::MakeBox(Out,Layer,Geo(R),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,C);
        };
        auto Image=[&](int Id,Rect R,Rect UV,FLinearColor Color){
            if(!Keep[Id].IsValid())return;
            Color.A*=Alpha;
            FSlateBrush B=Art[Id];
            B.SetUVRegion(FBox2f({UV.X/1672,UV.Y/941},{(UV.X+UV.W)/1672,(UV.Y+UV.H)/941}));
            FSlateDrawElement::MakeBox(Out,Layer,Geo(R),&B,ESlateDrawEffect::None,Color);
        };
        auto Text=[&](FString Value,float X,float Y,float Size,FLinearColor Color,float Width){
            Color.A*=Alpha;
            if(auto* Tex=Bitmap.Get()){
                const float Dot=FMath::Max(1,FMath::RoundToInt(Size*L.K/7.f));
                int Units=-1;bool Supported=true;
                for(TCHAR Ch:Value){
                    int Index=CrbMcUi::Glyph(Ch);
                    if(Index<0 || AdvancePx[Index]<=1){Supported=false;break;}
                    Units+=AdvancePx[Index];
                }
                if(Supported){
                    int Limit=FMath::FloorToInt(Width*L.K/Dot);
                    if(Units>Limit){
                        int Ellipsis=3*AdvancePx[46];
                        while(!Value.IsEmpty() && Units+Ellipsis>Limit){
                            Units-=AdvancePx[CrbMcUi::Glyph(Value[Value.Len()-1])];Value.LeftChopInline(1);
                        }
                        Value+=TEXT("...");Units+=Ellipsis;
                    }
                    FSlateBrush Glyph;Glyph.DrawAs=ESlateBrushDrawType::Image;Glyph.SetResourceObject(Tex);
                    for(int Pass=1;Pass>=0;--Pass){
                        float Pen=FMath::RoundToFloat(L.X+L.K*X-Units*Dot*.5f)+Pass*Dot;
                        float Top=FMath::RoundToFloat(L.Y+L.K*Y-3.5f*Dot)+Pass*Dot;
                        for(TCHAR Ch:Value){
                            int Index=CrbMcUi::Glyph(Ch);
                            if(Index!=32){
                                FVector2f UV(Index%16/16.f,Index/16/16.f);
                                Glyph.SetUVRegion(FBox2f(UV,UV+FVector2f(.0625f,.0625f)));
                                auto At=G.ToPaintGeometry(FVector2f(Dot*8,Dot*8),FSlateLayoutTransform(FVector2f(Pen,Top)));
                                FSlateDrawElement::MakeBox(Out,Layer,At,&Glyph,ESlateDrawEffect::None,
                                    Pass?FLinearColor(.018f,.009f,.004f,Color.A):Color);
                            }
                            Pen+=AdvancePx[Index]*Dot;
                        }
                        ++Layer;
                    }
                    return;
                }
            }
            // The client can take several seconds to send the font atlas.
            // A tiny boot alphabet keeps the status legible during that gap.
            if(View==Page::Boot && !Bitmap.IsValid()){
                static const uint8 Rows7[][7]={
                    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
                    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
                    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
                    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
                    {17,27,21,17,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
                    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
                    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
                    {17,17,17,17,17,10,4},{17,17,17,17,21,27,17},{17,17,10,4,10,17,17},
                    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{1,1,2,4,8,16,16},{0,0,0,0,0,0,4}
                };
                float D=FMath::Max(1,FMath::RoundToInt(Size*L.K/7.f))/L.K;
                float Pen=X-(Value.Len()*6-1)*D*.5f;
                for(TCHAR Ch:Value.ToUpper()){
                    int Index=Ch=='/'?26:Ch=='.'?27:int(Ch)-65;
                    if(Index>=0 && Index<28)for(int Row=0;Row<7;++Row){
                        int Mask=Rows7[Index][Row];
                        for(int Col=0;Col<5;++Col)if(Mask&(16>>Col)){
                            int Start=Col;
                            while(Col<4 && (Mask&(8>>Col)))++Col;
                            Box({Pen+Start*D,Y+(Row-3.5f)*D,(Col-Start+1)*D,D},Color);
                        }
                    }
                    Pen+=D*6;
                }
                return;
            }
            auto Font=FCoreStyle::GetDefaultFontStyle("Regular",FMath::Max(8,FMath::RoundToInt(Size*L.K)));
            const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            while(Value.Len()>3 && Measure->Measure(Value,Font).X>Width*L.K){Value.LeftChopInline(4);Value+=TEXT("...");}
            const auto Bounds=Measure->Measure(Value,Font);
            Rect R{X-float(Bounds.X)*.5f/L.K,Y-float(Bounds.Y)*.5f/L.K,float(Bounds.X)/L.K,float(Bounds.Y)/L.K};
            FSlateDrawElement::MakeText(Out,Layer,Geo(R),Value,Font,ESlateDrawEffect::None,Color);
        };
        // Reuse only the engraved caps, rim and empty leather, with live text.
        auto Plaque=[&](int I,FString Label){
            Rect R=Region(I);
            const float A=Glow[I],Reveal=FMath::SmoothStep(0.f,.29f,Age-.035f*I);
            const float Center=R.X+R.W/2;
            R.X-=A*10;R.W+=20*A;R.Y+=(1-Reveal)*12;
            const float Mid=R.Y+R.H/2,Cap=R.H*1.10f,V=.84f+.67f*A;
            FLinearColor Tint(V,V*(1-.11f*A),V*(1-.25f*A),Reveal);
            for(int J=0;J<2;++J)for(int Strip=0;Strip<9;++Strip){
                float T=Strip/9.f,Cut=FMath::Abs(Strip-4)*5.6f,Skip=J?0:Cut;
                Image(2,{(J?R.X+R.W-Cap:R.X)+Skip*Cap/61,R.Y+T*R.H,Cap*(1-Cut/61),R.H/9+.35f},
                    {(J?948.f:664.f)+Skip,420+56*T,61-Cut,56.f/9},Tint);
            }
            Rect Field{R.X+Cap-1,R.Y+1,R.W-2*Cap+2,R.H-2};
            Box(Field,FLinearColor(.007,.004,.003,Reveal));
            ++Layer;
            Image(2,{Field.X,R.Y+7,Field.W,R.H-14},{765,434,16,29},Tint);
            for(int J=0;J<2;++J)
                Image(2,{Field.X,R.Y+J*(R.H-10),Field.W,10},{784,420.f+46*J,117,10},Tint);
            ++Layer;
            if(A>.001f){
                Image(2,{Field.X,R.Y+6,Field.W,R.H-12},{906,362,22,32},FLinearColor(1,1,1,A*Reveal));
                for(int J=0;J<2;++J){
                    float Y=R.Y+2+J*(R.H-6);
                    Box({Field.X,Y,Field.W,2},FLinearColor(1,.62,.18,A*Reveal));
                    Box({Field.X,Y-2,Field.W,6},FLinearColor(1,.52,.18,A*.16f*Reveal));
                }
            }
            ++Layer;
            FLinearColor Ink=FLinearColor::LerpUsingHSV(FLinearColor(.87,.66,.38),Ivory,A);
            Ink.A=Reveal;
            Text(Label,Center,Mid,View==Page::Title?23.f:20.f,Ink,Field.W-6);
        };
        auto LoadingBar=[&](float X,float Y,float K){
            auto At=[&](Rect R)->Rect{return {X+(R.X-396)*K,Y+(R.Y-744)*K,R.W*K,R.H*K};};
            auto Trim=[&](Rect R){Image(0,At(R),R,White);};
            const float W=818*FMath::Lerp(Progress,1.f,FMath::SmoothStep(0.f,.3f,Finish));
            Box(At({427,761,821,25}),FLinearColor(.012,.008,.006));
            ++Layer;
            if(W>1)Image(0,At({428,764,W,18}),{456,765,535*W/818,16},White);
            ++Layer;
            float Shine=FMath::Fmod(Time*.48f,1.f)*(W+164)-82;
            for(int I=-20;I<20;++I){
                float U=Shine+I*4;
                if(U>=0 && U<W)Box(At({428+U,764,FMath::Min(4.f,W-U),18}),
                    FLinearColor(1,.83,.38,.46f*FMath::Square(FMath::Cos(PI*I/40.f))));
            }
            if(W>3)Box(At({425+W,764,3,18}),FLinearColor(1,.95,.71,.86));
            // The original bezel slopes inward at both ends. Re-draw only the
            // metal above the channel, never the original partially filled bar.
            ++Layer;
            Trim({396,744,880,18});Trim({396,785,880,19});
            for(int I=0;I<11;++I){
                float T=FMath::Abs(I-5)*1.95f;
                Trim({396,762+I*2.f,35+T,2.25f});
                Trim({1245-T,762+I*2.f,31+T,2.25f});
            }
            Trim({396,784,880,1});
            ++Layer;
        };
        Rect Full{0,0,1672,941};
        Box({-L.X/L.K,-L.Y/L.K,1672+2*L.X/L.K,941+2*L.Y/L.K},FLinearColor::Black);
        ++Layer;
        const int Bg=View==Page::Boot && !Joining?0:View==Page::Title?1:3;
        Image(Bg,Full,Full,White);
        ++Layer;
        if(View==Page::Boot && Joining){
            LoadingBar(105,458,.70f);
            for(int I=0;I<32;++I){
                float Angle=PI*I/16,Fade=FMath::Max(0.f,FMath::Cos(Time*3.8f-Angle));
                float Rad=I%8?44.f:50.f;
                float D=I%8?3.f:7.f;
                Box({413+Rad*FMath::Cos(Angle)-D/2,264+Rad*FMath::Sin(Angle)-D/2,D,D},FLinearColor(1,.65,.24,.28f+.72f*Fade));
            }
            Image(2,{390,241,46,46},{732,432,32,32},White);
            Text(Destination,413,385,37,Ivory,680);
            Text(Message,413,544,18,Gold,640);
            if(Age>8)Text(TEXT("Esc   /   Quit"),413,620,15,Gold,290);
        }else if(View==Page::Boot){
            LoadingBar(396,744,1);
            Image(0,{716,692,243,48},{722,741,220,8},White);
            Image(0,{466,828,820,53},{462,827,12,53},White);
            ++Layer;
            Text(TEXT("Loading..."),836,716,25,Ivory,233);
            Text(Host->bQuitting?TEXT("Saving and closing"):Message,857,854,20,Ivory,790);
            if(Age>8)Text(TEXT("Esc   /   Quit"),836,915,14,Gold,290);
        }else if(View==Page::Title){
            for(int I=0;I<52;I++){
                const float Phase=FMath::Fmod(Time*(.05f+.013f*(I%5))+I*.297f,1.f);
                float X=220+(I*257)%1212+FMath::Sin(Time*.78f+I)*17;
                float Y=852-Phase*(290+I%7*60);
                Box({X,Y,2.f+I%2,3.f},FLinearColor(1,.48,.12,.8f*FMath::Sin(PI*Phase)));
            }
            for(int I=0;I<7;I++)Plaque(I,Names[I]);
            auto R=Buttons[6];Image(2,R,R,White);
            ++Layer;
            Box({1387,36,214,52},Night);
            Box({1389,62,210,1},FLinearColor(.25,.135,.04));
            ++Layer;
            Text(PlayerName,1494,48,15,Glow[1]>.2f?Gold:Ivory,205);
            FString WorldName=CurrentWorld();
            Text(Pick==1?TEXT("Select World"):WorldName+TEXT(" / ")+Host->GetState().GameMode,1494,75,13,Gold,204);
            // A footer using the original engraved rule, with real controls and tips.
            Rect Line{375,829,922,32};
            Image(2,Line,Line,White);

            ++Layer;
            Text(TEXT("Enter  /  Select          Esc  /  Back          Profile  /  Worlds"),836,881,16,Ivory,890);

        }else{
            FString Heading,Detail;
            switch(View){
                case Page::NewGame:Heading=TEXT("New Game");Detail=TEXT("Create a new world with a random seed.");break;
                case Page::Saves:Heading=TEXT("Select World");
                    Detail=Files.IsEmpty()?TEXT("No saved worlds yet."):FString::Printf(TEXT("Local worlds     /     %d of %d"),1+Offset/5,(Files.Num()+4)/5);break;
                case Page::Options:Heading=TEXT("Settings");Detail=TEXT("Graphics and materials");break;
                case Page::Credits:Heading=TEXT("Credits");Detail=TEXT("Crossover Rebuilt   /   Minecraft by Mojang Studios");break;
                case Page::Network:Heading=TEXT("Multiplayer");Detail=TEXT("Let players on your local network join this world?");break;
                case Page::Hosted:Heading=TEXT("World open");Detail=Message;break;
                default:Heading=TEXT("World unavailable");Detail=Message;break;
            }
            if(!Pending.IsEmpty())Detail=TEXT("Please wait...");
            Text(Heading,413,187,38,Ivory,600);
            Text(Detail,413,251,17,Gold,665);
            if(View==Page::Credits)Text(TEXT("Built with Unreal Engine  /  Epic Games"),413,440,17,Ivory,620);
            for(int I=0;I<Rows.Num();I++){
                FString Label=Rows[I];
                if(View==Page::Options && I<4){
                    auto& Pack=CrbSurvival::Local(Host);
                    Label+=TEXT("      /      ");
                    Label+=I==3 && !Pack.Installed?TEXT("Unavailable"):I==3 && Pack.Switching?TEXT("Applying"):(I==3?Pack.Optimum:Setting(I))?TEXT("On"):TEXT("Off");
                }
                Plaque(I,Label);
            }
        }
        ++Layer;
        if(View==Page::Boot && !Joining && Finish>0 && (Info.IsEmpty() || FPlatformTime::Seconds()-Sent<.4))Box(Full,FLinearColor(0,0,0,.9f*FMath::SmoothStep(.18f,.53f,Finish)));
        else if(Age<.40f)Box(Full,FLinearColor(0,0,0,1-FMath::SmoothStep(0.f,.40f,Age)));
        return Layer;
    }
};

static TSharedPtr<SFront> Widget;
static bool Finished=false,ShowAgain=false;
static void Reset(){
    if(Widget && GEngine && GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
    Widget.Reset();Finished=ShowAgain=false;
}
static bool Run(ACrbHost* H,bool Test,float Dt){
    if(Finished || !GEngine || !GEngine->GameViewport)return false;
    if(!Widget || ShowAgain){
        if(!ShowAgain && Test && FPlatformMisc::GetEnvironmentVariable(TEXT("CRB_TEST_TITLE"))!=TEXT("1")){Finished=true;return false;}
        if(!Widget)Widget=SNew(SFront,H,Test && FPlatformMisc::GetEnvironmentVariable(TEXT("CRB_TEST_TITLE"))==TEXT("1"));
        if(ShowAgain){Widget->Return();ShowAgain=false;}
        GEngine->GameViewport->AddViewportWidgetContent(Widget.ToSharedRef(),1000);
        if(auto* PC=H->GetWorld()->GetFirstPlayerController()){
            PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Widget).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
            PC->bShowMouseCursor=true;
        }
    }
    H->bPauseOpen=true;
    Widget->Advance(Dt);
    if(!Widget->Done)return true;
    Widget->Pause(false);
    GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
    Finished=true;
    H->CloseMenus();
    if(auto* PC=H->GetWorld()->GetFirstPlayerController()){
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor=false;
    }
    return false;
}
}

void ACrbHost::ReturnToTitle()
{
    if(bQuitting || !CrbFront::Finished)return;
    CloseMenus();
    bPauseOpen=true;
    SendInput(true);
    CrbFront::Finished=false;
    CrbFront::ShowAgain=true;
}
