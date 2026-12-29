#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>
#include <atomic>
#include <cstdint>

namespace {
struct Spec {
    const char* id;
    const char* name;
    float lo, hi, step, initial;
    std::vector<juce::String> choices;
};

const std::vector<Spec> specs {
    {"wave1","Wave",0,4,1,0,{"Saw","Square","Triangle","Sine","Pulse"}},
    {"coarse1","Coarse", -24,24,1,0,{}}, {"fine1","Fine",-100,100,1,0,{}},
    {"pw1","Pulse width",5,95,1,50,{}}, {"fm","FM",0,100,1,0,{}},
    {"wave2","Wave",0,4,1,0,{"Saw","Square","Triangle","Sine","Pulse"}},
    {"coarse2","Coarse",-24,24,1,0,{}}, {"fine2","Fine",-100,100,1,0,{}},
    {"pw2","Pulse width",5,95,1,50,{}},
    {"mix","Mix",0,100,1,18,{}}, {"ring","Ring",0,100,1,0,{}},
    {"sync","Sync",0,1,1,0,{"Off","On"}},
    {"attack","Attack ms",0,2000,1,5,{}}, {"decay","Decay ms",10,4000,1,320,{}},
    {"hold","Hold ms",0,2000,1,0,{}}, {"sustain","Sustain",0,100,1,38,{}},
    {"release","Release ms",10,4000,1,140,{}},
    {"mode","Filter",0,6,1,0,{"LP12","LP24","HP","BP","Off","Notch","SVF18 Signature"}},
    {"cut","Cutoff Hz",30,12000,1,650,{}}, {"res","Resonance",0,100,1,72,{}},
    {"env","Filter env",-100,100,1,68,{}},
    {"lshape","LFO shape",0,2,1,0,{"Sine","Square","Triangle"}},
    {"target","LFO target",0,3,1,0,{"OSC","RES","CUT","PW"}},
    {"amount","LFO amount",0,100,1,0,{}}, {"speed","LFO Hz",0.1f,20,0.1f,3,{}},
    {"dist","Distortion",0,1,1,0,{"A","B"}}, {"drive","Drive",0,100,1,18,{}},
    {"threshold","Band",0,100,1,60,{}}, {"sub","Sub level",0,100,1,0,{}},
    {"subOct","Sub octave",0,2,1,1,{"Unison","-1 oct","-2 oct"}},
    {"volume","Volume",0,100,1,65,{}},
    {"osc1Level","Level",0,100,1,100,{}}, {"osc2Level","Level",0,100,1,100,{}},
    {"glideTime","Time ms",0,2000,1,120,{}},
    {"glideMode","Glide",0,2,1,0,{"Off","Legato","Always"}}
};
enum Index { W1,C1,F1,PW1,FM,W2,C2,F2,PW2,MIX,RING,SYNC,ATT,DEC,HOLD,SUS,REL,
    MODE,CUT,RES,ENV,LSH,TARGET,AMT,SPD,DIST,DRIVE,THR,SUB,SUBOCT,VOL,
    LV1,LV2,GLIDEMS,GLIDEMODE,COUNT };
juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout result;
    for (const auto& s : specs) {
        juce::ParameterID id {s.id,1};
        if (!s.choices.empty()) {
            juce::StringArray choices;
            for (const auto& c:s.choices) choices.add(c);
            result.add(std::make_unique<juce::AudioParameterChoice>(id,s.name,choices,(int)s.initial));
        } else {
            result.add(std::make_unique<juce::AudioParameterFloat>(id,s.name,
                juce::NormalisableRange<float>(s.lo,s.hi,s.step),s.initial));
        }
    }
    return result;
}
double blep(double t,double dt) {
    if(t<dt){ t/=dt; return t+t-t*t-1; }
    if(t>1-dt){ t=(t-1)/dt; return t*t+t+t+1; }
    return 0;
}
double wave(int shape,double t,double dt,double pw) {
    if(shape==3) return std::sin(juce::MathConstants<double>::twoPi*t);
    if(shape==2) return 1-4*std::abs(t-.5);
    if(shape==1 || shape==4) {
        double q=shape==1?.5:pw;
        return (t<q?1:-1)+blep(t,dt)-blep(std::fmod(t-q+1,1.0),dt);
    }
    return 2*t-1-blep(t,dt);
}
}


