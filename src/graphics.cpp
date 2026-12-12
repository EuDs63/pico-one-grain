#include "scene.h"
#include "shaders.h"
#include "sky.h"
#include <cstddef>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <stdexcept>
#include <string>
#include "caption.h"

namespace {
Caption caption;
GLuint link(const char* vs,const char* fs){
    GLuint program=glCreateProgram();
    for(GLenum stage:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}){
        GLuint shader=glCreateShader(stage);
        glShaderSource(shader,1,stage==GL_VERTEX_SHADER?&vs:&fs,nullptr);
        glCompileShader(shader);
        GLint ok=0;
        glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok){
            char msg[2048]{};
            glGetShaderInfoLog(shader,sizeof(msg),nullptr,msg);
            __android_log_print(ANDROID_LOG_ERROR,"OneGrain","Shader %s",msg);
            throw std::runtime_error("shader failed");
        }
        glAttachShader(program,shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok=0;
    glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok){
        char msg[2048]{};
        glGetProgramInfoLog(program,sizeof(msg),nullptr,msg);
        __android_log_print(ANDROID_LOG_ERROR,"OneGrain","Link %s",msg);
        throw std::runtime_error("link failed");
    }
    return program;
}
float noise(float x,float y,int n){
    x*=n;y*=n;
    int i=int(floorf(x)),j=int(floorf(y));
    auto get=[&](int a,int b){return hash(((i+a)&(n-1))+((j+b)&(n-1))*97+913);};
    float a=ease(x-i),b=ease(y-j);
    return (get(0,0)*(1-a)+get(1,0)*a)*(1-b)+(get(0,1)*(1-a)+get(1,1)*a)*b;
}
GLuint caustics(){
    constexpr int res=256;
    std::vector<unsigned char> map(res*res*4);
    for(int y=0;y<res;++y)for(int x=0;x<res;++x){
        int i=4*(y*res+x);
        float u=float(x)/res,v=float(y)/res;
        float q=8*(u+.078f*noise(u,v,8)),p=8*(v+.071f*noise(v,u,8));
        float min1=99,min2=99;
        for(int j=-1;j<=1;++j)for(int k=-1;k<=1;++k){
            int a=int(q)+k,b=int(p)+j;
            unsigned id=(a&7)+((b&7)<<3);
            float dx=a+.15f+.7f*hash(id+27)-q,dy=b+.15f+.7f*hash(id+126)-p;
            float d=dx*dx+dy*dy;
            if(d<min1){min2=min1;min1=d;}else if(d<min2)min2=d;
        }
        float diff=sqrtf(min2)-sqrtf(min1);
        map[i]=uint8_t(255*expf(-diff*14));
        map[i+1]=uint8_t(255*(.61f*noise(u,v,16)+.27f*noise(u,v,32)+.12f*noise(v,u,64)));
        std::swap(map[i],map[i+1]);
        map[i+2]=hash(i+437)>.994f?uint8_t(112+143*hash(i+413)):0;
        map[i+3]=255;
    }
    GLuint name=0;
    glGenTextures(1,&name);
    glBindTexture(GL_TEXTURE_2D,name);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,res,res,0,GL_RGBA,GL_UNSIGNED_BYTE,map.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    return name;
}
struct Stream:Mesh{
    GLuint vao[2]{},buffer[2]{};
    void init(){
        glGenVertexArrays(2,vao);glGenBuffers(2,buffer);
        for(int i=0;i<2;++i){
            glBindVertexArray(vao[i]);glBindBuffer(GL_ARRAY_BUFFER,buffer[i]);
            GLsizei n=i?sizeof(Glow):sizeof(Vertex);
            auto attr=[&](int id,int count,GLenum type,bool norm,int off){
                glEnableVertexAttribArray(id);
                glVertexAttribPointer(id,count,type,norm,n,reinterpret_cast<const void*>(uintptr_t(off)));
            };
            attr(0,3,GL_FLOAT,false,0);
            if(i){
                attr(1,1,GL_FLOAT,false,offsetof(Glow,size));
                attr(2,4,GL_UNSIGNED_BYTE,true,offsetof(Glow,color));
                attr(3,1,GL_FLOAT,false,offsetof(Glow,opacity));
            }else{
                attr(1,4,GL_UNSIGNED_BYTE,true,offsetof(Vertex,color));
                attr(2,4,GL_BYTE,true,offsetof(Vertex,nx));
            }
        }
        glBindVertexArray(0);
    }
    void upload(GLenum usage=GL_STREAM_DRAW){
        if(!data.empty()){
            glBindBuffer(GL_ARRAY_BUFFER,buffer[0]);
            glBufferData(GL_ARRAY_BUFFER,sizeof(Vertex)*data.size(),data.data(),usage);
        }
        if(!lights.empty()){
            glBindBuffer(GL_ARRAY_BUFFER,buffer[1]);
            glBufferData(GL_ARRAY_BUFFER,sizeof(Glow)*lights.size(),lights.data(),usage);
        }
    }
    void draw(bool points=false){
        GLsizei n=GLsizei(points?lights.size():data.size());
        if(!n)return;
        glBindVertexArray(vao[points]);
        glDrawArrays(points?GL_POINTS:GL_TRIANGLES,0,n);
    }
    void drop(){
        reset();glDeleteBuffers(2,buffer);glDeleteVertexArrays(2,vao);
    }
};

