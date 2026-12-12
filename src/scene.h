#pragma once
#include "geometry.h"
struct Hand {
    bool active=false;
    V joints[26]{};
    float radii[26]{};
    V palmUp{};
};
struct Pose {
    V origin{},right{1,0,0},fwd{0,0,-1};
    V point(V a)const{return origin+right*a.x+up*a.y-fwd*a.z;}
    V local(V p)const{V d=p-origin;return {dot(d,right),d.y,-dot(d,fwd)};}
};
constexpr V centre{0,-.025f,-.92f};
struct Scene {
    Hand hands[2];
    Pose room;
    V head{},facing{},touch{},grab{},prev{};
    bool ready=false,down[2]{},armed[2]{},dual=false,drag=false,autoPlay=true,locked=false;
    float time=0,age=0,hold=0,wait=0,lost=0,travel=0,goal=0,gap=0,base=0;
    float pinchTime=0,spin=0,pitch=0,yaw=0,tilt=0,resonance=0,pulse=0,charge=0;
    int stage=0,owner=-1,choice=-2,visitor=-1,direction=1;
    V button(int n)const{return room.point({.194f*n,-.228f,-.54f});}
};
void chime(int stage,int event,float pan,float progress);
void step(Scene&,float,V,V);
void initGraphics();
void prepare(const Scene&);
void render(const Scene&,const float*,V);
void shutdownGraphics();
void drawHands(const Scene&,const float*,V);
void shutdownHands();
