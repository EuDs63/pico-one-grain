#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#include <android/log.h>
#endif

namespace {
constexpr int rate=48000;
constexpr float circle=6.283185307179586f;
static_assert(std::atomic<uint32_t>::is_always_lock_free,"32-bit control words required");

// The latest tracking pose is replaceable. A brief strike has to survive until
// the sound thread wakes up, together with its exact direction at that instant.
struct Trigger {int event; float pan; bool arrival;};
struct Mailbox {
    std::atomic<uint32_t> pose{0x800u<<4},head{0},tail{0};
    Trigger queue[32]{};
    void push(Trigger v){
        uint32_t h=head.load(std::memory_order_relaxed);
        if(h-tail.load(std::memory_order_acquire)>=32)return;
        queue[h%32]=v;
        head.store(h+1,std::memory_order_release);
    }
    bool next(Trigger& v){
        uint32_t t=tail.load(std::memory_order_relaxed);
        if(t==head.load(std::memory_order_acquire))return false;
        v=queue[t%32];
        tail.store(t+1,std::memory_order_release);
        return true;
    }
} mail;

struct SineTable {
    float values[2049];
    SineTable(){
        for(int i=0;i<2048;i++)values[i]=sinf(i*(circle/2048.f));
        values[2048]=0;
    }
    float operator()(uint32_t p)const{
        unsigned i=p>>21;
        float a=float(p&0x1fffffu)*(1.f/2097152);
        return values[i]+a*(values[i+1]-values[i]);
    }
};
const SineTable sine;
constexpr uint32_t stepFor(float hz){return uint32_t(hz*(4294967296.f/rate)+.5f);}
struct Osc {
    uint32_t phase=0;
    float tick(float hz){phase+=stepFor(hz);return sine(phase);}
};

// The poles split a single stream of noise into the low rush below a wave,
// the band from the breaking crest, and spray. The two ears get different surf.
struct Surf {
    uint32_t seed;
    float spray=0,foam=0,deep=0,floor=0;
    float tick(float breaker,float under,float air){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        float x=float(seed>>8)*(1.f/8388608.f)-1;
        spray+=(x-spray)*.183f;
        foam+=(spray-foam)*.061f;
        deep+=(foam-deep)*.014f;
        floor+=(deep-floor)*.006f;
        return (deep-floor)*under+(foam-deep)*breaker+(spray-foam)*air;
    }
};

// One family of five notes, transformed as the observer crosses each scale.
// Number 1 is C2. The two high octaves are reserved for points of light.
constexpr float pitch[]={
    0,65.40639f,77.78175f,87.30706f,97.99886f,116.54094f,
    130.8128f,155.5635f,174.6141f,195.9977f,233.0819f,
    261.6256f,311.1270f,349.2282f,391.9954f,466.1638f,
    523.2511f,622.2540f,698.4565f,783.9909f,932.3275f,
    1046.502f,1244.508f,1396.913f,1567.982f,1864.655f
};
enum Timbre { Shell,Quartz,Bubble,Bond,Ion,Knot,Star };
struct Material {
    float ratio,upper,ring,brightness,attack,slide,drift,tail;
};
constexpr Material materials[]={
    // Modal frequencies, excitation, pitch at onset and relaxation rates.
    {2.002f,3.01f,.23f,.093f,.0031f, .018f,.99881f,.999913f}, // shell
    {2.713f,4.18f,.32f,.120f,.0064f, .000f,1.f,    .999976f}, // quartz
    {1.998f,3.12f,.16f,.056f,.0140f,-.335f,.99821f,.999481f}, // bubble
    {1.571f,2.76f,.40f,.207f,.0121f, .340f,.99647f,.999527f}, // bond
    {2.016f,4.07f,.26f,.087f,.0054f, .132f,.99949f,.999867f}, // ion
    {1.501f,2.98f,.38f,.123f,.0025f,-.051f,.99943f,.999945f}, // knot
    {1.0017f,2.0f,.49f,.197f,.00046f,.005f,.99987f,.999980f}  // star
};

struct Voice {
    Osc root,ring,upper;
    float hz=0,volume=0,decay=1,bright=0,attack=0,bend=0,left=0,right=0;
    int delay=0;
    Timbre kind=Shell;
    void start(float f,float gain,float pan,float seconds,int ms,Timbre color){
        kind=color;hz=f;volume=gain;delay=ms*(rate/1000);
        left=sqrtf(1-pan*.87f);right=sqrtf(1+pan*.87f);
        decay=expf(-1.f/(seconds*rate));
        attack=0;bright=1;bend=materials[color].slide;
        root.phase=ring.phase=upper.phase=0;
    }
    void mix(float& l,float& r){
        if(volume<.000032f)return;
        if(delay>0){--delay;return;}
        const auto& m=materials[kind];
        attack+=(1-attack)*m.attack;
        bright*=m.tail;
        bend*=m.drift;
        float f=hz*(1+bend);
        float x=root.tick(f)+bright*(m.ring*ring.tick(f*m.ratio)+m.brightness*upper.tick(f*m.upper));
        float s=attack*volume*x;
        l+=s*left;r+=s*right;
        volume*=decay;
    }
};

template<int N> struct Reflection {
    int p=0;
    float buf[N]{},out=0;
    void write(float x){
        out+=(buf[p]-out)*.39f;buf[p]=x;
        if(++p==N)p=0;
    }
};
// Damped orthogonal feedback between four walls rather than four equally
// spaced echoes. Every return can arrive from several new directions.
struct Hall {
    Reflection<1693> a;
    Reflection<2111> b;
    Reflection<2819> c;
    Reflection<3251> d;
    void mix(float& l,float& r,float depth){
        float x=a.out+b.out,y=a.out-b.out,z=c.out+d.out,w=c.out-d.out;
        float f=.393f+.031f*depth;
        a.write(l*.21f+f*(x+z));
        b.write(r*.21f+f*(y+w));
        c.write(l*.14f+f*(x-z));
        d.write(-r*.14f+f*(y-w));
        l+=.56f*(y+z);
        r+=.56f*(x-w);
    }
};

// A two-bar score per world. A zero is a rest. Tempo, placement and register
// change at each boundary while C, E-flat, F, G and B-flat stay in tune across it.
struct Score {
    int intervalMs;
    float gain,release;
    uint8_t notes[16];
};
constexpr Score scores[]={
    {590,.039f,1.25f,{ 6, 0, 0,14, 0,13, 0, 0, 5, 0, 0,12, 0, 0,11, 0}}, // backwash
    {445,.025f,1.31f,{11, 0,19, 0, 0,16, 0, 0,14, 0, 0,21, 0,17, 0, 0}}, // glints
    {348,.029f, .31f,{ 9, 0, 0,16, 0, 0, 0,13, 0, 0,18,19, 0, 0,15, 0}}, // rise
    {214,.041f, .21f,{ 6, 0,11, 9, 0,14, 8, 0, 6, 0,11,10, 0,13, 9, 0}}, // 3+3+2
    {299,.023f, .64f,{14, 0, 0, 0,19, 0, 0,17, 0, 0,12, 0, 0,22, 0, 0}}, // orbit
    {233,.028f, .45f,{ 6, 0,14, 9,12, 0, 8, 0,11, 9,14, 0, 6, 0,15, 0}}, // weave
    {734,.025f,1.82f,{ 6, 0, 0, 9, 0,15, 0, 0, 3, 0,12, 0,14, 0, 0, 0}}  // expansion
};

struct GrainSound {
    Voice keys[32]{};
    Surf left{740712},right{3357623};
    Osc tide,brine,arc,orbit,loop,counter,sand,kelp,sky,crystal,shimmer;
    Osc current,eddy,molecule,electron,spin,thread,weft,stars,halo,trace,harmonic;
    Hall hall;
    int timer=rate/3,world=-1;
    unsigned beat=0;
    float lane[7]{},reach=0,balance=0,fade=0;