Stream gallery[7],matter[7],cube,instruments;
GLuint sky,solid,light,texture;
constexpr V xAxis{1,0,0},zAxis{0,0,1};
void guide(Mesh& m,const Scene& s){
    m.emission=1.f;
    V offset={0,-.228f,-.54f};
    // Three small dials are placed in the scene, never attached to an eye.
    float reveal=ease((s.time-2.5f)*2);
    bool show=s.lost>1 || s.choice!=-2 || s.dual || s.pinchTime>.32f;
    if(reveal>.02f && show){
        for(int j=-1;j<=1;j++){
            V c=offset+xAxis*(.194f*j);
            bool focus=j==s.choice;
            unsigned hue=focus?0xffe692:0xaacbd2;
            float r=(focus?.033f:.027f)*reveal;
            m.tube(c-zAxis*.005f,c,r,r,0x10233d,16);
            for(int i=0;i<44;i++){
                float a=i*tau/44;
                V d=xAxis*sinf(a)+up*cosf(a);
                m.glow(c+(d*r)+zAxis*.001f,.011f,hue,focus&&i<s.hold*44?1.7f:.34f);
            }
            V at=c+zAxis*.0016f;
            if(j){
                V p=at+xAxis*(r*.22f*j);
                for(int k:{-1,1})m.tube(p,at+up*(k*r*.38f)-xAxis*(r*.19f*j),r*.063f,r*.063f,hue,4);
            }else if(s.autoPlay){
                for(int k:{-1,1})m.box(at+xAxis*(k*r*.2f),{r*.13f,r*.66f,.001f},hue);
            }else m.tri(at-xAxis*r*.23f-up*r*.34f,at+xAxis*r*.39f,at-xAxis*r*.23f+up*r*.34f,hue);
        }
    }
    if((show || s.age<3.5f) && reveal>0){
        for(int j=0;j<7;j++){
            V p=offset+V{(j-3)*.040f,-.049f,.006f};
            float heat=sat(1-fabsf(j-s.travel));
            float r=(.002f+.0037f*heat)*reveal;
            m.quad(p-xAxis*r,p+up*r,p+xAxis*r,p-up*r,heat>.24f?0xffce69:0x96aabd);
            m.glow(p,.027f,0xffb867,heat*1.3f);
        }
    }
    if(s.resonance>.02f){
        float rad=.044f*s.resonance;
        for(int k=0;k<165;k++){
            float u=k/165.f;
            V p=mix(s.touch,centre,u);
            V dir=randomDirection(k);
            float a=u*tau*3-s.time*2.86f;
            p=p+(xAxis*cosf(a)+up*sinf(a))*(rad*(.27f+u))+dir*(u*.044f);
            m.glow(p,.004f+.017f*hash(k+5),k%3?0xffd184:0x68e9ff,s.resonance*(1-u)*1.74f);
        }
        m.glow(s.touch,.126f,0xffce75,.54f*s.resonance);
    }
    if(s.pulse>.01f)for(int i=0;i<135;i++){
        V p=centre+randomDirection(i+12)*(.65f*(1-s.pulse));
        m.glow(p,.031f,0xffecaa,s.pulse);
    }
}
struct View {
    const Scene& s;
    const float* vp;
    V eye;
    float scale;
    void use(GLuint program,int layer,float size=1,float opacity=1)const{
        glUseProgram(program);
        auto loc=[&](const char* n){return glGetUniformLocation(program,n);};
        auto vec=[&](const char* n,V v){glUniform3f(loc(n),v.x,v.y,v.z);};
        auto scalar=[&](const char* n,float f){glUniform1f(loc(n),f);};
        glUniformMatrix4fv(loc("vp"),1,GL_FALSE,vp);
        vec("right",s.room.right);vec("forward",s.room.fwd);
        vec("eye",eye);
        V drift=up*(.017f*sinf(1.3f*s.time));
        vec("origin",layer<0?s.room.origin:s.room.point(centre+drift));
        vec("touch",s.room.point(s.touch));
        glUniform1i(loc("layer"),layer);
        scalar("depth",s.travel);scalar("time",s.time);scalar("scale",scale);
        scalar("energy",s.resonance);scalar("zoom",size);scalar("life",opacity);
        scalar("turn",layer<0?0:s.spin+.236f*sinf(s.time*.24f));
        scalar("tip",layer<0?0:s.pitch+.103f*sinf(s.time*.31f));
    }
    void paint(int i,Stream& a,Stream* b,float size,float opacity)const{
        if(opacity<.002f)return;
        use(solid,i,size,opacity);
        glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        a.draw();if(b)b->draw();
        use(light,i,size,opacity);
        glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ZERO,GL_ONE);
        glDepthMask(GL_FALSE);
        a.draw(true);if(b)b->draw(true);
        glDepthMask(GL_TRUE);
    }
};
}
void initGraphics(){
    sky=link(skyVS,skyFS);solid=link(solidVS,solidFS);light=link(glowVS,glowFS);
    texture=caustics();
    cube.init();cube.box({},{2,2,2},0);cube.upload(GL_STATIC_DRAW);
    instruments.init();
    for(int i=0;i<7;i++){
        auto& m=gallery[i];
        m.init();specimen(m,i);m.upload(GL_STATIC_DRAW);
        matter[i].init();
    }
    caption.init(link(lineVS,lineFS));
}
void prepare(const Scene& s){
    instruments.reset();guide(instruments,s);instruments.upload();
    for(int i=int(s.travel);i<=int(ceilf(s.travel));i++){
        auto& m=matter[i];m.reset();kinetics(m,i,s.time,s.resonance);m.upload();
    }
}
void render(const Scene& s,const float* vp,V eye){
    GLint rect[4];glGetIntegerv(GL_VIEWPORT,rect);
    const View view{s,vp,eye,.68f*rect[3]};
    glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    glClearColor(.01f,.015f,.028f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
    glDisable(GL_DEPTH_TEST);view.use(sky,-1);cube.draw();
    glEnable(GL_DEPTH_TEST);glEnable(GL_BLEND);
    // Scale around the specimen, leaving head motion and the horizon untouched.
    int lo=int(s.travel),hi=int(ceilf(s.travel));
    for(int i=lo;i<=hi;i++){
        float phase=s.travel-i;
        float opacity=1-ease(fabsf(phase));
        float size=exp2f(phase*1.46f);
        if(i!=lo)glClear(GL_DEPTH_BUFFER_BIT);
        view.paint(i,gallery[i],&matter[i],size,opacity);
    }
    glClear(GL_DEPTH_BUFFER_BIT);
    view.paint(-1,instruments,nullptr,1,1);
    drawHands(s,vp,eye);
    glEnable(GL_BLEND);caption.draw(s,vp);glDisable(GL_BLEND);
    glBindVertexArray(0);glUseProgram(0);
}
void shutdownGraphics(){
    for(auto& m:gallery)m.drop();
    for(auto& m:matter)m.drop();
    cube.drop();instruments.drop();caption.drop();
    for(GLuint p:{sky,solid,light})glDeleteProgram(p);
    glDeleteTextures(1,&texture);
}