namespace {
struct RandomStep {
    int note=36, velocity=0;
    bool slide=false;
    int pack() const { return (note&127) | ((velocity&127)<<8) | (slide?65536:0); }
    static RandomStep unpack(int v) { return {v&127,(v>>8)&127,(v&65536)!=0}; }
};
constexpr int maxSteps=64;
using RandomPattern=std::array<RandomStep,maxSteps>;
constexpr double stepBeats=.25, gateFraction=.68;
int stepIndex(int64_t n,int length) { return (int)((n%length+length)%length); }
struct Scale {
    const char* name;
    std::array<int,12> notes;
    int count;
};
constexpr std::array<Scale,18> scales {{
    {"Ionian / Major",{0,2,4,5,7,9,11},7},
    {"Aeolian / Minor",{0,2,3,5,7,8,10},7},
    {"Dorian",{0,2,3,5,7,9,10},7},
    {"Phrygian",{0,1,3,5,7,8,10},7},
    {"Lydian",{0,2,4,6,7,9,11},7},
    {"Mixolydian",{0,2,4,5,7,9,10},7},
    {"Locrian",{0,1,3,5,6,8,10},7},
    {"Melodic Minor",{0,2,3,5,7,9,11},7},
    {"Harmonic Minor",{0,2,3,5,7,8,11},7},
    {"Super Locrian",{0,1,3,4,6,8,10},7},
    {"Hijaz 12-TET",{0,1,4,5,7,8,10},7},
    {"Double Harmonic",{0,1,4,5,7,8,11},7},
    {"Bayati approx.",{0,2,3,5,7,8,10},7},
    {"Minor Pentatonic",{0,3,5,7,10},5},
    {"Chromatic",{0,1,2,3,4,5,6,7,8,9,10,11},12},
    {"Major Pentatonic",{0,2,4,7,9},5},
    {"Minor Blues",{0,3,5,6,7,10},6},
    {"Major Blues",{0,2,3,4,7,9},6}
}};
const juce::StringArray roots {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
int scaleOffset(const Scale& s,int degree) {
    int octave=(int)std::floor((double)degree/s.count);
    int index=degree-octave*s.count;
    return octave*12+s.notes[(size_t)index];
}
int lengthForId(int id) { return id==1 ? 16 : id==2 ? 32 : 64; }
int idForLength(int n) { return n==16 ? 1 : n==32 ? 2 : 3; }
}

class BassProcessor final : public juce::AudioProcessor {
public:
    juce::AudioProcessorValueTreeState state {*this,nullptr,"Bassline",layout()};
    std::array<std::atomic<float>*,COUNT> raw {};
    BassProcessor() : AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)) {
        for(int i=0;i<COUNT;++i) raw[i]=state.getRawParameterValue(specs[(size_t)i].id);
        randomizePattern();
    }
    const juce::String getName() const override { return "Torbjorn Randombass64"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void prepareToPlay(double sampleRate,int) override { sr=sampleRate; reset(); }
    void releaseResources() override { reset(); }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainOutputChannelSet()==juce::AudioChannelSet::mono()
            || l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();
    }
    void reset() override {
        held.fill(false); order.fill(0); serial=0; note=-1;
        seqNote=-1; seqStep=INT64_MIN; seqSlide=false; wasPlaying=false; seqMuted=false; stepLight.store(-1);
        phase1=phase2=subPhase=lfo=env=rel=ic1=ic2=ic3=ic4=dlp=sv1=sv2=sv3=0;
        stage=0; age=0; freq=targetFreq=110; velocity=.8; hasPitch=false;
    }

    RandomPattern patternCopy() {
        const juce::SpinLock::ScopedLockType lock(patternLock);
        return pattern;
    }
    int getLength() const { return patternLength.load(std::memory_order_relaxed); }
    int getScale() const { return scaleIndex.load(std::memory_order_relaxed); }
    int getRoot() const { return rootIndex.load(std::memory_order_relaxed); }
    void setLength(int n) { if(n==16 || n==32 || n==64) patternLength.store(n,std::memory_order_relaxed); }
    void setScale(int n) { scaleIndex.store(juce::jlimit(0,(int)scales.size()-1,n),std::memory_order_relaxed); }
    void setRoot(int n) { rootIndex.store(juce::jlimit(0,11,n),std::memory_order_relaxed); }
    void randomizePattern() {
        const auto& scale=scales[(size_t)getScale()];
        int root=36+getRoot(), fifth=0;
        for(int j=0;j<scale.count;++j) if(scale.notes[(size_t)j]==7) fifth=j;
        RandomPattern next{};
        for(int i=0;i<maxSteps;++i) {
            auto& st=next[(size_t)i];
            int pos=i%16;
            if(pos==0) {
                int degree=i==0 ? 0 : (rng.nextDouble()<.65 ? 0 :
                    (rng.nextBool() ? -scale.count : fifth));
                st.note=juce::jlimit(0,127,root+scaleOffset(scale,degree));
                st.velocity=112+rng.nextInt(16);
            } else if(i>=16 && rng.nextDouble()<.55) {
                // Repeat a motif from the first bar, with fresh dynamics.
                st=next[(size_t)pos];
                if(st.velocity>0) st.velocity=juce::jlimit(1,127,st.velocity+rng.nextInt(13)-6);
            } else if(rng.nextDouble()>=.23) {
                int degree=rng.nextInt(scale.count*3)-scale.count;
                st.note=juce::jlimit(0,127,root+scaleOffset(scale,degree));
                st.velocity=rng.nextDouble()<.30 ? 110+rng.nextInt(18) : 62+rng.nextInt(43);
            }
            st.slide=i>0 && st.velocity>0 && next[(size_t)(i-1)].velocity>0 &&
                next[(size_t)(i-1)].note!=st.note && rng.nextDouble()<.28;
        }
        setPattern(next);
    }
    int currentStep() const { return stepLight.load(std::memory_order_relaxed); }
    bool writeMidi(const juce::File& file) {
        auto p=patternCopy();
        juce::MidiMessageSequence track;
        constexpr double ticks=960, stepTicks=ticks*stepBeats;
        int length=getLength();
        for(int i=0;i<length;++i) {
            auto st=p[(size_t)i];
            if(!st.velocity) continue;
            double begin=i*stepTicks;
            bool intoNext=i+1<length && p[(size_t)(i+1)].velocity>0 && p[(size_t)(i+1)].slide;
            double finish=intoNext ? (i+1)*stepTicks+ticks*.012 : begin+stepTicks*gateFraction;
            track.addEvent(juce::MidiMessage::noteOn(1,st.note,(juce::uint8)st.velocity).withTimeStamp(begin));
            track.addEvent(juce::MidiMessage::noteOff(1,st.note).withTimeStamp(finish));
        }
        track.addEvent(juce::MidiMessage::endOfTrack().withTimeStamp(length*stepTicks));
        juce::MidiFile midi;
        midi.setTicksPerQuarterNote((int)ticks);
        midi.addTrack(track);
        juce::FileOutputStream stream(file);
        if(!stream.openedOk()) return false;
        bool ok=midi.writeTo(stream,0);
        stream.flush();
        return ok && stream.getStatus().wasOk();
    }
    void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals noDenormals;
        buffer.clear();
        std::array<double,COUNT> p {};
        for(int i=0;i<COUNT;++i) p[i]=raw[i]->load();
        bool playing=false;
        double ppq=0,bpm=120;
        if(auto* head=getPlayHead()) if(auto pos=head->getPosition()) {
            if(auto tempo=pos->getBpm()) if(*tempo>0) bpm=*tempo;
            if(auto beat=pos->getPpqPosition()) { ppq=*beat; playing=pos->getIsPlaying(); }
        }
        if(revision.load(std::memory_order_acquire)!=seenRevision) {
            const juce::SpinLock::ScopedTryLockType lock(patternLock);
            if(lock.isLocked()) {
                audioPattern=pattern;
                seenRevision=revision.load(std::memory_order_relaxed);
                stopSeq(p);
            }
        }
        int length=getLength();
        if(length!=seenLength) {
            stopSeq(p); seenLength=length; stepLight.store(-1,std::memory_order_relaxed);
        }
        const double beatPerSample=bpm/(60*sr);
        bool jumped=wasPlaying && std::abs(ppq-expectedPpq)>std::max(.00001,beatPerSample*3);
        if(!playing || !wasPlaying || jumped) {
            stopSeq(p);
            seqMuted=false;
            if(!playing) stepLight.store(-1,std::memory_order_relaxed);
        }
        wasPlaying=playing;
        expectedPpq=ppq+buffer.getNumSamples()*beatPerSample;

        struct Event { int sample; int64_t step; bool off; };
        std::array<Event,256> events {};
        int count=0;
        if(playing && buffer.getNumSamples()>0 && beatPerSample>0) {
            int64_t first=(int64_t)std::floor(ppq/stepBeats)-1;
            int64_t last=(int64_t)std::floor(expectedPpq/stepBeats)+1;
            auto add=[&](double beat,int64_t step,bool off) {
                int sample=(int)std::ceil((beat-ppq)/beatPerSample-1e-7);
                if(sample>=0 && sample<buffer.getNumSamples() && count<(int)events.size())
                    events[(size_t)count++]={sample,step,off};
            };
            for(int64_t n=first;n<=last && n<first+256;++n) {
                add(n*stepBeats,n,false);
                const auto& st=audioPattern[(size_t)stepIndex(n,length)];
                const auto& next=audioPattern[(size_t)stepIndex(n+1,length)];
                if(st.velocity>0 && !(next.velocity>0 && next.slide))
                    add((n+gateFraction)*stepBeats,n,true);
            }
            std::sort(events.begin(),events.begin()+count,[](const Event& a,const Event& b) {
                return a.sample!=b.sample ? a.sample<b.sample : a.off>b.off;
            });
        }
        int cursor=0, eventIndex=0;
        auto renderUntil=[&](int end) {
            while(eventIndex<count && events[(size_t)eventIndex].sample<end) {
                auto ev=events[(size_t)eventIndex++];
                render(buffer,cursor,ev.sample,p); cursor=ev.sample;
                if(seqMuted) continue;
                if(ev.off) {
                    if(seqStep==ev.step) stopSeq(p);
                } else {
                    int idx=stepIndex(ev.step,length);
                    stepLight.store(idx,std::memory_order_relaxed);
                    const auto& st=audioPattern[(size_t)idx];
                    if(st.velocity==0) { stopSeq(p); continue; }
                    bool slide=st.slide && seqNote>=0;
                    if(!slide) stopSeq(p);
                    noteOn(st.note,st.velocity/127.0,slide,p);
                    seqNote=st.note; seqStep=ev.step;
                }
            }
            render(buffer,cursor,end,p); cursor=end;
        };
        for(const auto metadata:midi) {
            int at=juce::jlimit(0,buffer.getNumSamples(),metadata.samplePosition);
            renderUntil(at);
            auto m=metadata.getMessage();
            if(m.isNoteOn()) {
                // Incoming notes take over until transport stops or seeks.
                if(playing) { stopSeq(p); seqMuted=true; stepLight.store(-1,std::memory_order_relaxed); }
                seqSlide=false;
                noteOn(m.getNoteNumber(),m.getFloatVelocity(),false,p);
            } else if(m.isNoteOff()) {
                if(!playing || seqMuted) noteOff(m.getNoteNumber(),p);
            } else if(m.isAllNotesOff() || m.isAllSoundOff()) {
                held.fill(false); note=-1; stage=4; rel=env; age=0;
                seqNote=-1; seqStep=INT64_MIN; seqSlide=false;
                if(playing) seqMuted=true;
            }
        }
        renderUntil(buffer.getNumSamples());
    }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation(juce::MemoryBlock& dest) override {
        auto tree=state.copyState();
        juce::ValueTree seq("RandomPattern");
        auto p=patternCopy();
        seq.setProperty("length",getLength(),nullptr);
        seq.setProperty("scale",getScale(),nullptr);
        seq.setProperty("root",getRoot(),nullptr);
        for(int i=0;i<maxSteps;++i) seq.setProperty(juce::Identifier("s"+juce::String(i)),p[(size_t)i].pack(),nullptr);
        tree.addChild(seq,-1,nullptr);
        if(auto xml=tree.createXml()) copyXmlToBinary(*xml,dest);
    }
    void setStateInformation(const void* data,int size) override {
        if(auto xml=getXmlFromBinary(data,size)) {
            if(!xml->hasTagName(state.state.getType())) return;
            auto tree=juce::ValueTree::fromXml(*xml);
            auto seq=tree.getChildWithName("RandomPattern");
            if(seq.isValid()) {
                RandomPattern p=patternCopy();
                for(int i=0;i<maxSteps;++i) {
                    juce::Identifier key("s"+juce::String(i));
                    if(seq.hasProperty(key)) p[(size_t)i]=RandomStep::unpack((int)seq.getProperty(key));
                }
                setLength((int)seq.getProperty("length",16));
                setScale((int)seq.getProperty("scale",1));
                setRoot((int)seq.getProperty("root",0));
                setPattern(p);
                tree.removeChild(seq,nullptr);
            }
            state.replaceState(tree);
        }
    }
