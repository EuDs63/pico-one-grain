// Feed synthetic OpenXR joints and head poses to the production control loop.
#include "scene.h"
#include <cstdio>
#include <cstdlib>

namespace {
int hz, events[8]{};
float lastPan, lastProgress;
#define CHECK(x) do { if (!(x)) { \
    std::fprintf(stderr,"FAIL %d Hz %s:%d %s\n",hz,__func__,__LINE__,#x); \
    std::exit(1); } } while (0)

bool near(float a,float b){return std::fabs(a-b)<.0005f;}
bool near(V a,V b){return (a-b).len()<.0005f;}
constexpr V idle{.08f,.02f,-.23f};
constexpr float opened=.064f, closed=.016f;

struct Rig {
    Scene s;
    V eye{.41f,1.58f,-.36f},front=unit(V{.63f,0,-.82f}),look=front;
    void advance(float seconds){
        for(int j=0;j<std::lround(seconds*hz);j++){
            step(s,1.f/hz,eye,look);
            CHECK(s.travel>=0 && s.travel<=6 && s.stage==int(std::round(s.travel)));
            CHECK(s.goal>=0 && s.goal<=6 && s.resonance>=0 && s.resonance<=1);
            CHECK(std::isfinite(s.pitch) && std::isfinite(s.spin));
        }
    }
    Rig(){
        advance(.55f);
        CHECK(s.ready && s.autoPlay && s.choice==-2 && s.wait==0);
        CHECK(near(s.room.origin,eye) && near(s.room.fwd,front));
    }
    void aim(int n){look=unit(s.button(n)-eye);}
    void away(){look=front;advance(.45f);}
    void fingers(int i,V midpoint,float gap){
        auto& h=s.hands[i];h.active=true;
        h.joints[5]=s.room.point(midpoint-up*(gap*.5f));
        h.joints[10]=s.room.point(midpoint+up*(gap*.5f));
    }
    void press(int i){
        fingers(i,idle,opened);advance(.1f);
        fingers(i,idle,closed);advance(.085f);
        CHECK(s.owner==i && s.down[i] && !s.drag);
    }
    void release(int i){
        fingers(i,idle,opened);advance(1.1f);
        CHECK(!s.down[i] && s.owner==-1);
    }
    void tap(int i,bool back=false){
        press(i);
        if(back)advance(.82f);
        release(i);
    }
    void both(float gap,bool pinch,float duration=.2f){
        for(int i=0;i<2;i++)
            fingers(i,{gap*(i?.5f:-.5f),.045f,-.22f},pinch?closed:opened);
        advance(duration);
    }
    void steady(int stage){
        advance(24.5f);
        CHECK(!s.autoPlay && s.stage==stage && s.travel==stage && s.goal==stage);
    }
    void pause(){
        float time=s.time;
        step(s,0,eye,look);
        CHECK(time==s.time && !s.drag && !s.dual && s.owner==-1);
        CHECK(!s.down[0] && !s.down[1] && !s.armed[0] && !s.armed[1]);
        CHECK(s.visitor==-1 && s.resonance==0 && s.charge==0 && s.hold==0);
    }
};

void tour(){
    Rig r;auto& s=r.s;
    r.advance(11);
    CHECK(s.stage==0 && s.goal==0);
    for(int target:{1,2,3,4,5,6,5,4,3,2,1,0,1}){
        int prev=s.stage;
        for(int j=0;j<14 && s.stage==prev;j++)r.advance(1);
        CHECK(s.autoPlay && s.stage==target && s.direction==target-prev);
        r.advance(.55f);
        CHECK(s.travel==target && s.goal==target);
    }
}

void buttons(){
    Rig r;auto& s=r.s;
    r.aim(1);r.advance(.5f);
    CHECK(s.choice==1 && s.hold==0); // hand-loss grace period
    r.advance(.65f);CHECK(s.hold>.2f && s.hold<1 && s.goal==0);
    r.away();CHECK(s.hold==0 && !s.locked);
    r.aim(1);r.advance(2.6f);
    CHECK(s.locked && s.stage==1 && !s.autoPlay);
    r.advance(4);CHECK(s.stage==1); // a single uninterrupted gaze acts once
    r.aim(-1);r.advance(2.6f);CHECK(s.choice==-1 && s.stage==0);
    r.aim(0);r.advance(2.6f);CHECK(s.choice==0 && s.autoPlay);
    r.away();r.advance(13);CHECK(s.stage==1);
    r.aim(0);r.advance(1.45f);CHECK(!s.autoPlay);
    r.away();r.steady(1);
    r.aim(1);r.fingers(1,idle,opened);r.advance(3);
    CHECK(!s.locked && s.hold==0 && s.stage==1);
    r.tap(1,true);CHECK(s.stage==2); // aimed button takes priority over pinch duration
    r.aim(-1);r.tap(0);CHECK(s.stage==1);
    r.aim(0);r.tap(0);CHECK(s.autoPlay);
}