    void play(int note,Timbre color,float gain,float pan,float sec,int delay=0){
        Voice* pick=keys;
        for(auto& k:keys)if(k.volume<pick->volume)pick=&k;
        if(pick->volume>.00079f)return;
        pick->start(pitch[note],gain,std::clamp(pan,-1.f,1.f),sec,delay,color);
    }
    void cue(const Trigger& hit){
        const float p=hit.pan;
        // A tap, two-hand stretch and fingertip contact share the first three
        // event numbers with arrivals. Only crossing a boundary plays a fanfare.
        if(!hit.arrival){
            if(hit.event==1)play(12,Shell,.065f,p,.21f);
            if(hit.event==2){
                play(9,Knot,.055f,-.55f,.37f);
                play(14,Knot,.048f,.55f,.37f,49);
            }
            if(hit.event==3){
                play(16,Bubble,.094f,p,.24f);
                play(19,Bubble,.042f,p,.19f,73);
            }
            return;
        }
        switch(hit.event){
        case 1: // Fall from the crest into the returning swell.
            play(14,Shell,.063f,p,.74f);
            play(12,Shell,.052f,p*.55f,.63f,178);
            play(6,Shell,.071f,0,1.31f,475);
            break;
        case 2:
            play(11,Quartz,.057f,p,.88f);
            play(19,Quartz,.036f,-.58f,1.03f,79);
            play(16,Quartz,.052f,.54f,1.18f,243);
            break;
        case 3:
            play(9,Bubble,.077f,p,.54f);
            play(13,Bubble,.060f,-.32f,.38f,134);
            play(16,Bubble,.055f,.51f,.27f,205);
            play(18,Bubble,.045f,.62f,.22f,267);
            break;
        case 4:
            play(6,Bond,.092f,p,.38f);
            play(11,Bond,.078f,-.63f,.19f,121);
            play(9,Bond,.076f,.63f,.21f,222);
            play(14,Bond,.056f,0,.22f,426);
            break;
        case 5:
            play(12,Ion,.066f,p,.71f);
            play(17,Ion,.044f,.68f,.46f,75);
            play(22,Ion,.032f,-.68f,.32f,216);
            break;
        case 6:
            play(8,Knot,.071f,p,.78f);
            play(14,Knot,.042f,.71f,.58f,113);
            play(11,Knot,.057f,-.71f,.63f,226);
            play(16,Knot,.036f,.24f,.92f,339);
            break;
        case 7:
            play(6,Star,.053f,p,1.48f);
            play(9,Star,.037f,-.59f,1.79f,213);
            play(15,Star,.032f,.54f,1.24f,418);
            play(21,Quartz,.025f,.15f,1.52f,781);
            break;
        }
    }
    void phrase(){
        const Score& s=scores[world];
        int index=beat%16,note=s.notes[index];
        float pan=.54f*sine(beat*0x9e3779b9u);
        if(note){
            // The answering bar puts the last point of light one octave up.
            if((beat&16) && index>=10 && note<=17)note+=5;
            play(note,Timbre(world),s.gain,pan,s.release);
            if(world==Quartz && index%4==0)play(note+5,Quartz,.013f,-pan,.79f,143);
            if(world==Star && index%8==0)play(note+8,Star,.015f,-pan,1.54f,307);
        }
        beat++;
        timer=s.intervalMs*(rate/1000);
    }

