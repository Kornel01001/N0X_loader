#include <windows.h>
#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <stdexcept>

namespace {
constexpr float pi=3.14159265f, tau=2*pi;
constexpr int ink=0x252422, paper=0xf6f5f1, sky=0xe4e2dd, gray=0x605e58;
constexpr const char* names[]={"Core","Lunar","Eclipse"};
ImDrawList* dl;
float s=1,opacity=1;
Interface* view;
float clamp(float v){return std::clamp(v,0.f,1.f);}
float smooth(float v){v=clamp(v);return v*v*(3-2*v);}
float cubic(float v){v=1-clamp(v);return 1-v*v*v;}
ImVec2 pt(float x,float y){return {x*s,y*s};}
ImU32 color(int rgb,float alpha=1){
    return IM_COL32(rgb>>16,(rgb>>8)&255,rgb&255,int(255*clamp(alpha*opacity)+.5f));
}
int blend(int a,int b,float f){
    auto part=[&](int k){int l=a>>k&255,r=b>>k&255;return int(l+(r-l)*f+.5f)<<k;};
    return part(0)|part(8)|part(16);
}
void rect(float x,float y,float w,float h,int c,float radius=0,float a=1){
    dl->AddRectFilled(pt(x,y),pt(x+w,y+h),color(c,a),s*radius);
}
void outline(float x,float y,float w,float h,int c,float radius,float a=1){
    dl->AddRect(pt(x,y),pt(x+w,y+h),color(c,a),s*radius,s);
}
void line(float x,float y,float X,float Y,int c,float width=1,float a=1){
    dl->AddLine(pt(x,y),pt(X,Y),color(c,a*std::min(width*s,1.f)),std::max(1.f,width*s));
}
void dot(float x,float y,float r,int c,float a=1){
    dl->AddCircleFilled(pt(x,y),r*s,color(c,a),r<=2?8:24);
}
void ring(float x,float y,float r,int c,float width,float a=1){
    dl->AddCircle(pt(x,y),r*s,color(c,a*std::min(width*s,1.f)),r>70?160:28,std::max(width*s,1.f));
}
void text(float x,float center,float size,const char* str,int c=ink,bool bold=false,float a=1){
    // Segoe UI uses a taller typographic box than stb_truetype's requested pixel height.
    float fs=roundf(size*1.33f*s);
    dl->AddText(bold?view->semibold:view->regular,fs,{roundf(x*s),roundf(center*s-fs*.5f)},color(c,a),str);
}
void star(float x,float y,float w,float h,int c,float a=1){
    if(h<5.5f){
        line(x-w,y,x+w,y,c,.94f,a);line(x,y-h,x,y+h,c,.94f,a);dot(x,y,1.35f,c,a);return;
    }
    dl->PathLineTo(pt(x,y-h));
    dl->PathBezierQuadraticCurveTo(pt(x+w*.12f,y-h*.13f),pt(x+w,y),5);
    dl->PathBezierQuadraticCurveTo(pt(x+w*.12f,y+h*.13f),pt(x,y+h),5);
    dl->PathBezierQuadraticCurveTo(pt(x-w*.12f,y+h*.13f),pt(x-w,y),5);
    dl->PathBezierQuadraticCurveTo(pt(x-w*.12f,y-h*.13f),pt(x,y-h),5);
    dl->PathFillConcave(color(c,a));
}
void moon(float x,float y,float r,int c,float a,bool solid){
    dl->PathArcTo(pt(x,y),r*s,.23f,4.52f,30);
    auto top=pt(x+r*cosf(4.52f),y+r*sinf(4.52f));
    auto end=pt(x+r*cosf(.23f),y+r*sinf(.23f));
    dl->PathBezierCubicCurveTo({top.x-r*.36f*s,top.y+r*1.02f*s},{end.x-r*.76f*s,end.y+r*.2f*s},end,20);
    if(solid)dl->PathFillConcave(color(c,a));
    else dl->PathStroke(color(c,a),1.6f*s,ImDrawFlags_Closed);
}
void ray(float x,float y,float r,float R,float angle,int c,float width,float a=1){
    float dx=cosf(angle),dy=sinf(angle);
    line(x+dx*r,y+dy*r,x+dx*R,y+dy*R,c,width,a);
}
void asset(int i,float x,float y,float w,float h,float a=1,int tint=0xffffff){
    if(a>.001f)dl->AddImage(view->texture[i],pt(x,y),pt(x+w,y+h),{0,0},{1,1},color(tint,a));
}
void symbol(int i,float x,float y,int c){
    auto stroke=[&](float a,float b,float p,float q){line(x+a,y+b,x+p,y+q,c,1.55f);};
    if(i==0){
        for(int j=0;j<6;++j)dl->PathLineTo(pt(x+13.5f*sinf(j*pi/3),y-13.5f*cosf(j*pi/3)));
        dl->PathStroke(color(c),1.6f*s,ImDrawFlags_Closed);
        stroke(-11.6f,-6.7f,0,0);stroke(0,0,11.6f,-6.7f);stroke(0,0,0,13.4f);
        stroke(-5.8f,-10.1f,5.8f,-3.35f);stroke(5.8f,-3.35f,5.8f,3.35f);
    }else if(i==1){
        moon(x-1,y+1,12.4f,c,1,false);star(x+6,y-8,4,5,c);star(x+12,y-2,2,2.6f,c);
    }else{
        ring(x,y,8.5f,c,1.65f);
        dl->AddBezierQuadratic(pt(x-2,y-8),pt(x+9,y),pt(x-2,y+8),color(c),1.5f*s);
        for(int j=0;j<8;++j)ray(x,y,11.5f,14.4f,j*pi/4,c,1.6f);
    }
}
}
void Interface::init(){
    auto fonts=ImGui::GetIO().Fonts;
    char path[MAX_PATH]{};
    GetWindowsDirectoryA(path,MAX_PATH);
    auto load=[&](const char* file){
        char location[MAX_PATH+48];sprintf_s(location,"%s\\Fonts\\%s.ttf",path,file);
        ImFontConfig cfg;cfg.OversampleH=3;cfg.OversampleV=2;
        return fonts->AddFontFromFileTTF(location,18,&cfg);
    };
    regular=load("segoeui");semibold=load("seguisb");
    if(!regular||!semibold)throw E_FAIL;
    std::mt19937 gen(421);std::uniform_real_distribution<float> sample(0,1);
    for(auto& m:motes)m={sample(gen)*840,sample(gen)*330,.38f+sample(gen)*1.08f,.42f+sample(gen)};
}
float Interface::follow(float value,float target,float speed){
    if(fabsf(value-target)<.0006f)return target;
    animating=true;
    return target+(value-target)*expf(-dt*speed);
}
void Interface::go(State target,double now){
    state=target;startTime=now;statusAge=0;animating=true;
    progress=target==State::Done?1.f:0.f;
}
void Interface::select(int item,double now){
    if(selected!=item){selected=item;change=0;animating=true;}
    if(state==State::Done)go(State::Ready,now);
}
bool Interface::button(int id,float x,float y,float w,float h,bool active){
    bool over=false,pressed=false,clicked=false;
    if(active){
        ImGui::SetCursorScreenPos(pt(x,y));
        ImGui::PushID(id);
        clicked=ImGui::InvisibleButton("##control",pt(w,h),ImGuiButtonFlags_EnableNav);
        over=ImGui::IsItemHovered();
        pressed=ImGui::IsItemActive();
        if(over)ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if(ImGui::IsItemFocused()&&ImGui::GetIO().NavVisible)outline(x-3,y-3,w+6,h+6,0x73706a,12);
        ImGui::PopID();
    }
    hover[id]=follow(hover[id],over?1.f:0.f,18);
    press[id]=follow(press[id],pressed?1.f:0.f,27);
    return clicked;
}
void Interface::background(){
    const float r=126+11*switches[2], phase=time*.15f;
    const float lunar=mix[1],eclipse=mix[2];
    dl->PushClipRect(pt(0,0),pt(840,330),true);
    asset(0,-30+px*.38f,-25+py*.42f,900,365);
    asset(1,-30+px,-26+py,900,365);
    asset(4,0,0,840,330,lunar*.38f,0x2d3944);
    float zoom=1-.13f*(1-cubic(elapsed/.68f))-.065f*(1-cubic(change))+.0028f*sinf(time*1.6f);
    float reveal=.58f+.42f*cubic(change);
    asset(2,420-158*zoom,165-158*zoom,316*zoom,316*zoom,(1-switches[2])*reveal);
    asset(3,420-255*zoom,166.5f-143.5f*zoom,510*zoom,287*zoom,switches[2]*reveal);
    for(auto m:motes){
        float x=m.x+9*sinf(time*.4f+m.y)+px*.32f,y=fmodf(m.y+330-fmodf(time*5*m.speed,330),330);
        float mask=clamp(std::max((fabsf(x-420)-108)/20,(fabsf(y-163)-68)/16));
        float a=(.27f+.2f*sinf(time*m.speed+m.x))*clamp(std::min(y,330-y)/24)*mask;
        if(a>.012f)dot(x,y,m.size,y>260-fabsf(420-x)*.18f?0xffffff:ink,a);
    }
    constexpr float birds[][3]={{131,133,.48f},{147,117,.75f},{165,125,.52f},{180,105,.43f},{197,113,.29f},
                                {619,143,.41f},{640,135,.54f},{662,118,.72f},{679,126,.36f}};
    for(auto& b:birds){
        float x=b[0]+12*sinf(time*.19f+b[1]*.012f),y=b[1]+3*cosf(time*.5f+b[0]);
        float w=9*b[2],h=b[2]*(2.7f+1.6f*sinf(time*3.2f+b[0]));
        for(int k:{-1,1})dl->AddBezierQuadratic(pt(x,y),pt(x+k*w*.4f,y-h),pt(x+k*w,y-h*.9f),
                                              color(ink,.77f),std::max(.65f,s*b[2]*1.65f),5);
    }
    constexpr int dark=0x33312e;
    ring(420,163,r,dark,.6f,.37f);
    for(int j=0;j<144;j++){
        float a=tau*j/144;
        dot(420+(r+7)*cosf(a),163+(r+7)*sinf(a),.76f,dark,.33f);
        if(eclipse>.001f){
            a+=phase*.28f;float v=cosf(j*1.6f);
            float len=(j%6==0?25:5+6*v*v)*powf(fabsf(sinf(2*a)),.6f);
            ray(420,163,r+11,r+11+len,a,dark,.6f,.54f*eclipse);
        }
    }
    if(lunar>.001f)for(int j=0;j<16;++j){
        float a=j*pi/8+phase*.31f,dist=r+23+10*cosf(j*4.f),sz=4+2*sinf(time+j);
        float visibility=smooth((fabsf(cosf(a))-.49f)*9)*smooth((fabsf(sinf(a))-.09f)*10);
        star(420+dist*cosf(a),163+dist*sinf(a),sz*.72f,sz*1.35f,dark,.82f*lunar*visibility);
    }
    for(int j=0;j<120;++j)if(j%30)ray(420,163,r-1,r-(j%5?3:6),j*pi/60+phase*.18f,dark,.6f,j%5?.23f:.46f);
    for(int k=0;k<2;k++){
        int dir=2*k-1;
        line(420+dir*(r+15),163,420+dir*(r+71),163,dark,.6f,.56f);
        dot(420+dir*(r+71),163,1.7f,dark,.56f);
        star(420+dir*r,163,8,14,dark);star(420+dir*(r+28),163,3.6f,7,dark,.95f);
        float a=phase-.87f+k*pi;
        star(420+r*cosf(a),163+r*sinf(a),4.3f,8,dark,.78f+.2f*sinf(2*time));
        a=-phase*.62f+.48f+k*pi;
        star(420+(r+7)*cosf(a),163+(r+7)*sinf(a),2.88f,5,dark,.65f);
        a=phase+1.85f+k*pi;
        dot(420+r*cosf(a),163+r*sinf(a),2.2f,dark);
    }
    float top=170-r;
    star(420,top,8.6f,16,dark,mix[0]);
    if(lunar>.001f)moon(420,top,12,dark,lunar,true);
    if(eclipse>.001f){
        dot(420,top,8.5f,dark,eclipse);
        for(int j=0;j<16;++j)ray(420,top,11,j%2?13:16,j*pi/8+phase,dark,.85f,eclipse);
    }
    star(420,163+r,6.5f,12,dark,.92f);
    if(progress>0){
        float angle=-pi/2+tau*progress;
        dl->PathArcTo(pt(420,163),s*r,-pi/2,angle,int(2+progress*180));
        dl->PathStroke(color(dark),2*s);
        if(progress<1){
            float x=420+r*cosf(angle),y=163+r*sinf(angle);
            dot(x,y,11,dark,.07f);star(x,y,8,14,dark);
        }
    }
    dl->PopClipRect();
}
void Interface::home(float alpha,float y,double now){
    opacity=alpha;
    bool enabled=!settings&&panel<.4f;
    text(32,y+368,21,"Select a module",ink,true);
    text(739,y+367,13,"Demo mode",gray);
    auto flask=[=](float x,float a,float X,float b){line(715+x,y+360+a,715+X,y+360+b,gray,1.25f);};
    flask(4,1,10,1);flask(5,1,5,6);flask(9,1,9,6);flask(5,6,1,13);
    flask(9,6,13,13);flask(1,13,13,13);flask(3,10,11,10);
    for(int i=0;i<3;i++){
        float x=32+264.f*i;
        if(button(i,x,y+399,250,72,enabled&&state!=State::Running))select(i,now);
        float h=hover[i],amount=mix[i],down=press[i];
        float top=y+399-2.6f*h+2*down+(1-cubic((elapsed-.04f*i)/.49f))*12;
        float inset=down*1.6f;
        int bg=blend(blend(0xfcfbf8,0xe9e7e1,h),0x2d2c2a,amount);
        int fg=blend(ink,0xfaf9f5,amount);
        rect(x+1,top+3,248,72,ink,12,.052f*h);
        int firstVertex=dl->VtxBuffer.Size;
        rect(x+inset,top,250-2*inset,72,bg,12);
        if(amount>.001f){
            for(int j=firstVertex;j<dl->VtxBuffer.Size;j++){
                auto& v=dl->VtxBuffer[j];
                float f=clamp(.65f*(v.pos.x/s-x)/250+.35f*(v.pos.y/s-top)/72);
                int rgb=blend(bg,blend(0x3b3a37,0x22211f,f),amount);
                v.col=(v.col&IM_COL32_A_MASK)|(color(rgb)&~IM_COL32_A_MASK);
            }
        }
        outline(x+inset,top,250-2*inset,72,0xd5d2cb,12,1-amount);
        symbol(i,x+34,top+36,fg);
        text(x+63,top+35.5f,17,names[i],fg,true);
        ring(x+224,top+36,8,0xbcb9b2,1.2f,1-amount);
        dot(x+224,top+36,8.35f*amount,0xfaf9f6,amount);
        line(x+220.6f,top+36,x+223,top+38.5f,ink,1.65f,amount);
        line(x+223,top+38.5f,x+227.6f,top+33.7f,ink,1.65f,amount);
    }
    rect(32,y+493,776,1,0xdfdcd5);
    bool busy=state==State::Running,done=state==State::Done;
    float cy=y+(busy?523:530);
    char message[128]="Ready to load";
    if(busy)sprintf_s(message,"Loading · %s    %d%%",names[selected],int(progress*100));
    if(done)sprintf_s(message,"Simulation complete · %s",names[selected]);
    if(!busy)dot(41,cy,9,0x746453,.17f+.09f*sinf(time*2.7f));
    dot(41,cy,4,busy?0x696969:0x53775d);
    text(59,cy,14,message,0x4c4b46,false,.25f+.75f*cubic(statusAge));
    if(busy){
        rect(34,y+544,430,4,0xdddad4,2);
        rect(34,y+544,430*progress,4,ink,2);
    }
    bool click=button(3,584,y+507,224,48,enabled);
    float h=hover[3],inset=2*press[3],shift=4*h;
    rect(584+inset,y+507+inset,224-inset*2,48-2*inset,blend(0x242321,0x393834,h),10);
    text(606+shift,y+530,15,busy?"Cancel":done?"Back to modules":"Load module",0xffffff,true,.32f+.68f*cubic(statusAge));
    float x=777+shift,Y=y+530;
    auto stroke=[&](float a,float b,float p,float q){line(x+a,Y+b,x+p,Y+q,0xffffff,1.65f);};
    if(busy){stroke(-5,-6,7,6);stroke(7,-6,-5,6);}
    else if(done){
        dl->PathArcTo(pt(x,Y),7*s,pi+.28f,3*pi-.38f,28);dl->PathStroke(color(0xffffff),1.6f*s);
        stroke(-7,-8,-7,-2);stroke(-7,-2,-1,-2);
    }else{stroke(-9,0,8,0);stroke(1,-7,8,0);stroke(1,7,8,0);}
    if(click)go(state==State::Ready?State::Running:State::Ready,now);
    opacity=1;
}
Action Interface::preferences(float alpha,float y){
    opacity=alpha;
    Action result=Action::None;
    bool enabled=settings&&panel>.6f;
    text(32,y+367,21,"Settings",ink,true);
    if(button(7,724,y+351,84,32,enabled))settings=false;
    rect(724,y+351,84,32,blend(0xe5e3de,0xd9d7d1,hover[7]),10);
    text(748,y+367,15,"Back",ink,true);
    constexpr const char* labels[]={"Background animation","Cursor parallax","Wide N0X logo","Always on top"};
    for(int i=0;i<4;i++){
        float x=i==3?448.f:32.f,Y=y+425+(i%3)*42;
        if(button(8+i,x,Y-21,360,42,enabled)){
            options[i]=!options[i];animating=true;
            if(i==3)result=Action::Pin;
        }
        text(x,Y,15,labels[i]);
        rect(x+320,Y-11.5f,40,23,blend(0xc5c2bb,ink,switches[i]),11.5f,1-hover[8+i]*.16f);
        dot(x+331.5f+17*switches[i],Y,8.5f,0xffffff);
    }
    text(448,y+466,14,"Each module changes the scene.",gray);
    text(448,y+487,14,"Loading is simulated.",gray);
    opacity=1;
    return result;
}
Action Interface::frame(double now,float delta){
    view=this;s=scale;dt=delta;
    elapsed=float(now);
    animating=options[0]||elapsed<.85f||state==State::Running;
    if(options[0])time+=dt;
    if(ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
        if(settings)settings=false;
        else if(state!=State::Ready)go(State::Ready,now);
    }
    if(state==State::Running){
        float v=clamp(float(now-startTime)/3.6f);
        progress=.35f*v+.65f*smooth(v);
        if(v>=1)go(State::Done,now);
    }
    change=clamp(change+dt/.48f);statusAge=clamp(statusAge+dt/.23f);
    if(change<1||statusAge<1)animating=true;
    const auto mouse=ImGui::GetIO().MousePos;
    bool inside=options[1]&&mouse.x>=0&&mouse.y>=0&&mouse.x<s*840&&mouse.y<s*570;
    px=follow(px,inside?(1-mouse.x/(420*s))*11:0,10);
    py=follow(py,inside?(1-mouse.y/(285*s))*5:0,10);
    for(int i=0;i<3;++i)mix[i]=follow(mix[i],i==selected?1.f:0.f,15);
    for(int i=0;i<4;++i)switches[i]=follow(switches[i],options[i]?1.f:0.f,i==2?11.f:21.f);
    float target=settings?1.f:0.f;
    if(panel!=target){panel=clamp(panel+(settings?1:-1)*dt/.27f);animating=true;}
    gear=follow(gear,target,11);
    ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::Begin("N0X",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoBringToFrontOnFocus);
    dl=ImGui::GetWindowDrawList();
    background();
    star(33.5f,31,9.5f,13,ink);
    star(33.5f,31,1.45f,4.6f,sky);
    text(53,30,16,"N0X_loader",ink,true);
    Action action=Action::None;
    if(button(4,699,13,36,36,state!=State::Running)){settings=!settings;animating=true;}
    if(button(5,754,13,36,36))action=Action::Minimize;
    if(button(6,790,13,36,36))action=Action::Close;
    for(int i=4;i<=6;++i)rect(i==4?699.f:i==5?754.f:790.f,13,36,36,ink,10,.09f*hover[i]+.06f*press[i]);
    opacity=state==State::Running?.45f:1;
    for(int i=0;i<24;i++){
        float a=tau*i/24+gear*pi/2+hover[4]*.22f,dist=(i+1)%4<2?9.25f:7.15f;
        dl->PathLineTo(pt(717+dist*sinf(a),31-dist*cosf(a)));
    }
    dl->PathStroke(color(ink),1.5f*s,ImDrawFlags_Closed);
    ring(717,31,3.55f,ink,1.5f);opacity=1;
    rect(744,23,1,16,ink,0,.26f);
    line(765,31,778,31,ink,1.6f);
    line(802,25,813,36,ink,1.6f);line(813,25,802,36,ink,1.6f);
    rect(0,330,840,240,paper);
    float f=smooth(panel);
    dl->PushClipRect(pt(0,330),pt(840,570),true);
    if(f<1)home(1-smooth(f*1.45f),-15*f+16*(1-cubic(elapsed/.4f)),now);
    if(f>0){
        auto a=preferences(smooth((f-.31f)*1.45f),15*(1-f));
        if(a!=Action::None)action=a;
    }
    dl->PopClipRect();
    ImGui::End();ImGui::PopStyleVar(2);
    return action;
}


