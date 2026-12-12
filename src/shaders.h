#pragma once
constexpr char solidVS[]=R"(#version 300 es
layout(location=0) in vec3 p;
layout(location=1) in vec4 color;
layout(location=2) in vec4 norm;
uniform mat4 vp;
uniform vec3 right,forward,origin,eye;
uniform float zoom,turn,tip,time,life;
uniform int layer;
out vec3 pigment,coord;
vec3 transform(vec3 a){
    a.yz=mat2(cos(tip),sin(tip),-sin(tip),cos(tip))*a.yz;
    a.xz=mat2(cos(turn),sin(turn),-sin(turn),cos(turn))*a.xz;
    return right*a.x+vec3(0,a.y,0)-forward*a.z;
}
void main(){
    vec3 q=p;
    if(layer==2)q+=.014*sin(p.zxy*5.+time*.68);
    if(layer==3)q+=.008*sin(p.yzx*4.8+time*1.23);
    vec3 pos=origin+zoom*transform(q);
    gl_Position=vp*vec4(pos,1.);
    vec3 view=normalize(eye-pos),N=transform(norm.xyz);
    N*=sign(dot(view,N));
    vec3 sun=normalize(right*(-.6)+vec3(0,.68,0)-forward*.39);
    float gloss=pow(max(0.,dot(normalize(sun+view),N)),layer==0?13.:35.);
    float edge=1.-clamp(dot(N,view),0.,1.);
    vec3 key=vec3(.45,.43,.53)+vec3(.8,.72,.64)*max(0.,dot(N,sun));
    vec3 rim=layer<=1?vec3(.72,.39,.14):vec3(.22,.49,.82);
    pigment=color.bgr*mix(key,vec3(1.),norm.w)+gloss*vec3(.87,.79,.58)+rim*edge*edge*.64;
    if(layer==1||layer==0){
        float prism=.5+.5*sin(9.*N.x+14.*N.y+1.8*time);
        pigment+=gloss*vec3(.22,.8,.92)*prism+.13*prism*vec3(.38,.6,.82);
    }
    coord=p;
}
)";
constexpr char solidFS[]=R"(#version 300 es
precision highp float;
uniform highp int layer;
uniform float time,life;
uniform sampler2D field;
in vec3 pigment,coord;
out vec4 result;
void main(){
    vec3 c=pigment;
    if(layer==0||layer==1){
        vec2 q=coord.xy+coord.z*vec2(.26,.75);
        vec2 f=texture(field,q*1.14).rg;
        float shimmer=texture(field,q*2.9+f.g*.02+time*.013).r;
        c*=.81+.28*f.x;
        c+=vec3(.32,.21,.14)*f.g*shimmer;
    }
    result=vec4(c*life,life);
}
)";
constexpr char glowVS[]=R"(#version 300 es
layout(location=0) in vec3 p;
layout(location=1) in float diameter;
layout(location=2) in vec4 color;
layout(location=3) in float opacity;
uniform mat4 vp;
uniform vec3 right,forward,origin,touch;
uniform int layer;
uniform float scale,zoom,turn,tip,time,life,energy;
out vec4 ink;
void main(){
    vec3 q=p;
    float t=time;
    float seed=float(gl_VertexID)*.759;
    if(layer==2)q+=.014*sin(p.zxy*5.+t*.68);
    if(layer==4)q+=.007*sin(seed+p.zyx*18.+t*4.);
    if(layer==5)q*=1.+.077*sin(t*1.24+p.z*11.+p.x*6.);
    float a=turn,b=tip;
    if(layer==6)a=turn;
    q.yz=mat2(cos(b),sin(b),-sin(b),cos(b))*q.yz;
    q.xz=mat2(cos(a),sin(a),-sin(a),cos(a))*q.xz;
    vec3 pos=origin+zoom*(right*q.x+vec3(0,q.y,0)-forward*q.z);
    if(energy>.001 && layer>=0){
        float f=energy*smoothstep(-.99,-.08,-distance(pos,touch));
        pos+=f*.34*(touch-pos);
        pos+=.028*f*vec3(sin(seed+t),cos(seed-t),sin(seed+2.*t));
    }
    gl_Position=vp*vec4(pos,1.);
    float nearClip=smoothstep(.12,.33,gl_Position.w);
    gl_PointSize=clamp(scale*zoom*diameter/max(.27,gl_Position.w),1.9,195.);
    float twinkle=(layer==4||layer==6)?.82+.29*cos(seed+1.62*t):1.;
    ink=vec4(color.bgr,opacity*life*twinkle*nearClip);
}
)";

constexpr char glowFS[]=R"(#version 300 es
precision mediump float;
in vec4 ink;
out vec4 result;
void main(){
    vec2 uv=gl_PointCoord*2.-1.;
    float d=dot(uv,uv);
    float alpha=max(0.,exp2(-7.8*d)-.006)*ink.a;
    result=vec4(ink.rgb*alpha,min(alpha,.93));
}
)";
