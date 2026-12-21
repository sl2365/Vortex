#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "VortexRhythm.h"

// Independent parallel modulation engines. No JUCE dependency or audio-thread allocation.
namespace vortex::expansion
{
constexpr int engineCount = 9, controlCount = 7, firstTarget = 47;
struct Control { const char* id; const char* name; const char* caption; const char* help; float lo, hi, initial, step; };
struct Engine { const char* name; const char* powerId; const char* powerName; std::array<Control, controlCount> controls; };
inline constexpr std::array<Engine, engineCount> engines {{
    { "Ensemble", "ensEnabled", "Ensemble On", {{
        { "ensRate", "Ensemble Rate", "RATE", "Ensemble modulation rate, 0.03-8 Hz. Higher rates increase pitch movement.", 0.03f, 8.0f, 0.45f, 0.01f },
        { "ensDepth", "Ensemble Depth", "DEPTH", "Pitch-modulating delay excursion, 0-20 ms. High settings create deep bends.", 0.0f, 20.0f, 3.0f, 0.01f },
        { "ensDelay", "Ensemble Delay", "DELAY", "Minimum base delay in milliseconds; depth and shimmer add delay headroom.", 10.0f, 35.0f, 18.0f, 0.1f },
        { "ensShimmer", "Ensemble Shimmer", "SHIM", "Independent random delay wander, up to 12 ms with faster drift at high settings.", 0.0f, 100.0f, 35.0f, 0.1f },
        { "ensVoices", "Ensemble Voices", "VOICES", "One to eight independent delay voices with different timing, pitch movement and stereo positions.", 1.0f, 8.0f, 6.0f, 1.0f },
        { "ensWidth", "Ensemble Width", "WIDTH", "Wet stereo separation from centred voices to wide, decorrelated timing and panning.", 0.0f, 100.0f, 80.0f, 0.1f },
        { "ensLevel", "Ensemble Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Rotary", "rotEnabled", "Rotary On", {{
        { "rotRate", "Rotary Rate", "RATE", "Treble rotor speed, 0.05-15 Hz. The bass rotor follows at a slower ratio.", 0.05f, 15.0f, 0.8f, 0.01f },
        { "rotDepth", "Rotary Depth", "DEPTH", "From stationary colour to deep Doppler, directional filtering and level modulation.", 0.0f, 100.0f, 75.0f, 0.1f },
        { "rotBalance", "Rotary Balance", "BAL", "Bass drum to treble horn balance, from bass only to treble only.", 0.0f, 100.0f, 50.0f, 0.1f },
        { "rotDistance", "Rotary Distance", "DIST", "Microphone distance: close gives strong directional level changes; far increases Doppler excursion and darkens the sound.", 0.0f, 100.0f, 40.0f, 0.1f },
        { "rotDrive", "Rotary Drive", "DRIVE", "Cabinet saturation, from clean to strongly overdriven.", 0.0f, 100.0f, 15.0f, 0.1f },
        { "rotAccel", "Rotary Acceleration", "ACCEL", "Time constant for rotor speed changes, 0.03-8 seconds; audible when Rate changes.", 0.03f, 8.0f, 1.2f, 0.01f },
        { "rotLevel", "Rotary Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Tremolo", "trmEnabled", "Tremolo On", {{
        { "trmRate", "Tremolo Rate", "RATE", "Amplitude modulation rate, 0.02-40 Hz; slow sweeps through rapid flutter.", 0.02f, 40.0f, 3.0f, 0.01f },
        { "trmDepth", "Tremolo Depth", "DEPTH", "Strong amplitude modulation from unity to full silence; applied after the other wet effects.", 0.0f, 100.0f, 80.0f, 0.1f },
        { "trmShape", "Tremolo Wave", "WAVE", "Modulation waveform: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Rnd Sq.", 0.0f, 7.0f, 0.0f, 1.0f },
        { "trmStereo", "Tremolo Stereo", "STEREO", "Left/right phase offset from 0 to 180 degrees.", 0.0f, 100.0f, 0.0f, 0.1f },
        { "trmHarmonic", "Tremolo Harmonic", "HARM", "Crossfade from full-band tremolo to opposing bass and treble modulation.", 0.0f, 100.0f, 0.0f, 0.1f },
        { "trmCurve", "Tremolo Curve", "CURVE", "Strong envelope curvature: short dips, symmetric movement or short peaks.", 0.0f, 100.0f, 50.0f, 0.1f },
        { "trmLevel", "Tremolo Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Auto Pan", "panEnabled", "Auto Pan On", {{
        { "panRate", "Auto Pan Rate", "RATE", "Stereo movement rate, 0.02-30 Hz, from slow movement to rapid chopping.", 0.02f, 30.0f, 0.75f, 0.01f },
        { "panDepth", "Auto Pan Depth", "DEPTH", "Pan excursion from stationary position to full left/right travel; applied after the other wet effects.", 0.0f, 100.0f, 100.0f, 0.1f },
        { "panShape", "Auto Pan Wave", "WAVE", "Modulation waveform: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Rnd Sq.", 0.0f, 7.0f, 0.0f, 1.0f },
        { "panPhase", "Auto Pan Phase", "PHASE", "Independent source phase offset, 0-180 degrees; opposing movement at maximum.", 0.0f, 100.0f, 0.0f, 0.1f },
        { "panCentre", "Auto Pan Centre", "CENTRE", "Move the centre from hard left to hard right.", -100.0f, 100.0f, 0.0f, 0.1f },
        { "panSpread", "Auto Pan Spread", "SPREAD", "Stereo-source separation around the moving pan position; zero joins both sources.", 0.0f, 100.0f, 25.0f, 0.1f },
        { "panLevel", "Auto Pan Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Vibrato", "vibEnabled", "Vibrato On", {{
        { "vibRate", "Vibrato Rate", "RATE", "Pitch modulation rate (Hz).", 0.05f, 12.0f, 4.5f, 0.01f },
        { "vibDepth", "Vibrato Depth", "DEPTH", "Delay excursion in milliseconds; rate also affects pitch deviation.", 0.0f, 5.0f, 1.0f, 0.01f },
        { "vibDelay", "Vibrato Delay", "DELAY", "Minimum nominal delay in milliseconds.", 6.0f, 25.0f, 10.0f, 0.1f },
        { "vibDrift", "Vibrato Drift", "DRIFT", "Slow independent drift in pitch movement.", 0.0f, 100.0f, 15.0f, 0.1f },
        { "vibStereo", "Vibrato Stereo", "STEREO", "Left/right modulation phase difference.", 0.0f, 100.0f, 20.0f, 0.1f },
        { "vibShape", "Vibrato Wave", "WAVE", "Modulation waveform: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Rnd Sq.", 0.0f, 7.0f, 0.0f, 1.0f },
        { "vibLevel", "Vibrato Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Dimension", "dimEnabled", "Dimension On", {{
        { "dimRate", "Dimension Rate", "RATE", "Complementary delay modulation, from slow movement to fast spatial sweeps (Hz).", 0.05f, 6.0f, 0.65f, 0.01f },
        { "dimDepth", "Dimension Depth", "DEPTH", "Delay excursion from static widening to deep moving stereo voices (ms).", 0.0f, 10.0f, 3.0f, 0.01f },
        { "dimDelay", "Dimension Delay", "DELAY", "Base spacing of four complementary delay voices (ms).", 5.0f, 35.0f, 15.0f, 0.1f },
        { "dimWidth", "Dimension Width", "WIDTH", "Delayed stereo field, from centred to exaggerated decorrelated width.", 0.0f, 100.0f, 75.0f, 0.1f },
        { "dimTone", "Dimension Tone", "TONE", "Colour the delayed voices from dark to bright.", 0.0f, 100.0f, 55.0f, 0.1f },
        { "dimCross", "Dimension Cross", "CROSS", "Cross-channel blend and complementary side-voice polarity.", 0.0f, 100.0f, 55.0f, 0.1f },
        { "dimLevel", "Dimension Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Ring Mod", "rngEnabled", "Ring Mod On", {{
        { "rngRate", "Ring Mod Rate", "RATE", "Carrier oscillator frequency (Hz).", 0.1f, 2000.0f, 120.0f, 0.1f },
        { "rngDepth", "Ring Mod Depth", "DEPTH", "Blend dry signal with ring modulation.", 0.0f, 100.0f, 100.0f, 0.1f },
        { "rngShape", "Ring Mod Wave", "WAVE", "Carrier waveform: Sine, Tri, Saw, Ramp, Exp, Inv Exp, Random or Rnd Sq.", 0.0f, 7.0f, 0.0f, 1.0f },
        { "rngStereo", "Ring Mod Stereo", "STEREO", "Carrier phase difference between channels.", 0.0f, 100.0f, 0.0f, 0.1f },
        { "rngBias", "Ring Mod Bias", "BIAS", "Add positive carrier offset for amplitude modulation.", 0.0f, 100.0f, 0.0f, 0.1f },
        { "rngTone", "Ring Mod Tone", "TONE", "Low-pass the resulting modulation sidebands.", 0.0f, 100.0f, 100.0f, 0.1f },
        { "rngLevel", "Ring Mod Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Stutter", "stuEnabled", "Stutter On", {{
        { "stuRate", "Stutter Rate", "RATE", "Slice length in host-tempo note divisions; uses recent input and updates at repeat boundaries.", 0.0f, 10.0f, 5.0f, 1.0f },
        { "stuDepth", "Stutter Depth", "DEPTH", "Blend the live wet input with repeated audio, from unchanged to fully repeated.", 0.0f, 100.0f, 100.0f, 0.1f },
        { "stuRepeats", "Stutter Repeats", "REPS", "Number of repeats before refreshing from live input (1-64); Freeze holds the captured slice indefinitely.", 0.0f, 64.0f, 3.0f, 1.0f },
        { "stuGate", "Stutter Gate", "GATE", "Audible length of each repeat, from short chops to a complete slice.", 5.0f, 100.0f, 100.0f, 0.1f },
        { "stuReverse", "Stutter Reverse", "REV", "Blend forward and reversed playback of the captured slice.", 0.0f, 100.0f, 0.0f, 0.1f },
        { "stuFade", "Stutter Fade", "FADE", "Boundary crossfade in milliseconds, limited to a quarter of the slice to prevent clicks.", 0.5f, 30.0f, 4.0f, 0.1f },
        { "stuLevel", "Stutter Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
    { "Pumper", "pumEnabled", "Pumper On", {{
        { "pumRate", "Pumper Rate", "RATE", "Envelope cycle length in host-tempo note divisions; follows the host beat grid when available.", 0.0f, 11.0f, 2.0f, 1.0f },
        { "pumDepth", "Pumper Depth", "DEPTH", "Duck the wet signal from no attenuation to full silence.", 0.0f, 100.0f, 100.0f, 0.1f },
        { "pumAttack", "Pumper Attack", "ATTACK", "Time to duck, as a percentage of the cycle. Drag the first envelope point to adjust.", 0.0f, 100.0f, 5.0f, 0.1f },
        { "pumHold", "Pumper Hold", "HOLD", "Time at maximum attenuation, as a percentage of the cycle.", 0.0f, 100.0f, 10.0f, 0.1f },
        { "pumRelease", "Pumper Release", "REL", "Recovery time, as a percentage of the cycle. Durations are scaled proportionally if their sum exceeds 100%.", 0.0f, 100.0f, 65.0f, 0.1f },
        { "pumShape", "Pumper Shape", "SHAPE", "Release curvature: negative recovers quickly, zero is linear, positive recovers slowly. Not an LFO waveform.", -100.0f, 100.0f, -40.0f, 0.1f },
        { "pumLevel", "Pumper Level", "LEVEL", "Independent wet level; 100% is unity.", 0.0f, 200.0f, 100.0f, 0.1f },
    }} },
}};
inline constexpr std::array<const char*, 8> waveNames {{ "Sine", "Tri", "Saw", "Ramp", "Exp", "Inv Exp", "Random", "Rnd Sq" }};
inline constexpr bool isWaveControl(int engine, int control) noexcept
{ return ((engine == 2 || engine == 3 || engine == 6) && control == 2) || (engine == 4 && control == 5); }
constexpr int targetChoice(int engine, int control) noexcept { return firstTarget + engine * (controlCount + 1) + control; }
using Stereo = std::array<float, 2>;
using Values = std::array<float, controlCount>;
inline constexpr bool isRhythmRate(int engine,int control) noexcept { return engine>=7 && control==0; }
inline constexpr std::array<int,4> wetInsertEngines {{2,3,7,8}};
inline constexpr int wetInsertIndex(int e) noexcept { return e==2?0:e==3?1:e==7?2:e==8?3:-1; }
constexpr bool isWetInsert(int engine) noexcept { return wetInsertIndex(engine)>=0; }
inline Stereo blendWetInsert(Stereo input, Stereo processed, float enabled, float level) noexcept
{
    for (size_t c=0; c<input.size(); ++c)
        input[c] += enabled * (processed[c] * level - input[c]);
    return input;
}
// Retain the normal sine exactly when tracking it, but do not snap a moving
// delay read head to sine when the smoothed WAVE parameter reaches zero.
inline float advanceModulationWave(float previous, float target, float shape,
                            float alpha, float sineStep, float delayScale) noexcept
{
    const float delta=target-previous;
    if(shape<0.0001f && std::abs(delta)<=sineStep) return target;
    float change=alpha*delta;
    if(delayScale>0.0f) {
        // Keep the divisor nonzero even when MSVC specialises this helper
        // for the Phaser call (which intentionally passes a zero delay scale).
        const float limit=.45f/std::max(delayScale,std::numeric_limits<float>::min());
        change=std::clamp(change,-limit,limit);
    }
    return previous+change;
}

struct Guide { std::array<float, 8> position {}; float low = 0, high = 1; int count = 0; };
class Bank
{
public:
    void prepare(double rate)
    {
        sr = std::max(8000.0, rate);
        for (auto& line : delay) line.assign(static_cast<size_t>(sr * .13) + 8, 0.0f);
        for (size_t i = 0; i < sine.size(); ++i) {
            sine[i] = static_cast<float>(std::sin(6.283185307179586 * static_cast<double>(i) / static_cast<double>(sine.size() - 1)));
            rounded[i]=std::tanh(3.0f*sine[i])/std::tanh(3.0f);
        }
        rhythmBank.prepare(sr);
        reset();
    }
    void reset() noexcept
    {
        for (auto& line : delay) std::fill(line.begin(), line.end(), 0.0f);
        write = 0; state = {}; guides = {}; rhythmBank.reset();
        for (size_t i=0;i<8;++i)
        {
            auto& s=state[0]; s.seed[i]=0x9e3779b9u ^ (0x85ebca6bu * static_cast<std::uint32_t>(i+1));
            s.randomA[i]=random(s.seed[i]); s.randomB[i]=random(s.seed[i]);
        }
    }
    void push(Stereo input) noexcept { if (!delay[0].empty()) for (int c=0;c<2;++c) delay[c][write]=input[c]; }
    void advance() noexcept { if (!delay[0].empty() && ++write == delay[0].size()) write=0; }
    void setRhythmClock(double bpm,double beat,bool locked) noexcept { rhythmBank.clock(bpm,beat,locked); }
    void advanceRhythmClock() noexcept { rhythmBank.advance(); }
    void observeStutterInput(Stereo x) noexcept { rhythmBank.observeStutterInput(x); }
    void resetRhythmEngine(int e) noexcept { if(e==7) rhythmBank.resetStutter(); if(e==8) rhythmBank.resetPumper(); }
    const Guide& guide(int e) const noexcept { return guides[static_cast<size_t>(e)]; }
    Stereo process(int e, Stereo x, const Values& v, bool mono) noexcept
    {
        auto& s=state[static_cast<size_t>(e)]; auto& g=guides[static_cast<size_t>(e)];
        const float depth=v[1]*.01f;
        Stereo y=x;
        switch(e)
        {
            case 0: // independent string-ensemble delay voices, stereo placement and random wander
            {
                const int voices=std::clamp(static_cast<int>(std::lround(v[4])),1,8);
                const float shimmer=v[3]*.01f, width=mono?0.0f:v[5]*.01f;
                const float excursion=v[1];
                // Reserve headroom for the independent drift and stereo offsets.
                const float wander=12.0f*shimmer;
                const float base=v[2]+excursion+wander+5.0f;
                constexpr std::array<float,8> offsets{0.0f, 4.2f, -3.6f, 7.4f, -6.5f, 10.1f, -9.0f, 13.2f};
                constexpr std::array<float,8> rates{1.0f,.87f,1.13f,.73f,1.31f,.61f,1.47f,.94f};
                constexpr std::array<float,8> pans{0.0f,-.9f,.9f,-.5f,.5f,-1.0f,1.0f,.24f};
                y={}; g.count=voices;
                if (!s.voiceInitialised) { for(int i=0;i<8;++i) s.voiceGain[i]=i<voices?1.0f:0.0f; s.voiceInitialised=true; }
                float sum=0.0f;
                for(int i=0;i<8;++i) { const float goal=i<voices?1.0f:0.0f; const float inc=1.0f/static_cast<float>(sr*.02); s.voiceGain[i]+=std::clamp(goal-s.voiceGain[i],-inc,inc);sum+=s.voiceGain[i];if(s.voiceGain[i]>0.0f)g.count=std::max(g.count,i+1); }
                // Hybrid coherent/energy normalization keeps multiple voices present without excessive gain.
                const float norm=1.0f/std::max(1.0f,.5f*(sum+std::sqrt(sum)));
                g.low=1.0f; g.high=0.0f;
                for(int i=0;i<g.count;++i)
                {
                    const auto k=static_cast<size_t>(i);
                    const float t=static_cast<float>(s.voiceDrift[k]);
                    const float smooth=t*t*(3.0f-2.0f*t);
                    const float drift=s.randomA[k]+smooth*(s.randomB[k]-s.randomA[k]);
                    const float voicePan=pans[k]*width;
                    float avg=0.0f;
                    for(int c=0;c<2;++c)
                    {
                        const float side=c==0?-1.0f:1.0f;
                        const double phase=s.voicePhase[k]+static_cast<double>(i)*.38196601125;
                        const double offset=side*width*(.19+.025*i);
                        const float slow=wave(phase+offset);
                        const float fast=wave(s.second+static_cast<double>(i)*.271+offset*1.7);
                        const float nominal=base+offsets[k]+side*width*(2.5f+static_cast<float>(i)*.35f);
                        const float ms=std::clamp(nominal+excursion*(.72f*slow+.28f*fast)+wander*drift,1.0f,127.0f);
                        g.low=std::min(g.low,std::clamp((nominal-excursion-wander)/130.0f,0.0f,1.0f));
                        g.high=std::max(g.high,std::clamp((nominal+excursion+wander)/130.0f,0.0f,1.0f));
                        const float gain=1.0f+side*voicePan*.85f;
                        y[c]+=tap(c,ms)*gain*s.voiceGain[k]*norm;
                        avg+=ms*.5f;

                    }
                    g.position[k]=avg/130.0f;
                    tick(s.voicePhase[k],v[0]*rates[k]);
                    const double previous=s.voiceDrift[k]; tick(s.voiceDrift[k],.15f+shimmer*(.7f+.41f*static_cast<float>(i)));
                    if(s.voiceDrift[k]<previous) {s.randomA[k]=s.randomB[k];s.randomB[k]=random(s.seed[k]);}
                }
                if (!mono) {
                    const float mid=.5f*(y[0]+y[1]);
                    y[0]=mid+width*(y[0]-mid); y[1]=mid+width*(y[1]-mid);
                }
                tick(s.second,3.7f+v[0]*.85f);
                break;
            }
            case 1: // independent bass and treble rotors, directional gain, Doppler and cabinet drive
            {
                const float balance=v[2]*.01f, distance=v[3]*.01f, drive=v[4]*.01f;
                const float slew=1.0f/static_cast<float>(sr*std::max(.03f,v[5]));
                if(s.speed<=0) {s.speed=v[0];s.bassSpeed=v[0]*.63f;}
                s.speed+=(v[0]-s.speed)*slew; s.bassSpeed+=(v[0]*.63f-s.bassSpeed)*slew*.65f;
                const float highPos=wave(s.phase), lowPos=wave(s.second);
                const float a=onePole(800.0f);
                const float lowDistance=.4f+distance*2.8f, highDistance=.9f+distance*4.8f;
                const float direction=1.0f-.35f*distance;
                for(int c=0;c<2;++c)
                {
                    const float side=(c==0||mono)?1.0f:-1.0f;
                    const float lowTap=tap(c,4.0f+depth*lowDistance*lowPos*side);
                    const float highTap=tap(c,7.0f+depth*highDistance*highPos*side);
                    s.low[c]+=a*(lowTap-s.low[c]); s.high[c]+=a*(highTap-s.high[c]);
                    const float horn=highTap-s.high[c];
                    const float lowGain=1.0f-depth*direction*(.5f-.5f*lowPos*side);
                    const float highGain=1.0f-depth*direction*(.5f-.5f*highPos*side);
                    // The horn becomes noticeably darker away from the microphone.
                    s.colour[c]+=onePole(700.0f+10000.0f*(1.0f-distance)*(.15f+.85f*(.5f+.5f*highPos*side)))*(horn-s.colour[c]);
                    const float directionalHorn=horn+depth*(s.colour[c]-horn)*(.25f+.75f*distance);
                    float out=2.0f*((1.0f-balance)*s.low[c]*lowGain+balance*directionalHorn*highGain);
                    if(drive>0.0f) {
                        const float pre=1.0f+15.0f*drive*drive;
                        const float z=out*pre;
                        const float saturated=z/(1.0f+std::abs(z))*(1.0f+.65f*pre)/pre;
                        out+=drive*(saturated-out);
                    }
                    y[c]=out;
                }
                g.count=2; g.low=.5f-.5f*depth; g.high=.5f+.5f*depth; g.position[0]=.5f+.5f*depth*lowPos; g.position[1]=.5f+.5f*depth*highPos;
                tick(s.phase,s.speed); tick(s.second,s.bassSpeed); break;
            }
            case 2: // deep full-band / harmonic tremolo with pronounced waveform and duty curvature
            {
                const float shape=v[2], stereo=v[3]*.005f, harmonic=v[4]*.01f, curve=v[5]*.01f;
                const float amount=depth*(2.0f-depth); // stronger middle of the knob, exact endpoints
                const float a=onePole(700.0f);
                g.count=mono?1:2; g.low=1.0f-amount; g.high=1.0f;
                for(int c=0;c<2;++c)
                {
                    const float mod=amplitudeWave(s,c,stereo,shape,mono,v[0]);
                    float w=.5f+.5f*std::clamp(mod*(1.0f+.6f*amount),-1.0f,1.0f);
                    const float inv=1.0f-w;
                    // Fourth-power curves dramatically change the duration of peaks and troughs.
                    if(curve<.5f) w+=(w*w*w*w-w)*(1.0f-2.0f*curve);
                    else w+=(1.0f-inv*inv*inv*inv-w)*(2.0f*curve-1.0f);
                    const float gain=1.0f-amount*w, opposite=1.0f-amount*(1.0f-w);
                    s.low[c]+=a*(x[c]-s.low[c]);
                    y[c]=gain*x[c]+harmonic*(opposite-gain)*s.low[c]; g.position[c]=gain;
                }
                tickMod(s,v[0]); break;
            }
            case 3: // full-field stereo panning, with distinctly controllable width and phase
            {
                const float shape=v[2], phase=v[3]*.005f, centre=v[4]*.01f, spread=v[5]*.01f;
                const float amount=depth*(2.0f-depth);
                const float p0=std::clamp(centre+amount*std::clamp(amplitudeWave(s,0,phase,shape,mono,v[0])*(1.0f+.5f*amount),-1.0f,1.0f),-1.0f,1.0f);
                const float p1=std::clamp(centre+amount*std::clamp(amplitudeWave(s,1,phase,shape,mono,v[0])*(1.0f+.5f*amount),-1.0f,1.0f),-1.0f,1.0f);
                const float pl=std::clamp(p0-spread*(1.0f-std::abs(p0)),-1.0f,1.0f);
                const float pr=std::clamp(p1+spread*(1.0f-std::abs(p1)),-1.0f,1.0f);
                const float lo=std::clamp(centre-amount,-1.0f,1.0f), hi=std::clamp(centre+amount,-1.0f,1.0f);
                g.count=mono?0:2; g.low=.5f+.5f*(lo-spread*(1.0f-std::abs(lo))); g.high=.5f+.5f*(hi+spread*(1.0f-std::abs(hi))); g.position[0]=.5f+.5f*pl; g.position[1]=.5f+.5f*pr;
                if(!mono)
                {
                    // Sine/cosine equal-power gains have finite slopes even at the hard ends.
                    const float ll=wave(.125*(1.0f-pl)), lr=wave(.125*(1.0f+pl));
                    const float rl=wave(.125*(1.0f-pr)), rr=wave(.125*(1.0f+pr));
                    // Equal-power pan law with fixed source summation normalization; avoid flattening the swing.
                    const float norm=1.0f/(1.41421356f+(.58578644f)*(1.0f-spread));
                    y={norm*(ll*x[0]+rl*x[1]),norm*(lr*x[0]+rr*x[1])};
                    // At zero depth and centred, maintain the unmodified stereo signal.
                    const float identity=(1.0f-amount)*(1.0f-std::abs(centre));
                    y[0]+=identity*(x[0]-y[0]); y[1]+=identity*(x[1]-y[1]);
                }
                tickMod(s,v[0]); break;
            }
            case 4: // one continuously moving delay per channel; fully wet pitch vibrato
            {
                const float excursion=v[1], drift=v[3]*.01f, stereo=v[4]*.005f, shape=v[5];
                g.count=mono?1:2; g.low=std::clamp((v[2]-excursion*1.2f)/40.0f,0.0f,1.0f); g.high=std::clamp((v[2]+excursion*1.2f)/40.0f,0.0f,1.0f);
                for(int c=0;c<2;++c)
                {
                    const float ms=v[2]+excursion*(smoothWave(s,c,stereo,shape,mono,100.0f,excursion)+.2f*drift*wave(s.drift+static_cast<double>(c)*.18));
                    y[c]=tap(c,ms);g.position[c]=std::clamp(ms/40.0f,0.0f,1.0f);
                }
                tickMod(s,v[0]);tick(s.drift,.19f); break;
            }
            case 5: // four complementary delay voices with independently controllable side energy
            {
                const float excursion=v[1],width=v[3]*.01f,tone=v[4]*.01f,cross=v[5]*.01f;
                const float a=onePole(350.0f+17650.0f*tone*tone);
                const float base=v[2]+excursion;
                const float msA=base+excursion*wave(s.phase);
                const float msB=base+7.0f+excursion*wave(s.phase+.5);
                const float msC=base+13.0f+excursion*.73f*wave(s.second+.25);
                const float msD=base+21.0f+excursion*.73f*wave(s.second+.75);
                const Stereo early{tap(0,msA),tap(1,msB)}, late{tap(0,msC),tap(1,msD)};
                const float l=early[0]+cross*(early[1]-early[0]);
                const float r=early[1]+cross*(early[0]-early[1]);
                const float mid=.5f*(l+r);
                const float lateMid=.5f*(late[0]+late[1]);
                const float earlySide=.5f*(l-r), lateSide=.5f*(late[0]-late[1]);
                // Complementary side term survives a mono source; it cancels in mono playback,
                // while the centre keeps a coherent delayed signal rather than a phase-inverted copy.
                const float side=mono?0.0f:width*(1.5f*earlySide+(.25f+1.25f*cross)*lateSide);
                const float centre=.70f*mid+.30f*lateMid;
                const Stereo wet{centre+side,centre-side};
                for(int c=0;c<2;++c)
                {
                    s.low[c]+=a*(wet[c]-s.low[c]);
                    y[c]=.15f*x[c]+.85f*(s.low[c]+tone*(wet[c]-s.low[c]));
                }
                g.count=4; g.low=std::clamp((base-excursion)/80.0f,0.0f,1.0f);
                g.high=std::clamp((base+21.0f+.73f*excursion)/80.0f,0.0f,1.0f);
                g.position[0]=msA/80.0f;g.position[1]=msB/80.0f;
                g.position[2]=msC/80.0f;g.position[3]=msD/80.0f;
                tick(s.phase,v[0]);tick(s.second,v[0]*.713f);break;
            }
            case 6: // bipolar carrier multiplication, with optional AM offset and output colour
            {
                const float shape=v[2],stereo=v[3]*.005f,bias=v[4]*.01f,tone=v[5]*.01f;
                const float a=onePole(300.0f+18000.0f*tone*tone);
                g.count=mono?1:2;g.low=std::clamp(1.0f-depth*(1.0f-bias),0.0f,1.0f);g.high=1.0f;
                for(int c=0;c<2;++c)
                {
                    const double phase=s.phase+(c==1&&!mono?stereo:0.0f);
                    const float carrier=blendWave(shape,[&](int index) { return carrierWave(index,phase,s.cycle,v[0]); });
                    const float gain=carrier*(1.0f-bias)+bias;
                    const float mod=x[c]*gain;s.low[c]+=a*(mod-s.low[c]);
                    y[c]=x[c]+depth*(s.low[c]+tone*(mod-s.low[c])-x[c]);g.position[c]=std::clamp(.5f+.5f*(1.0f-depth+depth*gain),0.0f,1.0f);
                }
                tickMod(s,std::min(v[0],static_cast<float>(sr*.2)));break;
            }
            case 7:
                y=rhythmBank.stutter(x,v);g.count=2;g.low=0.0f;g.high=1.0f;
                g.position[0]=rhythmBank.stutterPosition();g.position[1]=rhythmBank.stutterActivity();break;
            case 8:
            {
                y=rhythmBank.pumper(x,v);const auto env=rhythm::envelope(v);
                g.count=1;g.low=1.0f-env.depth;g.high=1.0f;
                g.position={rhythmBank.pumperGain(),rhythmBank.pumperPosition(),env.attack,env.hold,env.release,env.depth,env.shape,0.0f};break;
            }
        }
        return y;
    }
private:
    struct State { double phase=0,second=0,drift=0;std::array<double,8> voiceDrift {},voicePhase {};std::array<float,8> voiceGain{},randomA{},randomB{};std::array<std::uint32_t,8> seed{};bool voiceInitialised=false;float speed=0,bassSpeed=0;Stereo low{},high{},colour{},mod{},modStage{}; std::array<bool,2> modReady{}; std::uint64_t cycle=0; };
    rhythm::Bank rhythmBank;
    double sr=44100; size_t write=0;
    std::array<State,engineCount> state{};std::array<Guide,engineCount> guides{};
    std::array<std::vector<float>,2> delay;std::array<float,4097> sine{},rounded{};
    static float random(std::uint32_t& s) noexcept {s^=s<<13;s^=s>>17;s^=s<<5;return static_cast<float>(s>>8)*(2.0f/16777215.0f)-1.0f;}
    float onePole(float hz) const noexcept {const float k=6.2831853f*std::min(hz,static_cast<float>(sr*.45));return k/(static_cast<float>(sr)+k);}
    void tick(double& p,float rate) const noexcept {p+=rate/sr;p-=std::floor(p);}
    float wave(double p) const noexcept {p-=std::floor(p);const double n=p*static_cast<double>(sine.size()-1);const size_t i=std::min(sine.size()-2,static_cast<size_t>(n));return sine[i]+static_cast<float>(n-static_cast<double>(i))*(sine[i+1]-sine[i]);}
    template<class F> static float blendWave(float shape,F&& eval) noexcept
    {
        shape=std::clamp(shape,0.0f,7.0f);
        const int lo=static_cast<int>(shape), hi=std::min(7,lo+1);
        const float a=eval(lo), t=shape-static_cast<float>(lo);
        return t>0.0f?a+t*(eval(hi)-a):a;
    }
    void tickMod(State& s,float rate) const noexcept
    {
        s.phase+=static_cast<double>(rate)/sr;
        if(s.phase>=1.0) { s.phase-=1.0; ++s.cycle; }
    }
    static float cycleRandom(std::uint64_t cycle) noexcept
    {
        std::uint32_t seed=static_cast<std::uint32_t>(cycle)^0x9e3779b9u;
        seed^=seed>>16; seed*=0x7feb352du;seed^=seed>>15;seed*=0x846ca68bu;seed^=seed>>16;
        return static_cast<float>(seed>>8)*(2.0f/16777215.0f)-1.0f;
    }
    static float randomWave(double p,std::uint64_t cycle) noexcept
    {
        if(p>=1.0) { p-=1.0; ++cycle; }
        const float t=static_cast<float>(p), eased=t*t*(3.0f-2.0f*t);
        const float a=cycleRandom(cycle), b=cycleRandom(cycle+1);
        return a+(b-a)*eased;
    }
    float lfoWave(int shape,double p,std::uint64_t cycle) const noexcept
    {
        if(shape==6) return randomWave(p,cycle);
        p-=std::floor(p);const float t=static_cast<float>(p);
        switch(shape) {
            case 0:return (.84f*wave(p)+.16f*wave(2.0*p))*1.11990446f;
            case 1:return 1.0f-4.0f*std::abs(t-.5f);
            case 2:return 2.0f*t-1.0f;
            case 3:return 1.0f-2.0f*t;
            case 4:return 2.0f*t*t*t-1.0f;
            case 5:{const float q=1.0f-t;return 1.0f-2.0f*q*q*q;}
            case 7:return roundedWave(p);
            default:return 0.0f;
        }
    }
    float smoothWave(State& s,int c,float phase,float shape,bool mono,float hz,float excursion) const noexcept
    {
        const double p=s.phase+(c==1&&!mono?phase:0.0f);
        const float target=blendWave(shape,[&](int index){return lfoWave(index,p,s.cycle);});
        const auto k=static_cast<size_t>(c);
        if(!s.modReady[k]) {s.mod[k]=target;s.modReady[k]=true;}
        else {
            float change=onePole(hz)*(target-s.mod[k]);
            if (shape>0.0001f && excursion>0.0f) {
                // At saw/ramp resets, limit the moving read-head velocity.
                const float limit=.45f/(excursion*static_cast<float>(sr*.001));
                change=std::clamp(change,-limit,limit);
            }
            s.mod[k]+=change;
        }
        return std::clamp(s.mod[k],-1.0f,1.0f);
    }
    float amplitudeWave(State& s,int c,float phase,float shape,bool mono,float rate) const noexcept
    {
        const double p=s.phase+(c==1&&!mono?phase:0.0f);
        const float target=blendWave(shape,[&](int index){return index==0?wave(p):lfoWave(index,p,s.cycle);});
        const auto k=static_cast<size_t>(c);
        // Two cascaded poles give switching edges a continuous, rounded attack.
        // Higher rates get a higher cutoff so rapid chopping retains its depth.
        const float a=onePole(65.0f+3.0f*rate);
        if(!s.modReady[k]) {s.mod[k]=s.modStage[k]=target;s.modReady[k]=true;}
        else {s.modStage[k]+=a*(target-s.modStage[k]);s.mod[k]+=a*(s.modStage[k]-s.mod[k]);}
        return std::clamp(s.mod[k],-1.0f,1.0f);
    }
    float roundedWave(double p) const noexcept
    {
        p-=std::floor(p);const double n=p*static_cast<double>(rounded.size()-1);
        const auto i=std::min(rounded.size()-2,static_cast<size_t>(n));
        return rounded[i]+static_cast<float>(n-static_cast<double>(i))*(rounded[i+1]-rounded[i]);
    }
    // Harmonic-limited periodic carrier. Taper partials approaching Nyquist.
    // Random is smooth cycle-to-cycle interpolation, not a periodic Fourier series.
    float carrierWave(int shape,double p,std::uint64_t cycle,float rate) const noexcept
    {
        if(shape==6) return randomWave(p,cycle);
        if(shape==0) return wave(p);
        constexpr float pi=3.14159265358979323846f;
        const float hz=std::clamp(rate,.1f,static_cast<float>(sr*.2));
        const float limit=static_cast<float>(sr*.45)/hz;
        float result=shape==4?-.5f:shape==5?.5f:0.0f;
        const int count=std::min(16,static_cast<int>(limit));
        for(int n=1;n<=count;++n) {
            const float fn=static_cast<float>(n), k=2.0f*pi*fn;
            float a=0.0f,b=0.0f;
            switch(shape) {
                case 1: if(n%2!=0) a=-8.0f/(pi*pi*fn*fn);break;
                case 2: b=-4.0f/k;break;
                case 3: b=4.0f/k;break;
                case 4: a=12.0f/(k*k);b=-4.0f/k+24.0f/(k*k*k);break;
                case 5: a=-12.0f/(k*k);b=-4.0f/k+24.0f/(k*k*k);break;
                case 7: if(n==1)b=1.15f;else if(n==3)b=.25f;else if(n==5)b=.09f;else if(n==7)b=.025f;break;
                default:break;
            }
            const float weight=std::clamp(limit-fn,0.0f,1.0f);
            if(a!=0.0f)result+=weight*a*wave(p*fn+.25);
            if(b!=0.0f)result+=weight*b*wave(p*fn);
        }
        return result*.80f;
    }
    float tap(int c,float ms) const noexcept
    {
        const auto& line=delay[c];if(line.empty())return 0;
        const float d=std::clamp(ms*static_cast<float>(sr*.001),1.0f,static_cast<float>(line.size()-3));
        const size_t whole=static_cast<size_t>(d);const float frac=d-static_cast<float>(whole);
        const auto i=(write+line.size()-whole)%line.size();const auto j=(i+line.size()-1)%line.size();
        // Four-point cubic interpolation preserves more high-frequency detail.
        const float a=line[(i+1)%line.size()], b=line[i], c1=line[j], d1=line[(j+line.size()-1)%line.size()];
        return b+.5f*frac*(c1-a+frac*(2.0f*a-5.0f*b+4.0f*c1-d1+frac*(3.0f*(b-c1)+d1-a)));
    }
};
}