private:
    juce::SpinLock patternLock;
    RandomPattern pattern{},audioPattern{};
    juce::Random rng;
    std::atomic<unsigned> revision{0};
    std::atomic<int> patternLength{64}, scaleIndex{1}, rootIndex{0};
    int seenLength=64;
    unsigned seenRevision=0;
    std::atomic<int> stepLight{-1};
    bool wasPlaying=false,seqMuted=false,seqSlide=false;
    int seqNote=-1;
    int64_t seqStep=INT64_MIN;
    double expectedPpq=0;
    void setPattern(const RandomPattern& next) {
        const juce::SpinLock::ScopedLockType lock(patternLock);
        pattern=next;
        revision.fetch_add(1,std::memory_order_release);
    }
    void noteOn(int n,double vel,bool slide,const std::array<double,COUNT>& p) {
        bool legato=note>=0;
        if(slide && legato) held[note]=false;
        note=n; held[n]=true; order[n]=++serial;
        velocity=vel; targetFreq=440*std::pow(2.0,(n-69)/12.0);
        seqSlide=slide && legato;
        if(!seqSlide && (!hasPitch || p[GLIDEMS]<=0 || p[GLIDEMODE]==0 || (p[GLIDEMODE]==1 && !legato)))
            freq=targetFreq;
        hasPitch=true;
        if(!seqSlide && !(p[GLIDEMODE]==1 && legato)) { phase1=phase2=subPhase=0; stage=1; age=0; }
    }
    void noteOff(int n,const std::array<double,COUNT>& p) {
        held[n]=false;
        if(n!=note) return;
        note=-1; int best=0;
        for(int j=0;j<128;++j) if(held[j]&&order[j]>best) {best=order[j];note=j;}
        if(note>=0) {
            targetFreq=440*std::pow(2.0,(note-69)/12.0);
            if(p[GLIDEMODE]==0 || p[GLIDEMS]<=0) freq=targetFreq;
        } else { stage=5; age=0; }
        seqSlide=false;
    }
    void stopSeq(const std::array<double,COUNT>& p) {
        if(seqNote>=0) noteOff(seqNote,p);
        seqNote=-1; seqStep=INT64_MIN;
    }
    double sr=44100,phase1=0,phase2=0,subPhase=0,lfo=0,env=0,rel=0;
    double ic1=0,ic2=0,ic3=0,ic4=0,dlp=0,sv1=0,sv2=0,sv3=0;
    double freq=110,targetFreq=110,velocity=.8;
    bool hasPitch=false;
    int stage=0,age=0,note=-1,serial=0;
    std::array<bool,128> held {};
    std::array<int,128> order {};
    void render(juce::AudioBuffer<float>& b,int from,int to,const std::array<double,COUNT>& p) {
        using juce::MathConstants;
        const double pi=MathConstants<double>::pi, two=2*pi;
        const double ratio1=std::pow(2.0,(p[C1]+p[F1]/100)/12);
        const double ratio2=std::pow(2.0,(p[C2]+p[F2]/100)/12);
        const double subRatio=std::pow(2.0,-p[SUBOCT]);
        const double glide=seqSlide ? 1-std::exp(-4.605170186/(90*sr/1000)) :
            (p[GLIDEMODE]>0 && p[GLIDEMS]>0)
            ? 1-std::exp(-4.605170186/(p[GLIDEMS]*sr/1000)) : 1;
        for(int i=from;i<to;++i) {
            freq+=(targetFreq-freq)*glide;
            const double f1=freq*ratio1, f2=freq*ratio2, sf=freq*subRatio;
            if(stage==1) {
                env+=1/std::max(1.0,p[ATT]*sr/1000);
                if(env>=1){env=1;stage=2;age=0;}
            } else if(stage==2) {
                env-=(1-p[SUS]/100)/std::max(1.0,p[DEC]*sr/1000);
                if(env<=p[SUS]/100){env=p[SUS]/100;stage=3;}
            } else if(stage==5) {
                if(age>=p[HOLD]*sr/1000){stage=4;rel=env;}
            } else if(stage==4) {
                env-=rel/std::max(1.0,p[REL]*sr/1000);
                if(env<=0){env=0;stage=0;}
            }
            ++age;
            double l=p[LSH]==1?(lfo<.5?1:-1):p[LSH]==2?1-4*std::abs(lfo-.5):std::sin(two*lfo);
            lfo=std::fmod(lfo+p[SPD]/sr,1.0);
            double dt=juce::jlimit(.000001,.45,f1/sr*(1+p[FM]/100*2*std::sin(two*phase2)));
            double dt2=std::min(.45,f2/sr);
            double pw=juce::jlimit(.05,.95,p[PW1]/100+(p[TARGET]==3?l*p[AMT]/200:0));
            double a=wave((int)p[W1],phase1,dt,pw)*p[LV1]/100;
            double c=wave((int)p[W2],phase2,dt2,p[PW2]/100)*p[LV2]/100;
            phase1=std::fmod(phase1+dt,1.0);phase2+=dt2;
            if(phase2>=1){phase2=std::fmod(phase2,1.0);if(p[SYNC]>0)phase1=0;}
            double x=a*(1-p[MIX]/100)+c*p[MIX]/100;
            x=x*(1-p[RING]/100)+a*c*p[RING]/100;
            if(p[TARGET]==0)x*=1-p[AMT]/200+l*p[AMT]/200;
            double cut=p[CUT]*std::pow(2.0,p[ENV]/100*env*5+(p[TARGET]==2?l*p[AMT]/100*4:0));
            cut=juce::jlimit(20.0,sr*.42,cut);
            double k=juce::jlimit(.055,2.0,2-1.93*p[RES]/100-(p[TARGET]==1?l*p[AMT]/100:0));
            double g=std::tan(pi*cut/sr),a1=1/(1+g*(g+k)),a2=g*a1,a3=g*a2;
            double v3=x-ic2,v1=a1*ic1+a2*v3,v2=ic2+a2*ic1+a3*v3;
            ic1=2*v1-ic1;ic2=2*v2-ic2;
            double v5=a1*ic3+a2*(v2-ic4),v6=ic4+a2*ic3+a3*(v2-ic4);
            ic3=2*v5-ic3;ic4=2*v6-ic4;
            double hi=x-k*v1-v2;
            double y=p[MODE]==1?v6:p[MODE]==2?hi:p[MODE]==3?v1:p[MODE]==4?x:p[MODE]==5?hi+v2:v2;
            // Three trapezoidal integrator states with global resonance feedback.
            // Solve the feedback loop before updating the integrator states.
            double G=g/(1+g);
            double feedback=juce::jlimit(0.0,7.8,7.8*p[RES]/100
                +(p[TARGET]==1?l*p[AMT]/100*3.9:0));
            double memory=G*G*(1-G)*sv1+G*(1-G)*sv2+(1-G)*sv3;
            double predicted=(G*G*G*x+memory)/(1+feedback*G*G*G);
            double input=x-feedback*predicted;
            double d1=(input-sv1)*G, s1=d1+sv1; sv1=s1+d1;
            double d2=(s1-sv2)*G, s2=d2+sv2; sv2=s2+d2;
            double d3=(s2-sv3)*G, s3=d3+sv3; sv3=s3+d3;
            if(p[MODE]==6) y=s3;
            if(p[DRIVE]>0) {
                double drive=p[DRIVE]/100*12,fc=60*std::pow(2.0,p[THR]/100*8);
                dlp+=(1-std::exp(-two*std::min(fc,sr*.4)/sr))*(y-dlp);
                double z=dlp*(1+drive);
                double shaped=p[DIST]>0?juce::jlimit(-1.0,1.0,z):std::tanh(z);
                y=y-dlp+shaped/std::sqrt(1+drive);
            }
            double sub=std::sin(two*subPhase);subPhase=std::fmod(subPhase+std::min(.45,sf/sr),1.0);
            double sl=p[SUB]/100;
            double out=(y*(1-.5*sl)+sub*sl)*env*p[VOL]/100*velocity*.65;
            if(std::abs(out)>.9)out=std::copysign(.9+.1*std::tanh((std::abs(out)-.9)/.1),out);
            for(int ch=0;ch<b.getNumChannels();++ch)b.setSample(ch,i,(float)out);
        }
    }
};


