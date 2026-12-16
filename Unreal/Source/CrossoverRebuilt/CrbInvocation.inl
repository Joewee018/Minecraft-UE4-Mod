// Read-only presentation of a server receipt, a hovered clue or an isolated lab preview.
if(play){
    int cue=dark?100+(darkTime>3.28?2:darkTime>1.35?1:0):index;
    if(cue!=R.LastCue){
        R.LastCue=cue;
        CrbRitual::Chime(this,dark?(cue==100?82.41f:cue==101?73.42f:55.f):seal?seal->Tone:392.f,dark);
    }
    if(!casting&&!dark){
        for(int i=0;i<R.Results.Num();i++){
            label(R.Results[i].Label,27+258*(i%2),133+15*(i/2),38,.59,Paper);
        }
    }
}
auto incense=[&](float x,float y,float elapsed,int color,float amount){
    if(R.Still || amount<.005f)return;
    static CrbRitual::FIncenseField Field;
    if(auto* field=Field.Render(SkinFrame,lift,x,y,elapsed,color,dark,Now))
        DrawTexture(field,D.X,D.Y+5*S,160*S,100*S,0,0,1,1,ink(0xffffff,amount*(R.Soft?.46f:1.f)),BLEND_Translucent);
};
if(seal){
    using M=CrbRitual::EMotif;
    float f=casting?FMath::Frac(age/1.38f):FMath::Frac(phase*.42f);
    float a=R.Still?.4f:f,z=sinf(a*PI),b=6.283185f*a;
    int c=seal->Color;
    float alpha=(casting?1.f:.57f)*sinf(f*PI);
    // The receipt is authoritative even while the bridge is refreshing equipment.
    bool feet=targetPart==3 || gear.Contains(TEXT("boots"));
    bool helmet=targetPart==0 || gear.Contains(TEXT("helmet"));
    bool legs=targetPart==2 || gear.Contains(TEXT("leggings"));
    bool paper=gear.EndsWith(TEXT("book"));
    bool worn=targetPart>=0||feet||helmet||legs||gear.Contains(TEXT("chestplate"));
    float x=worn||paper?45.f:Tracked?GripX:28.f;
    float y=(feet?88.f:helmet?27.f:legs?74.f:paper?64.f:worn?55.f:Tracked?GripY:58.f)-lift;
    if(Tracked&&!worn&&!paper)y-=4.f+3.f*z;
    if(casting && !R.Still && (worn || !Tracked)){
        if(worn){
            x+=sinf(b)*9*z;
            y+=(feet?3.f:helmet?5.f:8.f)*cosf(b)*z;
        }else if(gear.EndsWith(TEXT("_pickaxe"))){
            x+=10*z*sinf(b);y-=8*z;
        }else if(gear.EndsWith(TEXT("_axe"))){
            x+=9*z*cosf(a*PI);y-=12*z*z;
        }else if(gear.EndsWith(TEXT("_sword"))){
            x-=3*z;y-=17*z;
        }
    }
    x=FMath::Clamp(x,21.f,68.f);y=FMath::Clamp(y,27.f,89.f);
    if(!paper && SkinFrame){
        int piece=casting&&worn?(helmet?0:feet?3:legs?2:1):-1;
        auto* Spill=CrbRitual::Bounce(*SkinFrame,x,y+lift,phase,false,piece,a);
        if(Spill)DrawTexture(Spill,D.X+5*S,D.Y+(10-lift)*S,80*S,100*S,0,0,1,1,ink(casting?Alloy:c,alpha*(R.Soft?.33f:.93f)),BLEND_Translucent);
    }
    if(casting && !paper && !R.Still && index==0){
        // Contract the alchemical seal into the binding point. Twin orbits,
        // solar disc and lunar crescent enclose the four elemental signs.
        float impact=1/(1+FMath::Square((a-.615f)*21));
        float draw=FMath::SmoothStep(.06f,.31f,a)*(1-FMath::SmoothStep(.51f,.72f,a));
        float radius=helmet?3+5*draw:4+11*draw;
        float cx=worn?45:x,cy=y;
        if(draw>.01f){
            arc(cx,cy,radius,radius,Alloy,.66f*draw,0,2*PI,60);
            arc(cx,cy,radius*.86f,radius*.86f,Paper,.47f*draw,0,2*PI,60);
            arc(cx,cy,radius*.31f,radius*.31f,Gold,.87f*draw);
            light(cx,cy,5,5,Paper,draw);
            for(int k=0;k<4;k++){
                float q=k*PI*.5f+.83f*b;
                float sx=cx+.64f*radius*cosf(q),sy=cy+.64f*radius*sinf(q);
                float h=radius*.135f*(k<2?1:-1);
                for(int side:{-1,1})line(sx,sy-h,sx+side*h,sy+h,Paper,draw,.29f);
                line(sx-h,sy+h,sx+h,sy+h,Paper,draw,.29f);
                if(k%2)line(sx-h,sy,sx+h,sy,Paper,draw,.29f);
            }
        }
        light(cx,cy,39,helmet?11:30,Alloy,.48f*impact);
        light(cx,cy,36,1.7f,Paper,.94f*impact);
        for(int k=0;k<24;k++){
            float drift=FMath::Clamp((a-.56f-.003f*k)*3.1f,0.f,1.f);
            float q=k*2.4f+drift*.41f,d=(9+9*sinf(81*k)+6)*drift;
            light(cx+d*cosf(q),cy+d*sinf(q)-6*drift*drift,3,1.3f,Alloy,.86f*sinf(drift*PI),false,q*57.3f);
        }
    }
    if(casting && worn && !helmet){
        light(x,y,35,24,c,.41f*alpha);
        light(x,y,15,2,Paper,.67f*alpha);
    }
    const float intensity=alpha;
    alpha*=R.Still?.43f:.26f;
    auto stroke=[&](float x1,float y1,float x2,float y2){line(x+x1,y+y1,x+x2,y+y2,c,alpha,.62);};
    auto loop=[&](float r,float h,float angle=0.f,float extent=6.283185f){arc(x,y,r,h,c,alpha,angle,extent,21);};
    auto dot=[&](float dx,float dy,float w){D.R(x+dx-w/2,y+dy-w/2,w,w,c,alpha);};
    if(casting){
        if(a<.92f)incense(x,y,a,c,FMath::SmoothStep(0.f,.13f,a)*(1-FMath::SmoothStep(.65f,.93f,a)));
        // Individual grains of light lift from the book, coast, then settle on the gear.
        float energy=R.Soft?.48f:1.f;
        for(int i=0;i<16;i++){
            float q=FMath::Clamp((a-.30f*FMath::Frac(i*.618f))*2.24f,0.f,1.f);
            if(q<=0||q>=1)continue;
            float travel=FMath::SmoothStep(0.f,1.f,q),w=sinf(travel*PI);
            float dx=135+(x-135)*travel,dy=33+(y-33)*travel+w*(6*sinf(5*travel+i*2.4f)-8);
            light(dx,dy,5,5,c,energy*.6f*w);
            line(dx,dy,dx+.75f*w,dy-.21f,Paper,intensity*w,.33f);
        }
        float contact=energy*FMath::Exp(-FMath::Square((a-.59f)*9.f));
        light(x,y,31,29,c,contact*.52f);
        light(x,y,15,2,Paper,contact);
        light(x,y,4,5,0xfffbef,contact);
        bool heat=seal->Motif==M::Kindle||seal->Motif==M::Brand;
        for(int i=0;i<21;i++){
            float q=FMath::Clamp((a-.43f-.21f*FMath::Frac(i*.417f))*2.85f,0.f,1.f);
            if(q<=0||q>=1)continue;
            float v=6+FMath::Frac(i*.327f)*12,ang=i*2.4f;
            float dx=x+v*cosf(ang)*q,dy=y-v*q*(.87f+.67f*sinf(ang))+(heat?-3:12)*q*q;
            float weight=sinf(q*PI)*energy;
            if(heat && i%3==0)light(dx,dy,12,18,0x9a663c,.35f*weight,true,ang*40);
            light(dx,dy,5,6,heat?0xff9334:c,weight*.73f);
            line(dx,dy,dx-.44f*cosf(ang),dy+.55f-q*.67f,Paper,weight,.32f);
        }
    }
    switch(seal->Motif){
        case M::Edge:
            for(int k=0;k<6;k++)rune(x+k*2-6,y+7-k*3,1.55,k,c,alpha);
            stroke(-8+12*a,10-18*a,-4+12*a,5-18*a);break;
        case M::Sun:
            for(int k=-2;k<=2;k++)stroke(k*4,-19,k*3,-18+26*a);
            rune(x,y,7*z,7,c,alpha);break;
        case M::Web:
            for(int k=0;k<8;k++){stroke(0,0,13*cosf(k*PI/4),12*sinf(k*PI/4));dot(9*a*cosf(k*PI/4),9*a*sinf(k*PI/4),1.4);}
            for(int k=1;k<=3;k++)arc(x,y,k*4*z,k*4*z,c,alpha,0,6.283f,8);break;
        case M::Kindle:case M::Quench:case M::Brand:
            for(int k=0;k<16;k++){
                float p=FMath::Frac(k*.618f+a*2),dx=(k-8)*1.5f,dy=seal->Motif==M::Kindle?-dx:seal->Motif==M::Brand?-a*16:6;
                float height=p*(seal->Motif==M::Quench?20*(1-a):10);
                stroke(dx,dy,dx+1.8f*sinf(b+k),dy-height);
                dot(dx+2,dy-height-3,.8);
            }
            if(seal->Motif==M::Quench)loop(17,12*a);
            if(seal->Motif==M::Brand)stroke(0,8,0,-16*a);break;
        case M::Pulse:for(int k=0;k<3;k++)loop(4+16*a-k*2,7+9*a,-1.1f,2.2f);break;
        case M::Coins:
            for(int k=0;k<7;k++)arc(x+16*z*cosf(b+k),y+10*z*sinf(b+k),1+fabsf(sinf(b*2+k)),2,c,alpha,0,6.28,7);break;
        case M::Sweep:for(int k=0;k<3;k++)loop(15+k*2,4+k*2,b+k*.35f,2.9f);break;
        case M::Plates:
            for(int k=0;k<6;k++){
                float q=k*PI/3;
                arc(x+cosf(q)*(16-11*a),y+sinf(q)*(16-11*a),5,5,c,alpha,0,6.283,6);
            }break;
        case M::Blast:
            for(int k=0;k<14;k++)dot(cosf(k*2.4f)*(19-16*z),sinf(k*2.4f)*(16-13*z),1+k%3);
            if(a>.5)loop(36*a-18,32*a-16);break;
        case M::Deflect:case M::Fan:case M::Volley:
            for(int k=-1;k<=1;k++){
                float d=seal->Motif==M::Deflect?17-10*a:15*a-6,h=seal->Motif==M::Fan?k*14*a:6*k;
                stroke(d,h,d+7,h);stroke(d,h,d+2,h-2);stroke(d,h,d+2,h+2);
            }
            if(seal->Motif==M::Deflect)loop(8,14,-1.4,2.8);
            if(seal->Motif==M::Volley)loop(14*a,10);break;
        case M::Briar:
            for(int side:{-1,1})for(int k=0;k<9;k++){
                float dx=side*(10+2*sinf(k)),dy=11-k*3*z;
                stroke(dx,dy,side*(10+2*sinf(k+1)),dy-3*z);stroke(dx,dy,dx+4*side,dy-4);
            }break;
        case M::Feather:
            for(int side:{-1,1})for(int k=0;k<7;k++)stroke(side*(8+k),4-k-8*a,side*(13+k),2-k*2-8*a);break;
        case M::Air:for(int k=0;k<11;k++)arc(x+12*sinf(k*4+b),y+9-23*FMath::Frac(k*.35f+a),1+k%3,1+k%3,c,alpha,0,6.283,9);break;
        case M::Tide:case M::Current:
            for(int k=0;k<3;k++)for(int n=-16;n<16;n++){
                float h=k*3+(seal->Motif==M::Tide?9*sinf(b):0);
                stroke(n,h+2*sinf(n*.37f-b+k),n+1,h+2*sinf((n+1)*.37f-b+k));
            }break;
        case M::Echo:for(int k=0;k<4;k++){float q=b*.45f+k*.22f;stroke(-5,7,12*sinf(q),-13*cosf(q));stroke(12*sinf(q)-4,-13*cosf(q),12*sinf(q)+4,-13*cosf(q));}break;
        case M::Crystal:for(int k=-2;k<=2;k++)arc(x+k*5,y,3,(10-abs(k)*2)*z,c,alpha,0,6.283,4);break;
        case M::Cube:for(int k:{-1,1}){stroke(0,-12,k*10,-7);stroke(0,-2,k*10,-7);stroke(k*10,-7,k*10,5);stroke(k*10,5,0,10);}stroke(0,-2,0,10);loop(15,5,b,4);break;
        case M::Mend:for(int k=int(a*10);k<10;k++)stroke(3*sinf(k*2),k*2-10,3*sinf((k+1)*2),k*2-8);rune(x,y-10+a*20,3,7,c,alpha);break;
        case M::Experience:for(int k=0;k<11;k++)dot(16*(1-a)*sinf(k*4+b),14*(1-a)*cosf(k*4+b),2+k%2);break;
        case M::Draw:loop(12,13,-PI*.5,PI);stroke(0,-13,-10*z,0);stroke(0,13,-10*z,0);stroke(-10*z,0,14,0);break;
        case M::Loop:for(int k=0;k<46;k++){float q=b+k*.137f;dot(14*cosf(q),6*sinf(q*2),k<6?1.8f:.83f);}break;
        case M::Shoal:for(int k=-1;k<=1;k++){float d=26*a-13;arc(x+d,y+k*6,4,2,c,alpha,0,6.283,8);stroke(d-4,k*6,d-7,k*6+2);stroke(d-4,k*6,d-7,k*6-2);}break;
        case M::Ripple:for(int k=0;k<4;k++){float p=FMath::Frac(a+k*.25f);loop(p*17,p*6);}break;
        case M::Frost:for(int k=0;k<6;k++){float q=k*PI/3;stroke(0,0,14*z*cosf(q),9*z*sinf(q));for(int s:{-1,1})stroke(8*z*cosf(q),6*z*sinf(q),11*z*cosf(q+s*.32f),8*z*sinf(q+s*.32f));}break;
        case M::Chain:for(int k=0;k<11;k++)arc(x+15*cosf(k*.571f+b),y+7*sinf(k*.571f+b),4,2,c,alpha,0,6.283,9);break;
        case M::Ash:for(int k=0;k<22;k++)dot(sinf(k*4+b)*9,k-7-a*18,2*(1-a));break;
        case M::Return:loop(14,11,b,5);rune(x+14*cosf(b),y+11*sinf(b),3,2,c,alpha);break;
        case M::Tines:for(int k=-1;k<=1;k++){stroke(4*k,-13*z,k*4,2);stroke(4*k,2,0,6);}stroke(0,6,0,14);break;
        case M::Vortex:for(int k=0;k<9;k++)arc(x,y+10-2.6*k,k+3,2,c,alpha,b+k*.45f,4,14);break;
        case M::Bolt:for(int k=0;k<8;k++)stroke(5*sinf(k*4+b),k*4-19,5*sinf((k+1)*4+b),k*4-15);break;
        case M::Latch:for(int s:{-1,1}){stroke(s*(17-14*a),-8,s*(17-14*a),8);stroke(s*(17-14*a),0,s*17,0);}break;
        case M::Tunnel:for(int k=-1;k<=1;k++)arc(x+10*k,y,3,9,c,alpha);stroke(-14,0,a*31-14,0);break;
        case M::Spirits:for(int k=0;k<5;k++){float dx=7*k-14;arc(x+dx,y-12*a,2,3,c,alpha);stroke(dx,-12*a,dx+3*sinf(b+k),6-12*a);}break;
        case M::Steps:for(int k=0;k<6;k++){float dx=k*5-14;stroke(dx,k%2*5-4,dx+2,k%2*5-3);dot(dx+2,k%2*5-6,1.4f);}break;
    }
}
if(dark){
    light(148,54,526,210,0x08050c,dusk*(R.Soft?.37f:.77f),true);
    float gather=1-FMath::SmoothStep(2.35f,3.47f,darkTime);
    float binding=FMath::SmoothStep(1.55f,3.25f,darkTime)*(1-FMath::SmoothStep(3.25f,3.65f,darkTime));
    float swirl=R.Still?0.f:darkTime;
    if(darkTime<3.49f)incense(45,54-lift,darkTime,Gold,FMath::SmoothStep(0.f,.77f,darkTime));
    for(int i=0;i<20;i++){
        float q=FMath::Frac((i/2)*.618f+swirl*.39f),ang=7*q+swirl*1.8f+i*.11f;
        float side=i%2?1.f:-1.f;
        float x=45+side*(23+5*sinf(ang)-q*7)*gather,y=54-lift+(39-76*q)*gather;
        float density=sinf(PI*q)*dusk*gather*.68f;
        light(x,y,22+9*q,30+6*q,i%5?0x140c12:0x644058,.86f*density,true,side*ang*43);
        if(i%3==0){
            light(x,y,4,6,0xdd7628,density*.72f);
            line(x,y,x+.32f*side,y+.63f,Gold,density,.3f);
        }
    }
    if(binding>0 && SkinFrame){
        auto* Spill=CrbRitual::Bounce(*SkinFrame,45,54,phase,true);
        if(Spill)DrawTexture(Spill,D.X+5*S,D.Y+(10-lift)*S,80*S,100*S,0,0,1,1,ink(0xe2a768,binding*(R.Soft?.24f:.65f)),BLEND_Translucent);
    }
    for(int i=0;i<8;i++){
        float a=i*PI*.25f+swirl;
        rune(45+gather*25*cosf(a),54-lift+gather*34*sinf(a),2*gather,i,Gold,binding*gather);
    }
    light(45,54-lift,30,29,0xbf7033,binding*.39f);
    light(45,54-lift,7,7,Paper,binding*(1-gather));
    if(discovery){
        // The seal takes the offer column and leaves the Skip target below it.
        const float reveal=R.Still?1.f:FMath::SmoothStep(3.25f,3.58f,darkTime)*(1-FMath::SmoothStep(7.32f,7.6f,darkTime));
        const float body=R.Still?1.f:reveal*FMath::SmoothStep(3.45f,3.86f,darkTime);
        const float cx=247.f;
        light(cx,37,100,70,0x542e49,.48f*reveal,true);
        light(cx,34,23,22,0xdd9044,.29f*reveal);
        for(float side:{-1.f,1.f}){
            line(cx+side*8,34,cx+side*(8+40*reveal),34,Gold,.75f*reveal,.32f);
            line(cx+side*7,84,cx+side*42,84,Dim,.57f*body,.32f);
        }
        rune(cx,34,4.9f,7,Gold,reveal);
        title(4,TEXT("FORBIDDEN MAGIC DISCOVERED"),cx,15,106,12,reveal);
        title(5,TEXT("Black Magic - Dormant"),cx,39,91,11,body);
        label(TEXT("An ancient power has bound"),cx,53,101,.63f,Paper,body);
        label(TEXT("itself to your soul."),cx,61,101,.63f,Paper,body);
        label(TEXT("Find the Sorcerer to awaken it."),cx,73,102,.63f,Gold,body);
    }
}
