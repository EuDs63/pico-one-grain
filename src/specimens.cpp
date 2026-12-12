#include "geometry.h"
constexpr V X{1,0,0},Z{0,0,1};
constexpr unsigned pearl=0xffedbc,amber=0xff963e,brass=0xe89b47,aqua=0x53ffdc,
    lilac=0xa18aff,ink=0x173356,rose=0xff689c,ice=0x8eeeff;
V randomDirection(int i){
    float a=tau*hash(i*3+76),y=hash(i*3+7)*2-1,r=sqrtf(std::max(0.f,1-y*y));
    return {r*cosf(a),y,r*sinf(a)};
}
namespace {
V circle(V x,V y,float a){return x*cosf(a)+y*sinf(a);}
void loop(Mesh& m,V p,V x,V y,float r,float thickness,unsigned color,int n=64){
    V old=p+x*r;
    for(int i=1;i<=n;i++){
        V q=p+circle(x,y,i*tau/n)*r;
        m.tube(old,q,thickness,thickness,color,4);old=q;
    }
}
void gem(Mesh& m,V p,V axis,float r,float h,int seed,bool sea=false){
    V n=unit(axis),x=unit(cross(n,fabsf(n.z)>.87f?X:Z)),y=cross(n,x);
    V end=p+n*h,cap=end+n*(r*.82f);
    unsigned sunset[]={0x713c5a,0x9a4962,0xff9652,0xfcc374,0xff7530,0xffddb5};
    unsigned ocean[]={0x0a355c,0x205d75,0x19a1b3,0x52e3dd,0x93f5ea,0x4786bb};
    auto colors=sea?ocean:sunset;
    for(int k=0;k<6;k++){
        V a=circle(x,y,tau*k/6+seed)*r,b=circle(x,y,tau*(k+1)/6+seed)*r;
        int j=int(hash(seed*32+k)*6);
        m.tri(p+a*.86f,p+b*.86f,end+a,colors[j]);
        m.tri(end+b,p+b*.86f,end+a,colors[(j+1)%6]);
        m.tri(end+a,end+b,cap,colors[3+j%3]);
        m.tri(p,p+a*.86f,p+b*.86f,colors[j%3]);
        if(k%2==0)m.glow(end+a,.19f*r,sea?ice:pearl,1.74f);
    }
}
void grain(Mesh& m){
    const V a=unit({.92f,.25f,.1f}),b=unit(cross(Z,a)),n=cross(a,b);
    auto shard=[&](int i,int j){
        if(!j)return b*-.119f;
        if(j==5)return b*.132f;
        float v=tau*((i%10)*.10f+.039f*j);
        float r=(j==1||j==4?.098f:.139f)*(.79f+.33f*hash(77*j+i%10));
        return (a*cosf(v)+n*(sinf(v)*.76f))*r+b*((j-2.5f)*.057f);
    };
    unsigned colors[]={0xffd590,0xb9692b,0xffe7a7,0xe59a47,0xffc861,0xac5327,0xfff4d2};
    for(int i=0;i<10;i++)for(int j=0;j<5;j++){
        V p=shard(i,j),q=shard(i+1,j),u=shard(i,j+1),v=shard(i+1,j+1);
        m.tri(p,q,u,colors[(i*3+j)%7]);m.tri(v,u,q,colors[(i*7+j*2)%7]);
        for(int k=0;k<8;k++){
            float w=hash(875*i+13*j+k);
            V f=mix(mix(p,q,w),mix(u,v,w),hash(77*i+91*j+k));
            m.glow(f*1.015f,.008f+.023f*hash(k*49+i),pearl,.7f);
        }
    }
    m.emission=.5f;
    for(int i=0;i<4;i++){
        V x=circle(X,up,.16f*i-.24f),y=cross(Z,x);
        loop(m,{},x,y,.205f+.011f*i,i==0?.0024f:.0008f,i%2?amber:pearl,96);
    }
    for(int i=0;i<144;i++){
        V d=circle(X,up,i*tau/144);
        m.tube(d*.244f,d*(i%12?.249f:.267f),i%12?.00082f:.00185f,.0007f,pearl,3);
        if(i%12==0)m.glow(d*.263f,.022f,pearl,1.3f);
    }
    for(int j=0;j<3;j++){
        V c{0,-.337f-.025f*j,0};
        m.tube(c-up*.019f,c,.195f+.04f*j,.198f+.04f*j,j%2?brass:ink,256);
        loop(m,c+up*.002f,X,Z,.176f+.04f*j,.003f,pearl,80);
    }
    for(int i=0;i<8;i++){
        V p=circle(X,Z,i*tau/8)*.174f-up*.334f;
        m.tube(p,p+up*.041f,.009f,0,brass);
    }
    for(int i=0;i<900;i++){
        float f=hash(i+17),a=i*2.4f;
        m.glow(circle(X,Z,a)*(.01f+.044f*f)+up*(-.331f+.2f*f),.009f,amber,.48f);
    }
}
void geode(Mesh& m){
    for(int k=0;k<204;k++){
        float a=k*2.39996f,z=hash(742+k);
        float r=.46f+.45f*hash(66+k);
        V d=circle(X,up,a);
        V p=d*r+Z*(.22f-1.15f*z);
        V axis=unit(d*-1+randomDirection(78+k)*.4f+Z*.3f);
        gem(m,p,axis,.033f+.088f*hash(871+k),r*(.18f+.35f*hash(k+992)),k,z>.69f);
    }
    for(int i=0;i<11;i++){
        V base{0,-.195f,-.02f};
        float a=tau*i/11;
        V d=circle(X,Z,a);
        gem(m,base+d*.054f,up+d*(i==0?0:.43f+.87f*hash(i+100)),i==0?.078f:.044f,i==0?.389f:.135f+hash(i+5)*.17f,i+97,true);
    }
    for(int i=0;i<15;i++){
        V p=randomDirection(i+800)*.238f;
        m.glow(p,.047f,pearl,1.65f);
    }
}
void rosette(Mesh& m,V p,V n,float r,int k){
    V x=unit(cross(up,n)),y=cross(n,x);
    unsigned c=k%2?aqua:0xffad48;
    m.emission=.57f;
    for(int j=0;j<4;j++)loop(m,p,x,y,r*(1-.048f*j),r*.009f,j%2?pearl:c,42);
    for(int j=0;j<46;j++){
        float a=j*tau/46;
        V d=circle(x,y,a);
        V b=p+d*r;
        V k1=p+circle(x,y,a+.065f)*(.29f*r)+n*(.15f*r);
        m.tube(k1,b,r*.005f,r*.014f,c,3);
        for(int i=0;i<8;i++){
            float f=i/8.f;
            m.glow(mix(k1,b,f)+n*(.022f*r),r*.092f,i%3?ice:c,.83f);
        }
        m.tube(b,b+d*(r*.104f),r*.009f,.00001f,ice,3);
    }
    m.ball(p+n*(.12f*r),{r*.25f,r*.25f,r*.22f},k%2?0x4bc5c5:amber,12,6);
    m.glow(p+n*(.33f*r),r*1.36f,c,.86f);
}
void tide(Mesh& m){
    rosette(m,{},unit({.34f,.15f,1}),.209f,3);
    for(int i=1;i<11;i++){
        float a=i*2.39996f;
        V d=circle(X,up,a);
        V c=d*(.36f+.54f*hash(i+85))+Z*(.21f-.95f*hash(i+7));
        rosette(m,c,unit({cosf(i*13.f),sinf(i*7.f),.46f}),.078f+.118f*hash(i+139),i);
    }
    for(int i=0;i<4200;i++){
        V p=randomDirection(i)*(.37f+.91f*hash(i+6));
        m.glow(p,.004f+hash(i+2)*.022f,i%2?0x59ecee:0xfcab49,.6f);
    }
}
void lattice(Mesh& m){
    V axis=unit({.79f,.56f,-.24f}),x=unit(cross(axis,Z)),y=cross(x,axis);
    V prev[2]{};
    for(int i=0;i<52;i++){
        float u=i-25.5f,a=u*.393f;
        V p=axis*(u*.0405f),d=circle(x,y,a)*.175f;
        V q[2]={p+d,p-d};
        for(int k=0;k<2;k++){
            m.ball(q[k],V{1,1,1}*.035f,k?0x68ecec:0xff743b,9,6);
            if(i)m.tube(prev[k],q[k],.012f,.012f,k?0x209495:0xb03854,6);
            prev[k]=q[k];
            for(int j=1;j<=3;j++){
                V f=mix(q[k],p,j*.31f);
                m.ball(f,{.013f,.013f,.013f},j%2?ice:pearl);
            }
        }
        m.tube(p,p+d,.006f,.006f,0xffd497,5);
        m.tube(p,p-d,.006f,.006f,ice,5);
    }
    for(int l=0;l<2;l++)for(int i=-5;i<=5;i++)for(int j=-3;j<=3;j++){
        V p={.39f*(i+.5f*(j&1)),.36f*j,-.67f-l*.52f};
        auto atom=[&](V w){m.ball(w,{.047f,.047f,.047f},l?0x7089d5:0x19b3ce,6,4);};
        V q=p+V{0,.195f,.042f};
        atom(p);atom(q);
        m.tube(p,q,.005f,.005f,0x48a6ae,4);
        for(int h:{-1,1})m.tube(q,p+V{h*.195f,.36f,0},.005f,.005f,0x3d909a,4);
    }
}
void atom(Mesh& m){
    for(int i=0;i<52;i++){
        V p=randomDirection(i+45)*(.041f+.033f*hash(i+30));
        m.ball(p,{.025f,.025f,.025f},i%2?0xff684c:0xffc865,9,5);
        m.glow(p,.184f,0xff643b,.22f);
    }
    for(int i=0;i<26500;i++){
        float a=i*tau/6;
        V d=unit({cosf(a),sinf(a),.28f*(i%2?1.f:-1.f)});
        V n=unit(cross(d,Z)),b=cross(n,d);
        float r=.086f+.43f*(hash(2*i+2)+hash(i+98)+hash(i+702))/3.f;
        float f=sinf((r-.086f)*tau/.86f);
        float q=i*2.39996f,u=.129f*sqrtf(hash(i+262))*f;
        V p=d*r+circle(n,b,q)*u;
        m.glow(p,.006f+.013f*hash(i+9),i%2?0x9355ff:0x25cdfb,.47f);
    }
}
V knot(float a,float r,float phase){
    V e=circle(X,up,2*a);
    return e*(.31f+(.142f+r)*cosf(3*a+phase))+Z*((.164f+r)*sinf(3*a+phase));
}
void quantum(Mesh& m){
    for(int j=0;j<37;j++){
        float r=(j-18)*.0032f;
        for(int k=0;k<620;k++){
            float a=tau*(k+hash(j))/620;
            V p=knot(a,r,.20f*sinf(j*.357f));
            unsigned c=j<12?0x3dddda:j<24?0xf49062:0x7f67ff;
            m.glow(p,.010f+.008f*hash(k+7),c,.67f);
        }
    }
    for(int i=0;i<12;i++){
        float a=tau*i/12;
        V d=circle(X,up,a);
        for(int j=0;j<280;j++){
            float f=j/280.f;
            V p=d*(.7f+f*1.66f)+circle(cross(d,Z),Z,tau*f*2.27f+i)*(.04f+.27f*f);
            m.glow(p,.014f,lilac,.8f);
        }
    }
}
void galaxy(Mesh& m){
    V x=unit({1,.26f,0}),y=unit({-.14f,.54f,-.83f}),z=unit(cross(x,y));
    for(int i=0;i<39900;i++){
        float r=.012f+.902f*powf(hash(i+47891),1.42f);
        float scatter=(hash(i+1)+hash(i+23591)+hash(i+1727)-1.5f);
        float a=tau*(i%4)*.25f+4.3f*logf(.154f+r)+(.35f+.47f*r)*scatter;
        if(i%7==0)a=tau*hash(i+55);
        float width=.039f+.046f*expf(-r*12);
        V p=circle(x,y,a)*r+z*((hash(i+6)+hash(i+2891)-1)*width);
        float k=hash(i+36);
        unsigned c=r<.143f?0xff9e45:k<.19f?rose:k<.29f?pearl:k<.41f?0x7549df:0x3e90fc;
        float bright=(.14f+.64f*k)*(.30f+sat(r*3))*(1-.65f*ease((r-.69f)*4));
        m.glow(p,.005f+.013f*k,c,bright);
        if(i%31==0)m.glow(p,.071f,c,.135f);
        if(i%167==0)m.glow(p,.019f,0xffefc7,2.8f);
    }
    for(int i=0;i<1600;i++)m.glow(randomDirection(i)*(.012f+.075f*hash(i+479)),.017f,0xffb770,.165f);
    m.glow({},.43f,0xff7627,.86f);m.glow({},.21f,pearl,1.48f);
}
}
void specimen(Mesh& m,int layer){
    switch(layer){
        case 0:grain(m);break;
        case 1:geode(m);break;
        case 2:tide(m);break;
        case 3:lattice(m);break;
        case 4:atom(m);break;
        case 5:quantum(m);break;
        case 6:galaxy(m);break;
    }
}
void kinetics(Mesh& m,int layer,float t,float response){
    m.emission=.78f;
    if(layer==2)for(int k=0;k<14;k++){
        float a=k*2.4f+t*.078f;
        V dir=circle(X,up,a);
        V p=dir*(.298f+hash(k+147)*.41f)+Z*(.30f*sinf(3*a)-.16f);
        m.ball(p,{.053f,.024f,.031f},k%2?0xe4654d:0x23b5ab,9,6);
        m.glow(p+Z*.028f,.073f,pearl,1.3f);
        for(int j=0;j<22;j++){
            float u=tau*j/22;
            V d={.05f*cosf(u),.022f*sinf(u),0};
            m.tube(p+d,p+d*1.51f+V{.008f*sinf(j+5*t),0,.017f*cosf(j+5*t)},.0016f,.0001f,ice,3);
        }
    }
    if(layer==4)for(int k=0;k<3;k++){
        V a=circle(X,up,k*tau/3+.56f);
        V b=unit(cross(a,Z)*.27f+Z*.93f);
        for(int j=0;j<122;j++){
            V p=circle(a,b,k*2.1f+t*(.98f+.4f*response)-j*.009f)*.44f;
            m.glow(p,j==0?.065f:.014f,j?ice:pearl,(1-j/122.f)*1.7f);
        }
    }
    if(layer==5)for(int i=0;i<23;i++){
        V p=knot(i*tau/23+t*.21f,0,0);
        m.glow(p,.079f,pearl,1.4f);m.ball(p,{.009f,.009f,.009f},pearl,5,4);
    }
    for(int j=0;j<160;j++){
        float f=hash(j+256)+t*(.024f+.031f*hash(j+754));
        f-=floorf(f);
        float a=j*2.4f+t*.135f;
        V p=V{cosf(a),0,sinf(a)}*(.182f+hash(j+19)*.48f)+up*(f-.5f)*1.24f;
        m.glow(p,.008f+hash(j+88)*.012f,layer%2?aqua:pearl,sinf(f*tau*.5f)*1.22f);
    }
}