class RandomDrag final : public juce::Component, public juce::SettableTooltipClient {
    BassProcessor& processor;
    bool dragging=false;
public:
    explicit RandomDrag(BassProcessor& p):processor(p) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Click for a new pattern. Drag to export the current MIDI.");
    }
    void paint(juce::Graphics& g) override {
        auto r=getLocalBounds().toFloat().reduced(1);
        g.setColour(juce::Colour(0xff314d3a)); g.fillRoundedRectangle(r,7);
        g.setColour(juce::Colour(0xff91e7a0)); g.drawRoundedRectangle(r,7,1.5f);
        g.setFont(juce::Font(17.0f,juce::Font::bold));
        g.drawText("RANDOM",getLocalBounds().removeFromTop(getHeight()*2/3),juce::Justification::centred);
        g.setFont(juce::Font(11.0f));
        g.drawText("CLICK / DRAG MIDI",getLocalBounds().removeFromBottom(getHeight()/3),juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent&) override { dragging=false; }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(dragging || e.getDistanceFromDragStart()<7) return;
        dragging=true;
        auto file=juce::File::createTempFile(".mid");
        if(!processor.writeMidi(file)) { file.deleteFile(); return; }
        juce::StringArray files; files.add(file.getFullPathName());
        bool started=juce::DragAndDropContainer::performExternalDragDropOfFiles(
            files,false,this,[file] { file.deleteFile(); });
        if(!started) file.deleteFile();
    }
    void mouseUp(const juce::MouseEvent&) override {
        if(!dragging) { processor.randomizePattern(); if(auto* p=getParentComponent()) p->repaint(); }
    }
};

