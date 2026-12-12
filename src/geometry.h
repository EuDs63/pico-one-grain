#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
struct V {
 float x=0,y=0,z=0;
 V operator+(V v)const{return {x+v.x,y+v.y,z+v.z};}
 V operator-(V v)const{return {x-v.x,y-v.y,z-v.z};}
 V operator*(float s)const{return {x*s,y*s,z*s};}
 float len()const{return sqrtf(x*x+y*y+z*z);}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V unit(V v){return v*(1.f/std::max(.000001f,v.len()));}
inline float sat(float t){return std::clamp(t,0.f,1.f);}
inline float ease(float t){t=sat(t);return t*t*(3-2*t);}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float hash(unsigned n){n*=0x9e3779b1u;n^=n>>16;n*=0x85ebca6bu;n^=n>>13;return (n>>8)/16777216.f;}
constexpr V up{0,1,0};
constexpr float tau=6.28318530718f;

struct Vertex {V p; uint32_t color; int8_t nx,ny,nz,emission;};
struct Glow {V p; float size; uint32_t color; float opacity;};
struct Mesh {
    std::vector<Vertex> data;
    std::vector<Glow> lights;
    float emission=0;
    void reset(){data.clear();lights.clear();emission=0;}
    void tri(V a,V b,V c,uint32_t color);
    void quad(V a,V b,V c,V d,uint32_t color);
    void box(V center,V fullSize,uint32_t color,float yaw=0);
    void tube(V a,V b,float ra,float rb,uint32_t color,int sides=7);
    void ball(V center,V radii,uint32_t color,int sides=7,int rows=4);
    void glow(V p,float d,uint32_t c,float alpha){lights.push_back({p,d,c,alpha});}
};
V randomDirection(int i);
void specimen(Mesh&,int layer);
void kinetics(Mesh&,int layer,float t,float response);
