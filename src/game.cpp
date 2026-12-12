#include "scene.h"
namespace {
void resetInput(Scene& s){
    s.down[0]=s.down[1]=s.armed[0]=s.armed[1]=false;
    s.dual=s.drag=s.locked=false;
    s.owner=s.visitor=-1;s.choice=-2;
    s.pinchTime=s.charge=s.hold=s.resonance=0;
    s.goal=roundf(s.goal);s.wait=.4f;
}
void action(Scene& s,int dir){
    if(dir==0)s.autoPlay=!s.autoPlay;
    else{
        s.autoPlay=false;
        s.goal=std::clamp(roundf(s.goal)+dir,0.f,6.f);
    }
    s.wait=.28f;s.age=0;s.pulse=1;
}
}
void step(Scene& s,float dt,V head,V forward){
    s.head=head;s.facing=unit(forward);
    if(!s.ready){
        V f=unit({forward.x,0,forward.z});
        if(f.len()<.99f)f={0,0,-1};
        s.room={head,cross(f,up),f};
        s.ready=true;
        resetInput(s);
    }
    if(!(dt>0)){resetInput(s);return;}
    dt=std::min(.05f,dt);
    s.time+=dt;s.age+=dt;s.wait=std::max(0.f,s.wait-dt);
    s.pulse=std::max(0.f,s.pulse-dt*1.52f);
    int event=0,tracked=0,count=0,newHand=-1;
    V tips[2];
    for(int i=0;i<2;i++){
        auto& h=s.hands[i];
        if(!h.active){
            s.armed[i]=false;s.down[i]=false;
            if(i==s.owner){s.owner=-1;s.drag=false;s.pinchTime=0;}
            continue;
        }
        ++tracked;
        tips[i]=s.room.local((h.joints[5]+h.joints[10])*.5f);
        float d=(h.joints[5]-h.joints[10]).len();
        if(d>.044f){s.armed[i]=true;s.down[i]=false;}
        if(d<.025f && s.armed[i]){
            s.down[i]=true;s.armed[i]=false;newHand=i;
        }
        count+=s.down[i];
    }
    s.lost=tracked?0:s.lost+dt;
    int look=-2;
    for(int j=-1;j<=1;j++)
        if(dot(unit(s.button(j)-head),s.facing)>.992f)look=j;
    if(look!=s.choice){s.hold=0;s.locked=false;s.choice=look;}
    if(count==2){
        float d=(tips[0]-tips[1]).len();
        if(!s.dual){
            s.dual=true;s.base=s.travel;s.gap=d;
            s.owner=-1;s.drag=false;s.pinchTime=0;s.autoPlay=false;event=2;
        }
        s.goal=std::clamp(s.base+(d-s.gap)*4.6f,0.f,6.f);
        s.charge=sat(fabsf(d-s.gap)*5.f);
        s.hold=0;
    }else if(s.dual){
        // Lifting one finger ends the shared gesture. The other does not tap.
        s.dual=false;s.goal=roundf(s.goal);s.charge=0;s.wait=.18f;
        s.owner=-1;s.pulse=.48f;
    }else if(s.owner>=0){
        int i=s.owner;
        if(s.down[i]){
            s.pinchTime+=dt;
            V diff=tips[i]-s.grab;
            if(diff.len()>.037f)s.drag=true;
            if(s.drag){
                s.yaw+=(tips[i].x-s.prev.x)*5.6f;
                s.tilt=std::clamp(s.tilt-(tips[i].y-s.prev.y)*4.f,-1.26f,1.26f);
                s.autoPlay=false;
            }
            s.prev=tips[i];
        }else{
            if(!s.drag && count==0 && s.hands[i].active){
                int k=s.choice;
                if(k==-2)k=s.pinchTime>.72f?-1:1;
                action(s,k);event=1;
            }
            s.owner=-1;s.pinchTime=0;s.drag=false;
        }
    }else if(newHand>=0 && s.wait<=0){
        s.owner=newHand;s.grab=s.prev=tips[newHand];s.pinchTime=0;s.drag=false;
    }
    if(!s.locked && look!=-2 && s.lost>1.1f && !count && s.wait==0){
        s.hold=sat(s.hold+dt/1.26f);
        if(s.hold>=1){action(s,look);s.locked=true;event=1;}
    }else s.hold=0;
    if(s.autoPlay && !s.dual && s.owner<0 && look==-2 &&
        s.age>12 && fabsf(s.travel-s.goal)<.01f){
        if(s.stage==6)s.direction=-1;
        if(s.stage==0)s.direction=1;
        s.goal=s.stage+s.direction;s.age=0;
    }
    float speed=s.dual?3.9f:1.12f;
    s.travel+=std::clamp(s.goal-s.travel,-dt*speed,dt*speed);
    int stage=int(roundf(s.travel));
    if(stage!=s.stage){
        s.stage=stage;s.age=0;s.pulse=1.f;event=1+stage;
    }
    s.spin+=(s.yaw-s.spin)*(1-expf(-dt*12));
    s.pitch+=(s.tilt-s.pitch)*(1-expf(-dt*10));

    int visitor=-1;
    for(int i=0;i<2;i++)if(!count && s.hands[i].active && s.armed[i]){
        V t=s.room.local(s.hands[i].joints[10]);
        if(-t.z>.30f && fabsf(t.y+.015f)<.26f && fabsf(t.x)<.36f && look==-2){
            s.touch=s.visitor<0?t:mix(s.touch,t,1-expf(-dt*14.f));
            visitor=i;break;
        }
    }
    if(visitor>=0 && s.visitor<0 && s.resonance<.2f && !event)event=3;
    s.visitor=visitor;
    s.resonance+=(float(visitor>=0)-s.resonance)*(1-expf(-dt*(visitor>=0?7.5f:4.2f)));
    chime(s.stage,event,std::clamp(s.touch.x*3.f,-1.f,1.f),std::max({s.resonance*.63f,s.hold,s.charge*.46f}));
}
