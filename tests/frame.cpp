#include "scene.h"
void chime(int,int,float,float){}
extern "C" __declspec(dllexport) void frame(float elapsed,float angle,float aspect,int mode,int index){
    Scene s;

    V eye{};
    step(s,1/90.f,eye,{0,0,-1});
    s.stage=mode;s.travel=s.goal=float(mode);s.time=elapsed;s.age=10;
    s.autoPlay=false;
    if(index){s.age=2.5f;s.lost=5;}
    float pitch=angle*tau/360-(index?.13f:.024f);
    float turn=0;
    float f=mode==0?1.73f:mode==1?1.56f:mode==2?1.58f:mode==5?1.57f:1.42f;
    if(index)f=1.26f;
    V z={-sinf(turn)*cosf(pitch),-sinf(pitch),cosf(turn)*cosf(pitch)};
    V x=unit(cross(up,z)),y=cross(z,x);
    float n=.032f,farClip=100;
    float b=(n+farClip)/(n-farClip),d=2*n*farClip/(n-farClip);
    x=x*(f/aspect);y=y*f;
    float vp[]={x.x,y.x,b*z.x,-z.x,x.y,y.y,b*z.y,-z.y,x.z,y.z,b*z.z,-z.z,
        -dot(x,eye),-dot(y,eye),d-b*dot(z,eye),dot(z,eye)};
    initGraphics();
    prepare(s);
    render(s,vp,eye);
    shutdownHands();shutdownGraphics();
}
