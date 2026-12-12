#pragma once
#include "lettering.h"

constexpr char lineVS[]=R"(#version 300 es
out vec2 uv;
uniform vec3 centre,right;
uniform mat4 vp;
void main(){
    vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1)-.5;
    uv=vec2(p.x+.5,.5-p.y);
    vec3 pos=centre+.98*right*p.x+vec3(0.,.09188*p.y,0.);
    gl_Position=vp*vec4(pos,1.);
}
)";
constexpr char lineFS[]=R"(#version 300 es
precision highp float;
uniform sampler2D letters;
uniform vec2 row;
in vec2 uv;
out vec4 color;
void main(){
    vec2 p=vec2(uv.x,(uv.y+row.x)*.1);
    float glyph=texture(letters,p).r;
    float shadow=texture(letters,p-vec2(.002,.004)).r;
    float field=(1.-smoothstep(.34,.49,abs(uv.x-.5)))*(1.-smoothstep(.21,.50,abs(uv.y-.5)));
    float a=row.y*max(glyph,.4*shadow+.78*field);
    vec3 ink=(row.x>4.5&&row.x<7.5)||row.x<.5?vec3(1.,.88,.60):vec3(.86,.98,1.);
    color=vec4(mix(vec3(.01,.05,.10),ink,glyph)*a,a);
}
)";

struct Caption {
    GLuint program=0,texture=0;
    void init(GLuint shader){
        program=shader;
        std::vector<uint8_t> pixels;
        pixels.reserve(1024*960);
        for(auto r:lettering)pixels.insert(pixels.end(),r>>8,uint8_t(r&255));
        if(pixels.size()!=1024*960)throw std::runtime_error("lettering atlas");
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,1024,960,0,GL_RED,GL_UNSIGNED_BYTE,pixels.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    void draw(const Scene& s,const float* vp){
        float t=s.age;
        int row=s.stage+1;
        float phase=t;
        if(s.time<2.86f){row=0;phase=s.time;}
        else if(s.stage==0 && s.time<12){
            row=s.lost>1?9:8;
            phase=fmodf(s.time-2.86f,4.6f);
        }
        float alpha=ease(phase*2.f)*ease((row==0?2.85f:4.6f)-phase);
        if(alpha<.003f)return;
        const auto& gate=s.room;
        V p=gate.point({0,row>=8?-.315f:.34f,-1.04f});
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"vp"),1,GL_FALSE,vp);
        glUniform3f(glGetUniformLocation(program,"centre"),p.x,p.y,p.z);
        glUniform3f(glGetUniformLocation(program,"right"),gate.right.x,gate.right.y,gate.right.z);
        glUniform2f(glGetUniformLocation(program,"row"),float(row),alpha);
        glBindTexture(GL_TEXTURE_2D,texture);
        glDisable(GL_DEPTH_TEST);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glBindVertexArray(0);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        glEnable(GL_DEPTH_TEST);
    }
    void drop(){
        glDeleteProgram(program);
        glDeleteTextures(1,&texture);
    }
};