    void render(float* dst,int count){
        uint32_t pose=mail.pose.load(std::memory_order_relaxed);
        int stage=int(pose&15);
        float side=(int((pose>>4)&4095)-2048)/2047.f;
        float progress=(pose>>16)/65535.f;
        if(stage!=world){
            if(world<0)lane[stage]=1;else timer=rate*7/8;
            world=stage;beat=0;
        }
        Trigger e;
        for(int j=0;j<32 && mail.next(e);j++)cue(e);
        while(count-->0){
            if(--timer<=0)phrase();
            for(int i=0;i<7;i++)lane[i]+=(float(i==world)-lane[i])*.000132f;
            reach+=(progress-reach)*.00119f;
            balance+=(side-balance)*.00129f;
            float wave=tide.tick(.114f),sea=brine.tick(.173f),slow=arc.tick(.053f);
            float rot=orbit.tick(.68f),a=loop.tick(1.35f),b=counter.tick(2.025f);
            float foam=.5f+.34f*wave+.16f*sea;
            float breaker=.011f+lane[Shell]*(.029f+.093f*foam)+.033f*lane[Bubble];
            float under=.024f+lane[Shell]*(.09f+.14f*foam)+.152f*lane[Bubble];
            float air=.005f+.024f*foam*foam*lane[Shell]+.014f*lane[Ion];

            // Each bed keeps its own phase while muted. Reversing direction
            // halfway through a crossing cannot reset an oscillator.
            float low=(.016f+.004f*slow)*sand.tick(pitch[1]+.06f*wave);
            float shore=(.013f+.005f*sea)*kelp.tick(pitch[9]+.15f*wave);
            float cave=.014f*crystal.tick(pitch[6])+.009f*shimmer.tick(pitch[14]+.15f*slow);
            float water=.017f*current.tick(pitch[4]+.72f*sea)+.008f*eddy.tick(pitch[10]+1.4f*wave);
            float cell=(.016f+.006f*a)*molecule.tick(pitch[8]+.12f*b);
            float cloud=.012f*electron.tick(pitch[12]+2.1f*rot)
                       +.009f*spin.tick(pitch[12]+.53f-2.1f*rot);
            float strand=(.014f+.008f*a)*thread.tick(pitch[6]);
            float twist=(.013f+.007f*b)*weft.tick(pitch[9]);
            float galaxy=.016f*stars.tick(pitch[4]+.08f*sea)
                        +.011f*halo.tick(pitch[11]+.21f*slow)+.009f*sky.tick(pitch[15]-.16f*wave);
            float body=low+lane[Shell]*shore+lane[Quartz]*cave+lane[Bubble]*water
                      +lane[Bond]*cell+lane[Ion]*cloud+lane[Knot]*(strand+twist)+lane[Star]*galaxy;
            float width=.59f*lane[Ion]*rot*cloud+.43f*lane[Knot]*(strand-twist)
                       +.28f*lane[Star]*sea*galaxy+.28f*lane[Quartz]*cave*slow;
            // Stretch, touch or dwell raises the sustained note by a fifth.
            // The octave becomes audible only near the tip of the gesture.
            float f=pitch[11]+(pitch[14]-pitch[11])*reach+.78f*rot;
            float guide=reach*(.038f*trace.tick(f)+.017f*reach*harmonic.tick(2*f));
            float l=body-width+left.tick(breaker,under,air)+guide*(1-.82f*balance);
            float r=body+width+right.tick(breaker,under,air)+guide*(1+.82f*balance);
            for(auto& v:keys)v.mix(l,r);
            float depth=.14f*lane[Shell]+lane[Quartz]+.32f*lane[Bubble]+.46f*lane[Ion]
                       +.73f*lane[Knot]+lane[Star];
            hall.mix(l,r,depth);
            fade=std::min(1.f,fade+.000125f);
            auto limit=[&](float x){return x*fade/sqrtf(1.f+2.8f*x*x);};
            *dst++=limit(l);*dst++=limit(r);
        }
    }
};
}

