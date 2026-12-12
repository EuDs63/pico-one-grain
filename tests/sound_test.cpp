#include "../src/audio.cpp"
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
struct Readings {
    double left=0,right=0,stereo=0;
    float peak=0,slope=0,last[2]{};
    int count=0;
    void capture(const float* p,int n){
        for(int i=0;i<n;i++,p+=2){
            left+=p[0]*p[0];right+=p[1]*p[1];
            stereo+=(p[1]-p[0])*(p[1]-p[0]);
            for(int j=0;j<2;j++){
                assert(std::isfinite(p[j]));
                peak=std::max(peak,fabsf(p[j]));
                slope=std::max(slope,fabsf(p[j]-last[j]));
                last[j]=p[j];
            }
        }
        count+=n;
    }
    double rms()const{return sqrt((left+right)/(2*count));}
    void show(const char* title)const{
        std::printf("%s: %d frames, RMS %.5f, peak %.4f, max step %.4f\n",title,count,rms(),peak,slope);
    }
};
Readings observe(int stage,int event,float position,float progress,bool crossing=false){
    GrainSound engine;
    Readings result;
    float data[386];
    chime(crossing?(stage+6)%7:stage,0,0,0);
    for(int k=0;k<232;k++){
        if(k==53){
            chime(stage,event,position,progress);
            // A second frame arrives before audio picks up the strike.
            chime(stage,0,position,progress);
        }
        engine.render(data,193);
        if(k>=53)result.capture(data,193);
    }
    return result;
}
void wav(const char* path,const std::vector<int16_t>& data){
    auto* fp=std::fopen(path,"wb");assert(fp);
    auto put=[&](uint32_t word,int bytes=4){
        for(int i=0;i<bytes;i++)std::fputc((word>>(8*i))&255,fp);
    };
    std::fputs("RIFF",fp);put(36+2*data.size());std::fputs("WAVEfmt ",fp);
    put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
    std::fputs("data",fp);put(2*data.size());
    const auto written=std::fwrite(data.data(),sizeof(int16_t),data.size(),fp);
    const int status=std::fclose(fp);
    assert(written==data.size() && status==0);
}
void demo(const char* path){
    constexpr int span=6*rate,length=7*span;
    const float pan[]={-.22f,.32f,-.6f,.52f,0.f,0.f,-.43f};
    GrainSound engine;
    Readings meter;
    std::vector<int16_t> data;
    data.reserve(length*2);
    chime(1,0,0,0); // Return to the beach at the opening.
    for(int i=0;i<length;i+=240){
        int stage=i/span,t=i%span;
        int strike=t==0?stage+1:0;
        float hold=0,balance=pan[stage];
        // Visit each of the seven scales. Touch the plankton, stretch the atom
        // and look at the next-scale control as the two threads unwind.
        if(stage==2 && t>=3*rate && t<4*rate){
            float x=float(t-3*rate)/rate;
            if(t==3*rate)strike=3;
            balance=-.9f+1.8f*x;
            hold=.63f*sinf(x*circle*.5f);
        }
        if(stage==4 && t>=2*rate && t<=4*rate){
            if(t==2*rate)strike=2;
            hold=.46f*sinf(float(t-2*rate)/rate*circle*.25f);
        }
        if(stage==5)hold=std::clamp(1.f-(span-t)/(1.26f*rate),0.f,1.f);
        chime(stage,strike,balance,hold);
        float b[480];
        engine.render(b,240);meter.capture(b,240);
        for(int n=0;n<240;n++){
            float tail=std::clamp((length-i-n)/(1.15f*rate),0.f,1.f);
            for(int ch=0;ch<2;ch++)
                data.push_back(int16_t(std::lround(32767*b[n*2+ch]*tail)));
        }
    }
    meter.show("PASS grain");
    assert(meter.count==length && data.size()==length*2);
    assert(meter.rms()>.014 && meter.rms()<.10 && meter.stereo>10 && meter.peak<.48f);
    assert(meter.slope<.08f);
    wav(path,data);
    std::printf("PASS stereo PCM 48 kHz, %d s, %s\n",length/rate,path);
}

void checkBeds(){
    std::vector<float> samples[7];
    for(int k=0;k<7;k++){
        GrainSound sound;
        chime(k,0,0,0);
        auto& current=samples[k];
        current.resize(2*rate);
        sound.render(current.data(),rate);
        Readings ambient;
        ambient.capture(current.data(),rate);
        assert(ambient.rms()>.009 && ambient.rms()<.075);
        // The first quarter second contains only the background synthesis.
        // A different score on top of an identical bed must not pass this.
        for(int j=0;j<k;j++){
            double diff=0;
            for(int n=0;n<rate/2;n++){
                float d=current[n]-samples[j][n];
                diff+=d*d;
            }
            assert(sqrt(2*diff/rate)>.004);
        }
        // Both bars and the octave answer must keep all pitches in range.
        for(int n=0;n<32;n++){
            for(auto& voice:sound.keys)voice.volume=0;
            sound.phrase();
            for(auto& voice:sound.keys)if(voice.volume>0)
                assert(voice.hz>=pitch[1] && voice.hz<=pitch[25]);
        }
    }
    std::puts("PASS seven distinct ambient beds, both bars and octave answers");
}

void checkRouting(){
    // All these input updates can occur before the audio thread wakes.
    chime(1,0,0,0);
    for(int k=0;k<3;k++){
        chime(k,k+1,-.8f,0);
        chime(k,k+1,.8f,.5f);
        chime(k,0,0,0);
    }
    Trigger hit{};
    for(int k=0;k<3;k++){
        assert(mail.next(hit) && hit.event==k+1 && hit.arrival && hit.pan<-.79f);
        assert(mail.next(hit) && hit.event==k+1 && !hit.arrival && hit.pan>.79f);
    }
    assert(!mail.next(hit));
    std::puts("PASS separate arrival and interaction cues with matching event numbers");
}
}
int main(int argc,char** argv){
    checkRouting();
    checkBeds();
    for(int k=1;k<=7;k++){
        Readings base=observe(k-1,0,0,0,true);
        Readings cue=observe(k-1,k,0,0,true);
        assert(base.rms()>.009 && cue.rms()>base.rms()*1.16);
        assert(cue.slope<.06f && cue.peak<.36f);
    }
    auto l=observe(0,3,-1,0),r=observe(0,3,1,0);
    assert(l.left>2*l.right && r.right>2*r.left);
    auto a=observe(0,0,-1,1),b=observe(0,0,1,1);
    assert(a.left>a.right*1.8 && b.right>b.left*1.8);
    assert(b.rms()>observe(0,0,0,0).rms()*1.24);
    std::puts("PASS seven actions, hand direction, progress and pending event delivery");
    GrainSound sound;
    Readings stress;
    float p[512];
    for(int i=0;i<2024;i++){
        float pos=sinf(.31f*i);
        chime(i%10-1,i%19?0:1+i%7,pos*1.7f,1-pos);
        int n=1+(i*77)%256;
        sound.render(p,n);
        stress.capture(p,n);
    }
    stress.show("PASS stress");
    assert(stress.rms()>.018 && stress.peak<.62f && stress.slope<.13f);
    demo(argc>1?argv[1]:"build/grain-demo.wav");
}
