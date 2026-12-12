#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace vortex::rhythm
{
using Stereo = std::array<float, 2>;
using Values = std::array<float, 7>;
inline constexpr std::array<const char*,12> rateNames {{"1/1","1/2","1/4","1/4T","1/8","1/8T","1/16","1/16T","1/32","1/32T","1/64","1/128"}};
inline constexpr std::array<double,12> rateBeats {{4.0,2.0,1.0,2.0/3.0,.5,1.0/3.0,.25,1.0/6.0,.125,1.0/12.0,.0625,.03125}};
inline constexpr int rateCount(bool pumper) noexcept {return static_cast<int>(rateNames.size())-(pumper?0:1);}
inline const char* rateName(int index,bool pumper) noexcept {return rateNames[static_cast<std::size_t>(index+(pumper?0:1))];}
inline int rateIndex(float v,bool pumper=false) noexcept { return std::clamp(static_cast<int>(std::lround(v)),0,rateCount(pumper)-1); }
inline double beats(float v,bool pumper=false) noexcept { return rateBeats[static_cast<std::size_t>(rateIndex(v,pumper)+(pumper?0:1))]; }
struct Envelope { float attack, hold, release, depth, shape; };
inline Envelope envelope(const Values& v) noexcept
{
    const float a=std::clamp(v[2]*.01f,0.0f,1.0f),h=std::clamp(v[3]*.01f,0.0f,1.0f),r=std::clamp(v[4]*.01f,0.0f,1.0f);
    const float scale=1.0f/(std::max)(1.0f,a+h+r);
    return {a*scale,h*scale,r*scale,std::clamp(v[1]*.01f,0.0f,1.0f),std::clamp(v[5]*.01f,-1.0f,1.0f)};
}
inline float curve(float t, float shape) noexcept
{
    t=std::clamp(t,0.0f,1.0f);
    // Blend continuous polynomial curves; no audio-rate transcendental calls.
    if(shape>=0.0f) return t+shape*(t*t*t*t-t);
    const float u=1.0f-t;
    return t+(-shape)*(1.0f-u*u*u*u-t);
}
inline float envelopeGain(const Envelope& e,float phase) noexcept
{
    const float p=std::clamp(phase,0.0f,1.0f);
    if(p<e.attack && e.attack>0.0f) return 1.0f-e.depth*p/e.attack;
    if(p<e.attack+e.hold) return 1.0f-e.depth;
    if(p<e.attack+e.hold+e.release && e.release>0.0f)
        return 1.0f-e.depth*(1.0f-curve((p-e.attack-e.hold)/e.release,e.shape));
    return 1.0f;
}
inline float smoothStep(float x) noexcept { x=std::clamp(x,0.0f,1.0f); return x*x*(3.0f-2.0f*x); }
class Bank
{
public:
    void prepare(double sr)
    {
        sampleRate=(std::max)(8000.0,sr);
        // Longest half-note at the supported minimum of 10 BPM. Allocate only in prepare.
        capture.assign(static_cast<std::size_t>(sampleRate*12.0)+2,Stereo{});
        history.assign(capture.size(),Stereo{});
        minimumOnsetGap=static_cast<std::size_t>((std::max)(1.0,sampleRate*.001));
        // Round the existing 1.5 ms gain slew with a 2 ms causal averaging window.
        // Allocate only in prepare, never in the audio callback.
        pumpGainHistory.assign(static_cast<std::size_t>((std::max)(1.0,std::ceil(sampleRate*.002))),1.0f);
        pumpSlewStep=static_cast<float>(1.0/(sampleRate*.0015));
        pumpGainScale=1.0/static_cast<double>(pumpGainHistory.size());
        reset();
    }
    void reset() noexcept { resetStutter(); resetPumper(); clearHistory(); tempo=120.0; hostBeat=0.0; locked=false; }
    void resetStutter() noexcept { length=cursor=readStart=0; repeat=0; capturedRate=-1; capturedTempo=0.0; stutterPhase=0.0f; stutterAmount=0.0f; waitingForSignal=false; }
    void resetPumper() noexcept
    {
        freePhase=0.0; pumpPhase=0.0f; pumpGain=pumpSlewGain=1.0f;
        // The unwritten history is logically unity, so inactive-block resets
        // do not have to clear a buffer on the audio thread.
        pumpGainWrite=pumpGainCount=pumpGainStable=0;
        pumpGainSum=static_cast<double>(pumpGainHistory.size());
    }
    void clock(double bpm, double beat, bool hostLocked) noexcept
    { tempo=std::clamp(bpm,10.0,1000.0); hostBeat=beat; locked=hostLocked; }
    void advance() noexcept { if(locked) hostBeat+=tempo/(60.0*sampleRate); }
    // Keep the actual pre-Stutter wet input available even when Stutter is off.
    // Swap the two prepared buffers at a slice boundary; no audio-thread copy,
    // allocation or large clear. A frozen slice is never overwritten by history.
    void observeStutterInput(Stereo x) noexcept
    {
        if(history.empty()) return;
        if(isAudible(x))
        {
            // Track onsets after real gaps, ignoring ordinary zero crossings.
            // If a note has just begun after a whole silent slice, wait until
            // a complete slice from that onset is available before freezing.
            if(silentFrames>=minimumOnsetGap)
            { precedingSilence=silentFrames; onsetAge=0; }
            silentFrames=0;
        }
        else if(silentFrames<history.size()) ++silentFrames;
        if(onsetAge<history.size()) ++onsetAge;
        history[historyWrite]=x;
        if(++historyWrite==history.size()) historyWrite=0;
        if(historyCount<history.size()) ++historyCount;
    }
    Stereo stutter(Stereo x,const Values& v) noexcept
    {
        if(capture.empty()) return x;
        if(length==0)
        {
            const auto wanted=desiredLength(v);
            // Do not freeze an empty/silent slice. Once signal arrives, collect
            // a complete new slice instead of replaying the preceding silence.
            if(waitingForSignal)
            {
                if(!isAudible(x)) { stutterAmount=stutterPhase=0.0f; return x; }
                clearHistory();
                waitingForSignal=false;
            }
            if(historyCount>=wanted && silentFrames<wanted
               && (precedingSilence<wanted || onsetAge>=wanted))
                startPhrase(v,wanted);
            else
            {
                if(silentFrames>=wanted && !isAudible(x))
                {
                    waitingForSignal=true; clearHistory();
                    stutterAmount=stutterPhase=0.0f; return x;
                }
                // If the only available history is silent, start at this onset.
                if(silentFrames>=historyCount && isAudible(x)) clearHistory();
                observeStutterInput(x);
                const auto readyFrames=precedingSilence>=wanted?(std::min)(historyCount,onsetAge):historyCount;
                stutterPhase=std::clamp(static_cast<float>(readyFrames)/static_cast<float>(wanted),0.0f,1.0f);
                stutterAmount=0.0f;
                return x;
            }
        }
        // Record the live bus (never the repeat output) for the next phrase.
        observeStutterInput(x);
        const auto k=cursor;
        stutterPhase=static_cast<float>(static_cast<double>(k)/static_cast<double>(length));
        const float depth=std::clamp(v[1]*.01f,0.0f,1.0f), gate=std::clamp(v[3]*.01f,.05f,1.0f);
        const float reverse=std::clamp(v[4]*.01f,0.0f,1.0f);
        const double fadeSamples=(std::min)(static_cast<double>(length)*.25,
            (std::max)(1.0,sampleRate*.001*static_cast<double>(v[5])));
        const float fade=static_cast<float>(fadeSamples);
        const float edge=smoothStep(static_cast<float>(k)/fade)*smoothStep(static_cast<float>(length-1-k)/fade);
        const float gateEdge=smoothStep((static_cast<float>(length)*gate-static_cast<float>(k))/fade);
        auto forward=readStart+k, backward=readStart+length-1-k;
        if(forward>=capture.size()) forward-=capture.size();
        if(backward>=capture.size()) backward-=capture.size();
        for(std::size_t c=0;c<2;++c)
        {
            const float a=capture[forward][c], b=capture[backward][c];
            const float repeated=(a+reverse*(b-a))*gateEdge;
            const float mix=depth*edge;
            if(mix>=1.0f) x[c]=repeated;
            else x[c]+=mix*(repeated-x[c]);
        }
        stutterAmount=depth*edge*gateEdge;
        if(++cursor==length)
        {
            cursor=0;
            // Finish at least one repeat even if tempo/rate is automated.
            // The next phrase uses live history recorded during the repeats,
            // eliminating the former compulsory dry capture between phrases.
            const int repeats=std::clamp(static_cast<int>(std::lround(v[2])),0,64);
            if(rateIndex(v[0])!=capturedRate || std::abs(tempo-capturedTempo)>capturedTempo*.02
               || (repeats>0 && repeat>=repeats)) length=0;
            else repeat=(std::min)(repeat+1,65);
        }
        return x;
    }
    Stereo pumper(Stereo x,const Values& v) noexcept
    {
        const double period=beats(v[0],true);
        double phase=locked?hostBeat/period:freePhase;
        phase-=std::floor(phase);
        pumpPhase=static_cast<float>(phase);
        const float target=envelopeGain(envelope(v),pumpPhase);
        // The linear slew alone still starts/stops with a sharp change of slope.
        // Average its output over 2 ms to ease both edges, including zero attack,
        // zero release and host phase jumps. The editable envelope is unchanged.
        const float previous=pumpSlewGain;
        pumpSlewGain+=std::clamp(target-pumpSlewGain,-pumpSlewStep,pumpSlewStep);
        const auto window=pumpGainHistory.size();
        if(window!=0)
        {
            const float oldest=pumpGainCount<window?1.0f:pumpGainHistory[pumpGainWrite];
            pumpGainSum+=static_cast<double>(pumpSlewGain)-static_cast<double>(oldest);
            pumpGainHistory[pumpGainWrite]=pumpSlewGain;
            if(++pumpGainWrite==window) pumpGainWrite=0;
            if(pumpGainCount<window) ++pumpGainCount;
            if(pumpSlewGain!=previous) pumpGainStable=1;
            else if(pumpGainStable<window) ++pumpGainStable;
            // Exact stationary gain after one window; also removes accumulated
            // floating-point sum error during long holds at silence or unity.
            if(pumpGainStable==window)
            {
                pumpGainSum=static_cast<double>(pumpSlewGain)*static_cast<double>(window);
                pumpGain=pumpSlewGain;
            }
            else pumpGain=std::clamp(static_cast<float>(pumpGainSum*pumpGainScale),0.0f,1.0f);
        }
        else pumpGain=pumpSlewGain;
        for(auto& sample:x) sample*=pumpGain;
        freePhase=phase+tempo/(60.0*sampleRate*period);
        if(freePhase>=1.0) freePhase-=std::floor(freePhase);
        return x;
    }
    float stutterPosition() const noexcept { return stutterPhase; }
    float stutterActivity() const noexcept { return stutterAmount; }
    float pumperPosition() const noexcept { return pumpPhase; }
    float pumperGain() const noexcept { return pumpGain; }
private:
    static bool isAudible(Stereo x) noexcept
    { return std::abs(x[0])>1.0e-6f || std::abs(x[1])>1.0e-6f; }
    void clearHistory() noexcept
    { historyWrite=historyCount=precedingSilence=0; silentFrames=onsetAge=history.size(); }
    std::size_t desiredLength(const Values& v) const noexcept
    {
        return std::clamp(static_cast<std::size_t>(std::llround(sampleRate*60.0*beats(v[0])/tempo)),
            std::size_t{2},capture.size());
    }
    void startPhrase(const Values& v,std::size_t wanted) noexcept
    {
        length=wanted;
        readStart=historyWrite>=length?historyWrite-length:history.size()-(length-historyWrite);
        capture.swap(history);
        clearHistory();
        cursor=0; repeat=1; capturedRate=rateIndex(v[0]); capturedTempo=tempo;
    }
    std::vector<Stereo> capture,history;
    std::vector<float> pumpGainHistory;
    std::size_t pumpGainWrite=0,pumpGainCount=0,pumpGainStable=0;
    double pumpGainSum=0.0,pumpGainScale=1.0;
    float pumpSlewGain=1.0f,pumpSlewStep=static_cast<float>(1.0/(44100.0*.0015));
    std::size_t historyWrite=0,historyCount=0,silentFrames=0,readStart=0;
    std::size_t precedingSilence=0,onsetAge=0,minimumOnsetGap=44;
    bool waitingForSignal=false;
    double sampleRate=44100.0,tempo=120.0,hostBeat=0.0,freePhase=0.0;
    std::size_t length=0,cursor=0;
    int repeat=0,capturedRate=-1;
    double capturedTempo=0.0;
    bool locked=false;
    float stutterPhase=0.0f,stutterAmount=0.0f,pumpPhase=0.0f,pumpGain=1.0f;
};
}