void chime(int stage,int event,float pan,float progress){
    if(!std::isfinite(pan))pan=0;
    if(!std::isfinite(progress))progress=0;
    pan=std::clamp(pan,-1.f,1.f);
    auto side=uint32_t(2048.5f+2047.f*pan);
    auto level=uint32_t(.5f+65535.f*std::clamp(progress,0.f,1.f));
    stage=std::clamp(stage,0,6);
    bool changed=(mail.pose.load(std::memory_order_relaxed)&15u)!=uint32_t(stage);
    mail.pose.store(uint32_t(stage)|(side<<4)|(level<<16),std::memory_order_relaxed);
    if(event>0 && event<=7)mail.push({event,pan,changed || event>3});
}

#ifdef __ANDROID__
namespace {
GrainSound grainSound;
AAudioStream* stream=nullptr;
aaudio_data_callback_result_t fill(AAudioStream*,void*,void* dst,int32_t count){
    grainSound.render(static_cast<float*>(dst),count);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
}
void stopAudio(){
    if(!stream)return;
    AAudioStream_requestStop(stream);
    AAudioStream_close(stream);
    stream=nullptr;
}
void startAudio(){
    stopAudio();
    grainSound.fade=0;
    mail.tail.store(mail.head.load());
    AAudioStreamBuilder* b=nullptr;
    auto status=AAudio_createStreamBuilder(&b);
    if(status==AAUDIO_OK){
        AAudioStreamBuilder_setSampleRate(b,rate);
        AAudioStreamBuilder_setChannelCount(b,2);
        AAudioStreamBuilder_setFormat(b,AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setUsage(b,AAUDIO_USAGE_GAME);
        AAudioStreamBuilder_setPerformanceMode(b,AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
        AAudioStreamBuilder_setDataCallback(b,fill,nullptr);
        status=AAudioStreamBuilder_openStream(b,&stream);
        AAudioStreamBuilder_delete(b);
    }
    if(status==AAUDIO_OK)status=AAudioStream_requestStart(stream);
    __android_log_print(ANDROID_LOG_INFO,"OneGrain","Audio %s",AAudio_convertResultToText(status));
    if(status!=AAUDIO_OK)stopAudio();
}
#endif