class BassEditor final : public juce::AudioProcessorEditor, private juce::Timer {
    BassProcessor& processor;
    RandomDrag randomDrag;
    juce::ComboBox lengthBox, scaleBox, rootBox;
    using SliderAttach=juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttach=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Control {
        juce::Label label;
        juce::Slider slider;
        juce::ComboBox combo;
        std::unique_ptr<SliderAttach> sliderLink;
        std::unique_ptr<ComboAttach> comboLink;
    };
    std::vector<std::unique_ptr<Control>> controls;
    std::array<juce::Rectangle<int>,9> panels;
    const std::array<juce::String,9> titles {"OSC 1","OSC 2","OSC 1 + 2","ENVELOPE",
        "FILTER","LFO","DISTORTION","OUTPUT / SUB","PORTAMENTO / GLIDE"};
    const std::array<std::vector<int>,9> groups {{
        {W1,C1,F1,PW1,FM,LV1},{W2,C2,F2,PW2,LV2},{MIX,RING,SYNC},
        {ATT,DEC,HOLD,SUS,REL},{MODE,CUT,RES,ENV},{LSH,TARGET,AMT,SPD},
        {DIST,DRIVE,THR},{SUB,SUBOCT,VOL},{GLIDEMODE,GLIDEMS}
    }};
public:
    explicit BassEditor(BassProcessor& p) : AudioProcessorEditor(p), processor(p), randomDrag(p) {
        addAndMakeVisible(randomDrag);
        lengthBox.addItem("16 steps",1); lengthBox.addItem("32 steps",2); lengthBox.addItem("64 steps",3);
        for(int i=0;i<(int)scales.size();++i) scaleBox.addItem(scales[(size_t)i].name,i+1);
        for(int i=0;i<12;++i) rootBox.addItem(roots[i],i+1);
        lengthBox.setSelectedId(idForLength(p.getLength()),juce::dontSendNotification);
        scaleBox.setSelectedId(p.getScale()+1,juce::dontSendNotification);
        rootBox.setSelectedId(p.getRoot()+1,juce::dontSendNotification);
        lengthBox.onChange=[this] { if(lengthBox.getSelectedId()>0) processor.setLength(lengthForId(lengthBox.getSelectedId())); };
        scaleBox.onChange=[this] { if(scaleBox.getSelectedId()>0) processor.setScale(scaleBox.getSelectedId()-1); };
        rootBox.onChange=[this] { if(rootBox.getSelectedId()>0) processor.setRoot(rootBox.getSelectedId()-1); };
        addAndMakeVisible(lengthBox); addAndMakeVisible(scaleBox); addAndMakeVisible(rootBox);
        for(int i=0;i<COUNT;++i) {
            auto c=std::make_unique<Control>();
            const auto& s=specs[(size_t)i];
            c->label.setText(s.name,juce::dontSendNotification);
            c->label.setJustificationType(juce::Justification::centred);
            c->label.setColour(juce::Label::textColourId,juce::Colour(0xffe2e7e4));
            c->label.setFont(juce::Font(12.0f));
            addAndMakeVisible(c->label);
            if(s.choices.empty()) {
                c->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
                c->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,54,15);
                c->slider.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xffa9c2ad));
                c->slider.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffe0e5e2));
                c->slider.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(0xff333b40));
                addAndMakeVisible(c->slider);
                c->sliderLink=std::make_unique<SliderAttach>(p.state,s.id,c->slider);
            } else {
                for(int j=0;j<(int)s.choices.size();++j) c->combo.addItem(s.choices[(size_t)j],j+1);
                addAndMakeVisible(c->combo);
                c->comboLink=std::make_unique<ComboAttach>(p.state,s.id,c->combo);
            }
            controls.push_back(std::move(c));
        }
        setResizable(true,true);
        setResizeLimits(700,920,1300,1250);
        setSize(880,1000);
        startTimerHz(20);
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff252b2e));
        g.setColour(juce::Colour(0xffe0e5e2));
        g.setFont(juce::Font(22.0f,juce::Font::bold));
        g.drawText(juce::String::fromUTF8("Torbjorn Randombass64"),
            16,4,getWidth()-32,32,juce::Justification::centredLeft);

        auto pattern=processor.patternCopy();
        int length=processor.getLength(), active=processor.currentStep(), left=16, width=getWidth()-32;
        g.setColour(juce::Colour(0xffb5d4bc));
        g.setFont(juce::Font(12.0f,juce::Font::bold));
        g.drawText("LENGTH",164,43,91,17,juce::Justification::centredLeft);
        g.drawText("SCALE",264,43,154,17,juce::Justification::centredLeft);
        g.drawText("ROOT",426,43,74,17,juce::Justification::centredLeft);
        g.setFont(juce::Font(11.0f));
        g.drawFittedText("Set scale and root, then click RANDOM. Drag for MIDI.",
                         512,48,getWidth()-524,58,juce::Justification::centredLeft,3);
        for(int i=0;i<length;++i) {
            int x=left+i*width/length, next=left+(i+1)*width/length;
            const auto& st=pattern[(size_t)i];
            g.setColour(juce::Colour(active==i ? 0xffffd475 : st.velocity==0 ? 0xff303a33 :
                st.slide ? 0xff7ba9c2 : st.velocity>=110 ? 0xff8be88d : 0xff537c5c));
            float gap=(i%16==0 ? 3.0f : 1.0f);
            g.fillRoundedRectangle((float)x+gap,122.0f,(float)(next-x)-gap-1,15,2);
        }
        g.setColour(juce::Colour(0xffdbe7dc));
        for(int bar=0;bar<length/16;++bar) {
            int x=left+bar*16*width/length;
            g.drawText("BAR "+juce::String(bar+1),x+3,139,90,17,juce::Justification::centredLeft);
        }
        for(size_t i=0;i<panels.size();++i) {
            auto r=panels[i].toFloat();
            g.setColour(juce::Colour(0xff4c575c));g.fillRoundedRectangle(r,9);
            g.saveState();g.reduceClipRegion(panels[i].reduced(3));
            g.setColour(juce::Colour(0x225f6b70));
            for(int y=panels[i].getY()+3;y<panels[i].getBottom()-3;y+=3)
                g.drawHorizontalLine(y,r.getX()+3,r.getRight()-3);
            g.restoreState();
            g.setColour(juce::Colour(0xff22292c));g.drawRoundedRectangle(r,9,2);
            g.setColour(juce::Colour(0xffa5afb1));g.drawRoundedRectangle(r.reduced(2),7,1);
            g.setColour(juce::Colour(0xffe0e5e2));g.setFont(juce::Font(13.0f,juce::Font::bold));
            g.drawText(titles[i],panels[i].getX()+10,panels[i].getY()+4,
                panels[i].getWidth()-20,20,juce::Justification::centredLeft);
        }
    }
    void resized() override {
        auto area=getLocalBounds().reduced(10);
        area.removeFromTop(170);
        randomDrag.setBounds(16,48,136,62);
        lengthBox.setBounds(164,63,91,27);
        scaleBox.setBounds(264,63,154,27);
        rootBox.setBounds(426,63,74,27);
        int gap=6, row=(area.getHeight()-gap*6)/7;
        int right=juce::jmax(125,area.getWidth()/5);
        auto line=[&](int n){return juce::Rectangle<int>(area.getX(),area.getY()+n*(row+gap),area.getWidth(),row);};
        panels[0]=line(0);panels[0].setWidth(area.getWidth()-right-gap);
        panels[1]=line(1);panels[1].setWidth(area.getWidth()-right-gap);
        panels[2]=line(0);panels[2].setLeft(panels[0].getRight()+gap);panels[2].setHeight(row*2+gap);
        panels[3]=line(2);panels[4]=line(3);panels[5]=line(4);
        panels[6]=line(5);panels[6].setWidth(area.getWidth()*2/5);
        panels[7]=line(5);panels[7].setLeft(panels[6].getRight()+gap);
        panels[8]=line(6);
        for(size_t p=0;p<panels.size();++p) {
            auto inner=panels[p].reduced(8);inner.removeFromTop(20);
            const auto& group=groups[p];
            int n=(int)group.size();
            if(p==2) {
                int h=inner.getHeight()/n;
                for(int j:group) place(*controls[(size_t)j],inner.removeFromTop(h));
            } else {
                int w=inner.getWidth()/n;
                if(p==8) w=juce::jmin(w,150);
                for(int j:group) place(*controls[(size_t)j],inner.removeFromLeft(w));
            }
        }
    }
private:
    void timerCallback() override {
        lengthBox.setSelectedId(idForLength(processor.getLength()),juce::dontSendNotification);
        scaleBox.setSelectedId(processor.getScale()+1,juce::dontSendNotification);
        rootBox.setSelectedId(processor.getRoot()+1,juce::dontSendNotification);
        repaint(0,40,getWidth(),130);
    }
    static void place(Control& c,juce::Rectangle<int> r) {
        r=r.reduced(2);
        c.label.setBounds(r.removeFromTop(17));
        if(c.comboLink) {
            c.combo.setBounds(r.withHeight(24).withY(r.getCentreY()-12));
        } else c.slider.setBounds(r);
    }
};
juce::AudioProcessorEditor* BassProcessor::createEditor() { return new BassEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassProcessor(); }