void oneHand(int i){
    Rig r;auto& s=r.s;
    for(int k=1;k<=6;k++){r.tap(i);CHECK(s.stage==k && !s.autoPlay);}
    r.tap(i);CHECK(s.stage==6);
    for(int k=5;k>=0;k--){r.tap(i,true);CHECK(s.stage==k);}
    r.tap(i,true);r.steady(0);

    Rig rotate;auto& a=rotate.s;
    rotate.press(i);
    rotate.fingers(i,idle+V{.14f,.12f,0},closed);rotate.advance(.56f);
    CHECK(a.drag && !a.autoPlay && near(a.yaw,.784f) && near(a.tilt,-.48f));
    CHECK(std::fabs(a.spin-a.yaw)<.01f && std::fabs(a.pitch-a.tilt)<.01f);
    rotate.fingers(i,idle+V{-.12f,.46f,0},closed);rotate.advance(.3f);
    CHECK(a.yaw<0 && near(a.tilt,-1.26f));
    rotate.fingers(i,idle+V{-.12f,-.46f,0},closed);rotate.advance(.3f);
    CHECK(near(a.tilt,1.26f));
    rotate.release(i);rotate.steady(0);
    CHECK(near(a.pitch,a.tilt) && near(a.spin,a.yaw));
}

void twoHands(){
    Rig r;auto& s=r.s;
    r.both(.20f,false);r.both(.20f,true);
    CHECK(s.dual && s.charge==0 && !s.autoPlay && s.owner<0);
    r.both(.30f,true);
    CHECK(near(s.goal,.46f) && near(s.travel,.46f) && near(s.charge,.5f));
    r.both(.61f,true,.55f);
    CHECK(near(s.goal,1.886f) && near(s.travel,s.goal) && s.charge==1);
    r.fingers(0,idle,opened);r.advance(.35f);
    CHECK(!s.dual && s.down[1] && s.goal==2 && s.charge==0);
    r.release(1);r.steady(2);
    r.both(.64f,false);r.both(.64f,true);
    r.both(.28f,true,.53f);CHECK(near(s.goal,.344f));
    r.both(.28f,false);r.steady(0);
}

void interruptions(int i){
    Rig r;auto& s=r.s;
    r.press(i);s.hands[i].active=false;r.advance(.2f);
    CHECK(!s.down[i] && s.owner<0 && !s.armed[i]);
    r.fingers(i,idle,closed);r.advance(.95f);r.release(i);
    CHECK(s.stage==0 && s.autoPlay);
    r.press(i);r.pause();r.advance(.7f);r.release(i);
    CHECK(s.stage==0 && s.autoPlay);
    r.both(.25f,false);r.both(.25f,true);r.both(.45f,true,.4f);
    s.hands[i].active=false;r.advance(.33f);
    CHECK(!s.dual && s.owner<0 && s.goal==1 && !s.charge);
    r.release(1-i);CHECK(s.stage==1);
    r.both(.26f,false);r.both(.26f,true);r.both(.44f,true,.4f);
    r.pause();r.advance(.54f);r.both(.44f,false);
    CHECK(s.goal==2 && s.stage==2);
    s.hands[0].active=s.hands[1].active=false;
    r.aim(-1);r.advance(1.8f);CHECK(s.hold>.3f);
    r.pause();r.advance(.5f);CHECK(s.goal==2 && !s.locked);
    r.away();r.steady(2);
}

void touch(int i){
    Rig r;auto& s=r.s;
    const V p{.18f,.08f,-.43f};
    int n=events[3];
    r.fingers(i,p,opened);r.advance(.67f);
    CHECK(s.visitor==i && near(s.touch,p+up*(opened*.5f)));
    CHECK(events[3]==n+1 && s.resonance>.98f && near(lastPan,.54f) && lastProgress>.61f);
    r.fingers(i,{-.18f,.08f,-.43f},opened);r.advance(.035f);
    CHECK(s.touch.x>-.17f && s.touch.x<.17f);
    r.advance(.7f);CHECK(lastPan<-.52f && events[3]==n+1);
    r.aim(0);r.advance(.9f);CHECK(s.visitor==-1 && s.resonance<.03f);
    r.away();CHECK(events[3]==n+2 && s.visitor==i);
    r.pause();
    for(V q:{V{.45f,0,-.43f},V{0,.32f,-.43f},V{0,0,-.21f}}){
        r.fingers(i,q,opened);r.advance(.1f);CHECK(s.visitor<0);
    }
}
}

void chime(int stage,int event,float pan,float progress){
    CHECK(stage>=0 && stage<=6 && event>=0 && event<=7);
    CHECK(pan>=-1 && pan<=1 && progress>=0 && progress<=1);
    lastPan=pan;lastProgress=progress;events[event]++;
}

int main(){
    for(int rate:{60,72,90,120}){
        hz=rate;
        tour();buttons();twoHands();
        for(int i=0;i<2;i++){oneHand(i);interruptions(i);touch(i);}
        for(int e=1;e<=7;e++){CHECK(events[e]>0);events[e]=0;}
        std::printf("PASS %d Hz tour, seven stages, buttons, pinch, zoom, rotation, tracking loss and touch\n",hz);
    }
}
