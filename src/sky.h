#pragma once
constexpr char skyVS[]=R"(#version 300 es
layout(location=0) in vec3 pos;
uniform mat4 vp;
uniform vec3 eye,right,forward;
out vec3 ray;
void main(){
    ray=pos;
    gl_Position=vp*vec4(eye+39.*(right*pos.x+vec3(0,pos.y,0)-forward*pos.z),1.);
}
)";
constexpr char skyFS[]=R"(#version 300 es
precision highp float;
in vec3 ray;
uniform sampler2D field;
uniform float time,depth;
out vec4 result;
vec3 sunset(vec3 d){
    vec3 sun=normalize(vec3(-.57,.154,-1));
    float dist=distance(d,sun);
    vec2 sky=vec2(d.x+d.z*.3,d.y);
    vec2 uv=sky*vec2(.18,.8)+vec2(.21,.09);
    float clouds=texture(field,uv+vec2(time*.001,0)).r;
    float streak=texture(field,uv*vec2(1.,3.)-time*.0007).r;
    vec3 c=mix(vec3(1.,.46,.21),vec3(.08,.122,.34),smoothstep(-.1,.57,d.y));
    float bright=exp2(-abs(d.y-.051)*7.);
    c+=bright*vec3(.36,.27,.16);
    c+=vec3(.96,.48,.14)*exp2(-dist*6.);
    c+=vec3(.40,.18,.18)*smoothstep(.52,.72,streak*.36+clouds*.64);
    c=mix(c,vec3(1.15,1.1,.85),1.-smoothstep(.081,.084,dist));
    float y=d.y+.104;
    if(y<0.){
        vec2 w=d.xz/(-y+.031);
        float rip=texture(field,w*vec2(.15,.51)+time*.013).r;
        float v=texture(field,w*vec2(.28,.74)-time*.019).g;
        float a=abs(d.x-.5*d.z);
        float sparkle=exp2(-a*(16.+11.*y))*smoothstep(.35,.72,rip+.1*v);
        c=mix(vec3(.053,.107,.221),vec3(.84,.346,.242),exp2(y*6.));
        c+=vec3(.43,.22,.15)*rip+vec3(.92,.74,.48)*sparkle;
        c+=vec3(.055,.112,.16)*v;
    }
    float ridge=(texture(field,vec2(d.x*.3+d.z*.087,.228)).r*.1+.018)*smoothstep(.1,.7,abs(d.x));
    if(y>.0 && y<ridge)c=mix(vec3(.29,.104,.18),vec3(.82,.364,.261),bright*.88);
    return c;
}
void main(){
    vec3 d=normalize(ray);
    vec2 q=vec2(d.x+.23*d.z,d.y-.28*d.x);
    vec2 n=texture(field,.18*q+time*.0009).rg;
    vec3 base=vec3(.006,.012,.042);
    float cloud=exp2(-abs(q.y+.26-.42*n.r)*7.);
    vec3 c=base+(.68*n.r+.32*n.g)*cloud*mix(vec3(.065,.156,.297),vec3(.294,.053,.14),n.r);
    vec3 pool=vec3(.001,.046,.102)+vec3(.02,.353,.38)*smoothstep(-.42,1.1,d.y);
    float beams=texture(field,vec2(.23*d.x/(1.04-d.y),.1*d.z+time*.003)).r;
    pool+=vec3(.073,.32,.27)*beams*beams*smoothstep(-.08,.9,d.y);
    float wet=1.-smoothstep(.0,1.22,abs(depth-2.));
    c=mix(c,pool,wet);
    c+=vec3(.27,.064,.038)*exp2(-abs(depth-1.)*4.)*n.r;
    c+=vec3(.061,.011,.10)*exp2(-abs(depth-5.)*2.)*n.r;
    vec2 stars=d.xy+.37*d.z;
    float s=texture(field,stars*1.84).b+texture(field,d.zy*.93-d.x*.31).b;
    c+=s*vec3(.52,.84,1.)*(.2+.64*smoothstep(2.,4.,depth));
    if(depth<1.)c=mix(sunset(d),c,smoothstep(.0,.87,depth));
    result=vec4(c,1.);
}
)";
