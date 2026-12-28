// Constellation (ECHOSCAPE) - one-shot randomiser instrument engine. Framework-free C++17.
//
// Eight sample slots. Every note picks a slot (Pick Mode / Change Every / Stack), varies it (pitch, octave,
// level, pan, start, reverse, filter, timing, ratchets), plays it melodically through a sampler voice
// (amp + filter envelopes), optionally driven by the arpeggiator, then through the FX chain
// (drive, crush, chorus, phaser, delay, reverb, width, EQ, limiter).
// Real-time safe: no allocation, no locks, no I/O in process().
#pragma once

#include "Effects.h"
#include "Samples.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace cs {

constexpr int kSlots = 8, kVoices = 16, kArpSteps = 16, kMaxHeld = 16, kMaxPending = 32;
constexpr double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------- choices (shared with the plugin's menus)
inline const std::vector<std::string>& pickModeNames()
{ static const std::vector<std::string> v = { "Random", "No Repeat", "Shuffle", "Cycle Up", "Cycle Down", "Ping-Pong", "Weighted", "Velocity Zones", "Key Zones", "Drunk Walk", "Bar Shuffle" }; return v; }
enum PickMode { pmRandom, pmNoRepeat, pmShuffle, pmCycleUp, pmCycleDown, pmPingPong, pmWeighted, pmVelZones, pmKeyZones, pmDrunk, pmBarShuffle };
inline const std::vector<std::string>& changeEveryNames()
{ static const std::vector<std::string> v = { "Note", "2 Notes", "3 Notes", "4 Notes", "8 Notes", "Beat", "2 Beats", "Bar", "2 Bars", "Chord", "Hold" }; return v; }
enum ChangeEvery { ceNote, ce2, ce3, ce4, ce8, ceBeat, ce2Beats, ceBar, ce2Bars, ceChord, ceHold };
inline const std::vector<std::string>& arpModeNames()
{ static const std::vector<std::string> v = { "Up", "Down", "Up-Down", "Down-Up", "Random", "As Played", "Chord", "Converge", "Diverge", "Pinky", "Thumb", "Chip Trill" }; return v; }
enum ArpMode { amUp, amDown, amUpDown, amDownUp, amRandom, amPlayed, amChord, amConverge, amDiverge, amPinky, amThumb, amTrill };
inline const std::vector<std::string>& arpRateNames()
{ static const std::vector<std::string> v = { "1/2", "1/4", "1/4T", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T", "1/32", "1/32T" }; return v; }
inline double arpRateBeats (int i) { static const double b[] = { 2.0, 1.0, 2.0 / 3, 0.5, 0.75, 1.0 / 3, 0.25, 0.375, 1.0 / 6, 0.125, 1.0 / 12 }; return b[std::clamp (i, 0, 10)]; }
inline const std::vector<std::string>& arpStepNames() { static const std::vector<std::string> v = { "Rest", "On", "Accent", "Tie", "Oct +", "Oct -", "Ratchet", "Fifth" }; return v; }
enum ArpStep { asRest, asOn, asAccent, asTie, asOctUp, asOctDown, asRatchet, asFifth };
inline const std::vector<std::string>& filterTypeNames() { static const std::vector<std::string> v = { "Off", "Low Pass", "Low Pass 24", "Band Pass", "High Pass", "Notch", "Vowel" }; return v; }
inline const std::vector<std::string>& lfoShapeNames() { static const std::vector<std::string> v = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Smooth Rnd" }; return v; }
inline const std::vector<std::string>& syncRateNames()
{ static const std::vector<std::string> v = { "Free", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; return v; }
inline double syncRateBeats (int i) { static const double b[] = { 0, 16, 8, 4, 2, 1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 }; return b[std::clamp (i, 0, 11)]; }
inline const std::vector<std::string>& delayTimeNames()
{ static const std::vector<std::string> v = { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1 Bar" }; return v; }
inline double delayTimeBeats (int i) { static const double b[] = { 0.125, 1.0 / 6, 0.25, 0.375, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1, 1.5, 2, 4 }; return b[std::clamp (i, 0, 11)]; }
inline const std::vector<std::string>& driveTypeNames() { static const std::vector<std::string> v = { "Soft", "Hard", "Fold", "Tube" }; return v; }
inline const std::vector<std::string>& chorusModeNames() { static const std::vector<std::string> v = { "Chorus", "Ensemble", "Flanger", "Vibrato", "Doubler" }; return v; }
inline const std::vector<std::string>& octRangeNames() { static const std::vector<std::string> v = { "+-1 Oct", "+-2 Oct", "Up 1", "Up 2", "Down 1" }; return v; }
inline const std::vector<std::string>& voiceModeNames() { static const std::vector<std::string> v = { "Poly", "Mono", "Legato", "One Shot" }; return v; }

// ---------------------------------------------------------------- per-block parameters (filled by the plugin)
struct SlotParams
{
    bool on = false, reverse = false;
    float weight = 1, gain = 1, pan = 0, tune = 0, start = 0;   // tune in semitones (incl. fine)
    float rootOverride = -1;                                    // < 0 = sample's own root
};

struct Params
{
    SlotParams slot[kSlots];
    // pick
    int pickMode = pmNoRepeat, changeEvery = ceNote, stack = 1;
    float changeChance = 1.0f;
    bool freeze = false;
    // variation (0..1 amounts unless noted)
    float rndPitchCents = 0, rndOctChance = 0, rndLevel = 0, rndPan = 0, rndStart = 0, rndReverse = 0, rndFilter = 0,
          rndAttack = 0, rndDecay = 0, rndTimingMs = 0, ratchetChance = 0, rndDelaySend = 0, rndCrush = 0, rndGlide = 0;
    int octRange = 0, ratchetRate = 6, ratchetCount = 2;
    // voice
    int voiceMode = 0, polyphony = 12;
    float glide = 0, attack = 0.002f, decay = 0.6f, sustain = 1.0f, release = 0.4f, velAmount = 0.7f;
    float transpose = 0, bendRange = 2, level = 1, startFade = 0.0f;
    bool keyTrack = true;
    bool roundRoot = false;                                     // Fine Tune = Semitone: ignore the sample's cents
    // filter
    int filterType = 0;
    float cutoff = 18000, resonance = 0.1f, filterEnv = 0, filterAttack = 0.001f, filterDecay = 0.3f, filterKey = 0.5f, filterVel = 0.3f, filterDrive = 0;
    // motion
    int lfoShape = 0, lfoSync = 0;
    float lfoRate = 2, lfoCutoff = 0, vibDepth = 0, vibRate = 5, vibDelay = 0.3f, tremDepth = 0, tremRate = 4, panDepth = 0, panRate = 0.5f;
    // arp
    bool arpOn = false, arpLatch = false;
    int arpMode = 0, arpRate = 6, arpOctaves = 1, arpOctMode = 0, arpSteps = 16, arpRatchet = 2;
    float arpGate = 0.6f, arpSwing = 0, arpAccent = 0.3f, arpNewSlotEveryStep = 1;
    std::array<int, kArpSteps> arpPattern { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };   // all On
    // fx
    float driveAmt = 0, driveTone = 0.7f, driveMix = 1; int driveType = 0;
    float crushBits = 16, crushRate = 44100, crushMix = 0;
    int chorusMode = 0; float chorusRate = 0.6f, chorusDepth = 0.4f, chorusFeedback = 0, chorusMix = 0, chorusWidth = 0.8f;
    float phaserRate = 0.3f, phaserDepth = 0.5f, phaserFeedback = 0.3f, phaserCentre = 900, phaserMix = 0; int phaserPoles = 6;
    int delayTime = 5; bool delaySync = true, delayPingPong = true; float delayMs = 350, delayFeedback = 35, delayTone = 0.6f, delayMix = 0, delaySpread = 0;
    float revSize = 3, revDamp = 0.3f, revBright = 0.6f, revPre = 0.02f, revWidth = 1, revMix = 0;
    float width = 1, lowCut = 20, highCut = 20000, outDb = 0; bool limiter = true;
};

// ---------------------------------------------------------------- helpers
struct Rng
{
    uint32_t s = 0x9e3779b9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
    int below (int n) { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }
};

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float semisToRatio (double s) { return (float) std::exp2 (s / 12.0); }

struct Adsr
{
    enum { Idle, Att, Dec, Sus, Rel } st = Idle;
    float v = 0, aInc = 1, dCoef = 0.999f, sus = 1, rCoef = 0.999f;
    void set (float a, float d, float s, float r, double sr)
    {
        aInc = (float) (1.0 / std::max (1.0, a * sr));
        dCoef = (float) std::exp (-1.0 / std::max (1.0, d * sr * 0.3));
        rCoef = (float) std::exp (-1.0 / std::max (1.0, r * sr * 0.3));
        sus = std::clamp (s, 0.0f, 1.0f);
    }
    void gate() { st = Att; }
    void release() { if (st != Idle) st = Rel; }
    float tick()
    {
        switch (st)
        {
            case Att: v += aInc; if (v >= 1) { v = 1; st = Dec; } break;
            case Dec: v = sus + (v - sus) * dCoef; if (std::fabs (v - sus) < 1e-4f) { v = sus; st = Sus; } break;
            case Sus: v = sus; break;
            case Rel: v *= rCoef; if (v < 1e-5f) { v = 0; st = Idle; } break;
            default: v = 0; break;
        }
        return v;
    }
};

struct VoiceFilter
{
    double ic1l = 0, ic2l = 0, ic1r = 0, ic2r = 0, ic3l = 0, ic4l = 0, ic3r = 0, ic4r = 0;
    double a1 = 1, a2 = 0, a3 = 0, k = 1;
    void reset() { ic1l = ic2l = ic1r = ic2r = ic3l = ic4l = ic3r = ic4r = 0; }
    void set (double fc, double res, double sr)
    {
        const double g = std::tan (kPi * std::clamp (fc, 20.0, sr * 0.45) / sr);
        k = 2.0 - 1.95 * std::clamp (res, 0.0, 1.0);
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void stage (double x, double& c1, double& c2, double& lp, double& bp, double& hp) const
    {
        const double v3 = x - c2, v1 = a1 * c1 + a2 * v3, v2 = c2 + a2 * c1 + a3 * v3;
        c1 = 2 * v1 - c1; c2 = 2 * v2 - c2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    void process (int type, float& l, float& r)
    {
        double lp, bp, hp, lp2, bp2, hp2;
        stage (l, ic1l, ic2l, lp, bp, hp);
        float ol, orr;
        switch (type)
        {
            case 2: stage (lp, ic3l, ic4l, lp2, bp2, hp2); ol = (float) lp2; break;
            case 3: ol = (float) bp; break;
            case 4: ol = (float) hp; break;
            case 5: ol = (float) (lp + hp); break;
            case 6: stage (bp, ic3l, ic4l, lp2, bp2, hp2); ol = (float) (bp * 0.6 + bp2 * 0.8); break;
            default: ol = (float) lp; break;
        }
        stage (r, ic1r, ic2r, lp, bp, hp);
        switch (type)
        {
            case 2: stage (lp, ic3r, ic4r, lp2, bp2, hp2); orr = (float) lp2; break;
            case 3: orr = (float) bp; break;
            case 4: orr = (float) hp; break;
            case 5: orr = (float) (lp + hp); break;
            case 6: stage (bp, ic3r, ic4r, lp2, bp2, hp2); orr = (float) (bp * 0.6 + bp2 * 0.8); break;
            default: orr = (float) lp; break;
        }
        l = ol; r = orr;
    }
};

struct Voice
{
    bool active = false, released = false;
    const Sample* smp = nullptr;
    int slot = -1, note = 60, wait = 0, age = 0;
    double pos = 0, inc = 1, targetInc = 1, glideCoef = 0;
    int dir = 1;
    float gl = 1, gr = 1, vel = 1, fadeIn = 1, fadeInc = 1, cutMul = 1, crushSend = 0;
    double exprMul = 1;           // per-note bend and pressure vibrato
    int gateLeft = -1;            // arp gate countdown (samples), -1 = until note-off
    Adsr amp, fenv;
    VoiceFilter flt;
    uint32_t id = 0;
};

struct Pending { bool used = false; int wait = 0, note = 60, gate = -1; float vel = 1; bool forceSlot = false; int slot = 0; };

// ---------------------------------------------------------------- the engine
class Engine
{
public:
    Params p;
    std::atomic<const Sample*> samples[kSlots] {};
    // visual taps
    std::atomic<int> lastSlot { -1 }, arpStepNow { -1 };
    std::atomic<uint32_t> slotHits[kSlots] {};
    std::atomic<uint32_t> totalHits { 0 };

    Engine() { clearForced(); }
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        drive.prepare (sr); chorus.prepare (sr); phaser.prepare (sr); delay.prepare (sr); reverb.prepare (sr); limiter.prepare (sr);
        eqL.reset(); eqR.reset();
        for (auto& v : voices) v = Voice();
        rng.s ^= 0x1234567u;
    }
    void setSample (int s, const Sample* smp) { samples[s].store (smp, std::memory_order_release); }

    // MPCe pads: a note played on a pad corner always sounds the star of that corner (-1 = the comet picks)
    void setForced (int note, int slot) { forced[note & 127] = slot; }
    void clearForced() { for (int& f : forced) f = -1; }
    // sliding to another corner while a pad is held: that star joins in
    void alsoPlay (int note, float vel, int slot) { if (! p.arpOn) startVoice (note, vel, -1, slot); }
    // per-note expression (MPE): bend in semitones, press 0..1 = vibrato, slide -1..1 = filter
    void setExpression (int note, float bendSemis, float press, float slide) { auto& x = expr[note & 127]; x.bend = bendSemis; x.press = press; x.slide = slide; }
    void clearExpression() { for (auto& x : expr) x = Expr(); }

    void noteOn (int note, float vel)
    {
        if (heldCount < kMaxHeld) { held[heldCount++] = { note, vel }; }
        order[orderCount++ % kMaxHeld] = note;
        if (p.arpOn)
        {
            if (p.arpLatch && heldCount == 1 && ! latchedAny) latchCount = 0;     // a fresh chord replaces the latched one
            if (p.arpLatch) addLatched (note, vel);
            if (! arpRunning) startArp();
            return;
        }
        if (p.changeEvery == ceChord && heldCount == 1) newChord = true;
        trigger (note, vel, -1);
    }
    void noteOff (int note)
    {
        for (int i = 0; i < heldCount; ++i)
            if (held[i].note == note) { held[i] = held[--heldCount]; break; }
        if (heldCount == 0) latchedAny = latchCount > 0;
        if (p.arpOn) return;
        if (p.voiceMode == 3) return;                                     // one shot: ignore note-off
        for (auto& v : voices)
            if (v.active && ! v.released && v.note == note && v.gateLeft < 0) { v.released = true; v.amp.release(); v.fenv.release(); }
        // mono: fall back to the last held note
        if ((p.voiceMode == 1 || p.voiceMode == 2) && heldCount > 0) trigger (held[heldCount - 1].note, held[heldCount - 1].vel, -1, true);
    }
    void allNotesOff()
    {
        heldCount = 0; latchCount = 0; latchedAny = false; arpRunning = false;
        for (auto& v : voices) { v.released = true; v.amp.release(); v.fenv.release(); }
        for (auto& q : pending) q.used = false;
        clearForced(); clearExpression();
    }
    void pitchBend (float v) { bend = v; }
    void modWheel (float v) { mod = v; }

    // transport: playing, song position (quarters) at the block start, tempo
    void setTransport (bool playing, double ppq, double tempo) { tpPlaying = playing; tpPpq = ppq; bpm = std::clamp (tempo, 20.0, 400.0); }

    // dice helpers the plugin calls (message thread): returns random 0..1 values
    float rand01() { return rng.uni(); }

    void process (float* L, float* R, int n)
    {
        const double beatsPerSample = bpm / 60.0 / sr;
        updateFx();
        // lfo / motion rates
        const double lfoInc = (p.lfoSync > 0 ? (1.0 / syncRateBeats (p.lfoSync)) * beatsPerSample : p.lfoRate / sr);
        for (int i = 0; i < n; ++i)
        {
            // clock
            const double ppq = tpPlaying ? tpPpq + i * beatsPerSample : freePpq;
            clockTick (ppq, i);
            if (! tpPlaying) freePpq += beatsPerSample;
            // pending (ratchets, humanised starts that the voice can't hold)
            for (auto& q : pending)
                if (q.used && --q.wait <= 0) { q.used = false; startVoice (q.note, q.vel, q.gate, q.forceSlot ? q.slot : pickFor (q.note, q.vel)); }
            // global motion
            lfoPhase += lfoInc; if (lfoPhase >= 1) { lfoPhase -= 1; lfoHold = rng.bi(); }
            const float lfo = lfoValue();
            vibPhase += p.vibRate / sr; if (vibPhase >= 1) vibPhase -= 1;
            tremPhase += p.tremRate / sr; if (tremPhase >= 1) tremPhase -= 1;
            panPhase += p.panRate / sr; if (panPhase >= 1) panPhase -= 1;
            const float vib = sp::dsp::fastSin01 (vibPhase);
            const float trem = 1.0f - p.tremDepth * 0.5f * (1.0f + sp::dsp::fastSin01 (tremPhase));
            const float apan = p.panDepth * sp::dsp::fastSin01 (panPhase);
            if ((i & 15) == 0) controlUpdate (lfo, vib);
            float ol = 0, orr = 0;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                if (v.wait > 0) { --v.wait; continue; }
                renderVoice (v, ol, orr);
            }
            ol *= trem; orr *= trem;
            if (apan != 0.0f) { const float a = 0.5f * (1 + apan); ol *= std::sqrt (2 * (1 - a)); orr *= std::sqrt (2 * a); }
            fx (ol, orr);
            L[i] = ol; R[i] = orr;
        }
        if (! tpPlaying && ! anyActive() && ! arpRunning) freePpq = 0;
    }

    // for tests
    int activeVoices() const { int c = 0; for (auto& v : voices) c += v.active ? 1 : 0; return c; }

private:
    struct Held { int note; float vel; };
    struct Expr { float bend = 0, press = 0, slide = 0; };
    Expr expr[128];
    int forced[128];
    double sr = 44100, bpm = 120, tpPpq = 0, freePpq = 0, lfoPhase = 0, vibPhase = 0, tremPhase = 0, panPhase = 0;
    bool tpPlaying = false;
    float bend = 0, mod = 0, lfoHold = 0, lfoSmooth = 0;
    Rng rng;
    std::array<Voice, kVoices> voices;
    std::array<Pending, kMaxPending> pending;
    Held held[kMaxHeld] {};
    int heldCount = 0;
    int order[kMaxHeld] {}; int orderCount = 0;
    Held latched[kMaxHeld] {}; int latchCount = 0; bool latchedAny = false;
    uint32_t voiceId = 0;
    // pick state
    int current[4] = { -1, -1, -1, -1 }, lastPick = -1, cycle = -1, cycleDir = 1, walk = 0, notesSince = 1 << 20;
    int bag[kSlots] {}; int bagLeft = 0;
    bool newChord = true, pickDue = true;
    long lastBeat = -1, lastBar = -1;
    // arp
    bool arpRunning = false;
    long arpStepIndex = -1; int arpPos = -1, arpDir = 1, arpOct = 0, arpLastNote = -1;
    double arpNextPpq = 0;
    int arpVoiceGate = 0;
    // fx
    sp::dsp::Distortion drive;
    sp::dsp::Crusher crusher; sp::dsp::Lofi lofi;
    sp::dsp::ModDelay chorus;
    sp::dsp::Phaser phaser;
    sp::dsp::StereoDelay delay;
    sp::dsp::Reverb reverb;
    sp::dsp::Limiter limiter;
    struct Eq { double hl = 0, lp1 = 0; void reset() { hl = lp1 = 0; } } eqL, eqR;
    float hpA = 0, lpA = 1, delayLp = 0, dlpL = 0, dlpR = 0;

    bool anyActive() const { for (auto& v : voices) if (v.active) return true; return false; }

    float lfoValue()
    {
        const double ph = lfoPhase;
        switch (p.lfoShape)
        {
            case 1: return (float) (ph < 0.5 ? ph * 4 - 1 : 3 - ph * 4);
            case 2: return (float) (ph * 2 - 1);
            case 3: return (float) (1 - ph * 2);
            case 4: return ph < 0.5 ? 1.0f : -1.0f;
            case 5: return lfoHold;
            case 6: lfoSmooth += (lfoHold - lfoSmooth) * 0.0005f; return lfoSmooth;
            default: return sp::dsp::fastSin01 (ph);
        }
    }

    // ------------------------------------------------ clock: change-every boundaries + arp steps
    void clockTick (double ppq, int)
    {
        const long beat = (long) std::floor (ppq + 1e-9), bar = (long) std::floor (ppq / 4.0 + 1e-9);
        if (beat != lastBeat)
        {
            if ((p.changeEvery == ceBeat) || (p.changeEvery == ce2Beats && (beat & 1) == 0)) pickDue = true;
            lastBeat = beat;
        }
        if (bar != lastBar)
        {
            if (p.changeEvery == ceBar || (p.changeEvery == ce2Bars && (bar & 1) == 0)) pickDue = true;
            if (p.pickMode == pmBarShuffle) bagLeft = 0;
            lastBar = bar;
        }
        if (! p.arpOn) { arpRunning = false; arpStepNow.store (-1, std::memory_order_relaxed); return; }
        const int notes = arpNoteCount();
        if (notes == 0) { if (arpRunning) { arpRunning = false; arpStepNow.store (-1, std::memory_order_relaxed); } return; }
        if (! arpRunning) startArp();
        const double stepLen = arpRateBeats (p.arpRate);
        const long idx = (long) std::floor ((ppq + 1e-9) / stepLen);
        if (idx == arpStepIndex) return;
        // swing: odd steps come late
        const double within = ppq - idx * stepLen;
        if ((idx & 1) && within < p.arpSwing * 0.5 * stepLen) return;
        arpStepIndex = idx;
        arpStep (idx, stepLen);
    }
    int arpNoteCount() const { return (p.arpLatch && latchCount > 0 && heldCount == 0) ? latchCount : heldCount; }
    const Held& arpNote (int i) const { return (p.arpLatch && latchCount > 0 && heldCount == 0) ? latched[i] : held[i]; }
    void addLatched (int note, float vel) { for (int i = 0; i < latchCount; ++i) if (latched[i].note == note) return; if (latchCount < kMaxHeld) latched[latchCount++] = { note, vel }; }
    void startArp() { arpRunning = true; arpStepIndex = -1; arpPos = -1; arpDir = 1; arpOct = 0; if (! tpPlaying) freePpq = 0; }

    void arpStep (long idx, double stepLen)
    {
        const int steps = std::clamp (p.arpSteps, 1, kArpSteps);
        const int sIdx = (int) (idx % steps);
        arpStepNow.store (sIdx, std::memory_order_relaxed);
        int type = p.arpPattern[(size_t) sIdx];
        if (type == asRest) return;
        const int gateSamples = (int) (stepLen * 60.0 / bpm * sr * std::clamp (p.arpGate, 0.05f, 1.0f));
        if (type == asTie && arpLastNote >= 0)
        {   // hold the previous voice one more step
            for (auto& v : voices) if (v.active && ! v.released && v.gateLeft >= 0) v.gateLeft += (int) (stepLen * 60.0 / bpm * sr);
            return;
        }
        // sorted copy of the notes
        int ns[kMaxHeld]; float vs[kMaxHeld]; const int n = arpNoteCount();
        for (int i = 0; i < n; ++i) { ns[i] = arpNote (i).note; vs[i] = arpNote (i).vel; }
        if (p.arpMode != amPlayed)
            for (int i = 1; i < n; ++i) for (int j = i; j > 0 && ns[j] < ns[j - 1]; --j) { std::swap (ns[j], ns[j - 1]); std::swap (vs[j], vs[j - 1]); }
        const int octs = std::clamp (p.arpOctaves, 1, 4);
        const int total = n * octs;
        auto noteAt = [&] (int k) { k = ((k % total) + total) % total; return ns[k % n] + 12 * (k / n); };
        auto velAt = [&] (int k) { k = ((k % total) + total) % total; return vs[k % n]; };
        int chosen[4]; float cv[4]; int count = 1;
        switch (p.arpMode)
        {
            case amUp: arpPos = (arpPos + 1) % total; chosen[0] = noteAt (arpPos); cv[0] = velAt (arpPos); break;
            case amDown: arpPos = arpPos <= 0 ? total - 1 : arpPos - 1; chosen[0] = noteAt (arpPos); cv[0] = velAt (arpPos); break;
            case amUpDown: case amDownUp:
            {
                if (arpPos < 0) { arpPos = p.arpMode == amUpDown ? -1 : total; arpDir = p.arpMode == amUpDown ? 1 : -1; }
                if (total == 1) arpPos = 0;
                else { arpPos += arpDir; if (arpPos >= total) { arpPos = total - 2; arpDir = -1; } else if (arpPos < 0) { arpPos = 1; arpDir = 1; } }
                arpPos = std::clamp (arpPos, 0, total - 1);
                chosen[0] = noteAt (arpPos); cv[0] = velAt (arpPos); break;
            }
            case amRandom: arpPos = rng.below (total); chosen[0] = noteAt (arpPos); cv[0] = velAt (arpPos); break;
            case amPlayed: arpPos = (arpPos + 1) % total; chosen[0] = noteAt (arpPos); cv[0] = velAt (arpPos); break;
            case amChord: count = std::min (n, 4); for (int i = 0; i < count; ++i) { chosen[i] = ns[i] + 12 * ((int) (idx % octs)); cv[i] = vs[i]; } break;
            case amConverge: case amDiverge:
            {
                arpPos = (arpPos + 1) % total;
                const int k = arpPos / 2, lo = k, hi = total - 1 - k;
                int pick = (arpPos & 1) ? hi : lo;
                if (p.arpMode == amDiverge) { const int mid = total / 2; pick = (arpPos & 1) ? std::min (total - 1, mid + k) : std::max (0, mid - 1 - k); }
                chosen[0] = noteAt (pick); cv[0] = velAt (pick); break;
            }
            case amPinky: case amThumb:
            {   // alternate an anchor (top or bottom) with an upward walk
                arpPos = (arpPos + 1) % (2 * total);
                const int walkK = arpPos / 2;
                const int pk = (arpPos & 1) ? walkK : (p.arpMode == amPinky ? total - 1 : 0);
                chosen[0] = noteAt (pk); cv[0] = velAt (pk); break;
            }
            default: // Chip Trill: root, +octave, fifth, +octave... fast chip arpeggio from the lowest note
            {
                static const int iv[4] = { 0, 12, 7, 12 };
                arpPos = (arpPos + 1) % (4 * n);
                chosen[0] = ns[(arpPos / 4) % n] + iv[arpPos % 4]; cv[0] = vs[(arpPos / 4) % n]; break;
            }
        }
        float accent = 0;
        int ratchets = 1;
        switch (type)
        {
            case asAccent: accent = p.arpAccent; break;
            case asOctUp: for (int i = 0; i < count; ++i) chosen[i] += 12; break;
            case asOctDown: for (int i = 0; i < count; ++i) chosen[i] -= 12; break;
            case asFifth: for (int i = 0; i < count; ++i) chosen[i] += 7; break;
            case asRatchet: ratchets = std::clamp (p.arpRatchet, 2, 4); break;
            default: break;
        }
        if (p.arpNewSlotEveryStep > 0.5f) pickDue = true;
        arpLastNote = chosen[0];
        const int stepSamples = (int) (stepLen * 60.0 / bpm * sr);
        for (int i = 0; i < count; ++i)
        {
            const float vel = std::clamp (cv[i] * (1.0f - p.arpAccent * 0.5f) + accent, 0.05f, 1.0f);
            for (int r = 0; r < ratchets; ++r)
            {
                const int g = ratchets > 1 ? std::max (64, stepSamples / ratchets - 32) : gateSamples;
                if (r == 0) trigger (chosen[i], vel, g);
                else schedule (r * stepSamples / ratchets, chosen[i], vel * 0.85f, g, -1);
            }
        }
    }

    // ------------------------------------------------ picking
    int availableMask() const
    {
        int m = 0;
        for (int s = 0; s < kSlots; ++s) if (p.slot[s].on && samples[s].load (std::memory_order_acquire)) m |= 1 << s;
        return m;
    }
    // the star a pad corner asks for, or -1. The arpeggiator moves notes by octaves and fifths, so it looks the held note up.
    int forcedFor (int note) const
    {
        auto star = [&] (int n) { return n >= 0 && n < 128 && forced[n] >= 0 && samples[forced[n]].load (std::memory_order_acquire) ? forced[n] : -1; };
        if (! p.arpOn) return star (note);
        static const int from[] = { 0, -12, -24, -36, 12, -7, -19, -31 };
        for (int d : from) for (int i = 0; i < arpNoteCount(); ++i) if (arpNote (i).note == note + d) return star (note + d);
        return -1;
    }
    int pickFor (int note, float vel) { const int f = forcedFor (note); return f >= 0 ? f : pickOne (note, vel); }
    int pickOne (int note, float vel, int exclude = 0)
    {
        const int mask = availableMask() & ~exclude;
        if (! mask) return -1;
        int list[kSlots], n = 0;
        for (int s = 0; s < kSlots; ++s) if (mask & (1 << s)) list[n++] = s;
        auto weightedPick = [&]()
        {
            float tot = 0; for (int i = 0; i < n; ++i) tot += std::max (0.0f, p.slot[list[i]].weight);
            if (tot <= 0) return list[rng.below (n)];
            float r = rng.uni() * tot;
            for (int i = 0; i < n; ++i) { r -= std::max (0.0f, p.slot[list[i]].weight); if (r <= 0) return list[i]; }
            return list[n - 1];
        };
        int s = list[0];
        switch (p.pickMode)
        {
            case pmRandom: s = list[rng.below (n)]; break;
            case pmNoRepeat: { s = list[rng.below (n)]; if (n > 1) for (int t = 0; t < 8 && s == lastPick; ++t) s = list[rng.below (n)]; break; }
            case pmShuffle: case pmBarShuffle:
            {
                if (bagLeft <= 0)
                {
                    for (int i = 0; i < n; ++i) bag[i] = list[i];
                    for (int i = n - 1; i > 0; --i) std::swap (bag[i], bag[rng.below (i + 1)]);
                    if (n > 1 && bag[n - 1] == lastPick) std::swap (bag[n - 1], bag[0]);
                    bagLeft = n;
                }
                s = bag[--bagLeft];
                if (! (mask & (1 << s))) s = list[rng.below (n)];
                break;
            }
            case pmCycleUp: case pmCycleDown:
            {
                const int d = p.pickMode == pmCycleUp ? 1 : -1;
                for (int t = 0; t < kSlots; ++t) { cycle = (cycle + d + kSlots) % kSlots; if (mask & (1 << cycle)) break; }
                s = cycle; break;
            }
            case pmPingPong:
            {
                if (n == 1) { s = list[0]; break; }
                int k = 0; for (int i = 0; i < n; ++i) if (list[i] == cycle) k = i;
                if (! (mask & (1 << std::max (0, cycle)))) k = 0;
                k += cycleDir;
                if (k >= n) { k = n - 2; cycleDir = -1; } else if (k < 0) { k = 1; cycleDir = 1; }
                cycle = list[std::clamp (k, 0, n - 1)]; s = cycle; break;
            }
            case pmWeighted: s = weightedPick(); break;
            case pmVelZones: s = list[std::clamp ((int) (vel * n), 0, n - 1)]; break;
            case pmKeyZones: s = list[std::clamp ((note - 36) * n / 48, 0, n - 1)]; break;
            case pmDrunk:
            {
                int k = 0; for (int i = 0; i < n; ++i) if (list[i] == walk) k = i;
                k = std::clamp (k + (rng.uni() < 0.5f ? -1 : 1), 0, n - 1);
                walk = list[k]; s = walk; break;
            }
            default: break;
        }
        lastPick = s;
        return s;
    }

    // decides the slot(s) for a new note (Change Every, Stack, Freeze, chance)
    int choose (int note, float vel, int out[4])
    {
        const int stack = std::clamp (p.stack, 1, 4);
        bool change = pickDue;
        switch (p.changeEvery)
        {
            case ceNote: change = true; break;
            case ce2: case ce3: case ce4: case ce8: { const int every = p.changeEvery == ce2 ? 2 : p.changeEvery == ce3 ? 3 : p.changeEvery == ce4 ? 4 : 8; change = notesSince >= every; break; }
            case ceChord: change = newChord; break;
            case ceHold: change = current[0] < 0; break;
            default: break;
        }
        if (p.pickMode == pmVelZones || p.pickMode == pmKeyZones) change = true;    // zones always follow the note
        if (p.freeze && current[0] >= 0) change = false;
        if (change && current[0] >= 0 && rng.uni() > p.changeChance) change = false;
        const int mask = availableMask();
        for (int k = 0; k < stack; ++k) if (current[k] >= 0 && ! (mask & (1 << current[k]))) change = true;  // slot vanished
        if (change)
        {
            int used = 0;
            for (int k = 0; k < 4; ++k) current[k] = -1;
            for (int k = 0; k < stack; ++k) { const int s = pickOne (note, vel, used); if (s < 0) break; current[k] = s; used |= 1 << s; }
            notesSince = 0; pickDue = false; newChord = false;
        }
        ++notesSince;
        int c = 0; for (int k = 0; k < stack; ++k) if (current[k] >= 0) out[c++] = current[k];
        return c;
    }

    void schedule (int wait, int note, float vel, int gate, int slot)
    {
        for (auto& q : pending) if (! q.used) { q = { true, std::max (1, wait), note, gate, vel, slot >= 0, std::max (0, slot) }; return; }
    }

    void trigger (int note, float vel, int gate, bool legatoFallback = false)
    {
        int slots[4];
        int c = 1;
        if (const int f = forcedFor (note); f >= 0) slots[0] = f;
        else c = choose (note, vel, slots);
        if (c == 0) return;
        const double stepSamples = arpRateBeats (p.ratchetRate) * 60.0 / bpm * sr;
        for (int k = 0; k < c; ++k)
        {
            const int hum = p.rndTimingMs > 0 ? (int) (rng.uni() * p.rndTimingMs * 0.001 * sr) : 0;
            if (hum > 0 && k == 0 && ! legatoFallback) schedule (hum, note, vel, gate, slots[k]);
            else startVoice (note, vel, gate, slots[k], legatoFallback);
            // ratchets: extra hits of the same note (new slot each time unless Change Every holds it)
            if (! p.arpOn && p.ratchetChance > 0 && rng.uni() < p.ratchetChance && k == 0)
                for (int r = 1; r < std::clamp (p.ratchetCount, 2, 8); ++r)
                    schedule ((int) (r * stepSamples) + hum, note, vel * (1.0f - 0.12f * r), gate < 0 ? (int) (stepSamples * 0.9) : gate, -1);
        }
    }

    void startVoice (int note, float vel, int gate, int slot, bool legato = false)
    {
        if (slot < 0) return;
        const Sample* smp = samples[slot].load (std::memory_order_acquire);
        if (! smp || smp->frames < 16) return;
        const SlotParams& sp = p.slot[slot];
        lastSlot.store (slot, std::memory_order_relaxed);
        slotHits[slot].fetch_add (1, std::memory_order_relaxed);
        totalHits.fetch_add (1, std::memory_order_relaxed);
        // pitch
        const double rootNote = sp.rootOverride >= 0 ? sp.rootOverride : (p.roundRoot ? std::round (smp->root) : smp->root);
        double semis = p.keyTrack ? (note - rootNote) : 0.0;
        semis += sp.tune + p.transpose;
        if (p.rndPitchCents > 0) semis += rng.bi() * p.rndPitchCents / 100.0;
        if (p.rndOctChance > 0 && rng.uni() < p.rndOctChance)
        {
            switch (p.octRange)
            {
                case 0: semis += rng.uni() < 0.5f ? -12 : 12; break;
                case 1: semis += 12.0 * (rng.below (4) < 2 ? -(1 + rng.below (2)) : (1 + rng.below (2))); break;
                case 2: semis += 12; break;
                case 3: semis += 12.0 * (1 + rng.below (2)); break;
                default: semis -= 12; break;
            }
        }
        const double inc = semisToRatio (semis) * smp->rate / sr;
        const bool mono = p.voiceMode == 1 || p.voiceMode == 2;
        Voice* v = nullptr;
        if (mono)
        {
            for (auto& x : voices) if (x.active && ! x.released) { v = &x; break; }
            if (v && (p.voiceMode == 2 || legato) && v->smp == smp)
            {   // legato: glide the running voice
                v->targetInc = inc; v->note = note; v->gateLeft = gate; return;
            }
            for (auto& x : voices) if (x.active && &x != v) { x.released = true; x.amp.release(); }
        }
        if (! v || ! mono) v = allocVoice (note);
        const bool glideFromOld = mono && v->active && p.glide > 0.001f;
        const double oldInc = v->inc;
        Voice& o = *v;
        o.active = true; o.released = false; o.smp = smp; o.slot = slot; o.note = note; o.wait = 0; o.age = 0; o.id = ++voiceId;
        o.gateLeft = gate;
        const bool rev = sp.reverse != (p.rndReverse > 0 && rng.uni() < p.rndReverse);
        o.dir = rev ? -1 : 1;
        float start = std::clamp (sp.start + (p.rndStart > 0 ? rng.uni() * p.rndStart * 0.5f : 0.0f), 0.0f, 0.95f);
        o.pos = rev ? (smp->frames - 2) * (1.0 - start) : start * (smp->frames - 2);
        o.targetInc = inc;
        float glideAmt = p.glide + (p.rndGlide > 0 ? rng.uni() * p.rndGlide * 0.3f : 0.0f);
        o.inc = glideFromOld ? oldInc : inc;
        if (! glideFromOld && glideAmt > 0.001f && p.rndGlide > 0 && rng.uni() < p.rndGlide) o.inc = inc * semisToRatio (rng.uni() < 0.5f ? -12 : -5);  // random scoop-in
        o.glideCoef = glideAmt > 0.001f ? 1.0 - std::exp (-1.0 / (glideAmt * sr * 0.3)) : 1.0;
        // level / pan
        const float velG = 1.0f - p.velAmount + p.velAmount * vel;
        float lvl = sp.gain * velG;
        if (p.rndLevel > 0) lvl *= 1.0f - rng.uni() * p.rndLevel * 0.7f;
        float pan = std::clamp (sp.pan + (p.rndPan > 0 ? rng.bi() * p.rndPan : 0.0f), -1.0f, 1.0f);
        const float a = 0.5f * (pan + 1.0f);
        o.gl = lvl * std::sqrt (2.0f * (1.0f - a)) * 0.6f;
        o.gr = lvl * std::sqrt (2.0f * a) * 0.6f;
        o.vel = vel;
        // envelopes
        const float att = p.attack * (1.0f + (p.rndAttack > 0 ? rng.uni() * p.rndAttack * 8.0f : 0.0f));
        const float dec = p.decay * (1.0f + (p.rndDecay > 0 ? rng.bi() * p.rndDecay * 0.8f : 0.0f));
        o.amp.set (att, std::max (0.01f, dec), p.voiceMode == 3 ? 0.0f : p.sustain, p.release, sr);
        if (p.voiceMode == 3) o.amp.set (att, std::max (0.01f, dec) * 4.0f, 0.0f, p.release, sr);
        o.amp.v = glideFromOld ? o.amp.v : 0.0f; o.amp.gate();
        o.fenv.set (p.filterAttack, p.filterDecay, 0.0f, p.filterDecay, sr); o.fenv.v = 0; o.fenv.gate();
        o.cutMul = (p.rndFilter > 0 ? semisToRatio (rng.bi() * p.rndFilter * 36.0) : 1.0f) * semisToRatio (p.filterKey * (note - 60) + p.filterVel * (vel - 0.7f) * 24.0);
        o.crushSend = p.rndCrush > 0 && rng.uni() < p.rndCrush ? 1.0f : 0.0f;
        o.fadeIn = p.startFade > 0 ? 0.0f : 1.0f;
        o.fadeInc = (float) (1.0 / std::max (1.0, p.startFade * sr));
        if (! glideFromOld) o.flt.reset();
        if (p.rndDelaySend > 0 && rng.uni() < p.rndDelaySend) delayBoost = 1.0f;
    }

    Voice* allocVoice (int)
    {
        const int maxV = std::clamp (p.polyphony, 1, kVoices);
        int active = 0; for (auto& v : voices) active += v.active ? 1 : 0;
        for (auto& v : voices) if (! v.active) { if (active < maxV) return &v; break; }
        // steal: prefer released, then oldest
        Voice* best = nullptr;
        for (auto& v : voices) if (v.active && v.released && (! best || v.age > best->age)) best = &v;
        if (! best) for (auto& v : voices) if (v.active && (! best || v.age > best->age)) best = &v;
        if (! best) best = &voices[0];
        return best;
    }

    float ctrlCut = 18000, ctrlVib = 0;
    float delayBoost = 0;
    void controlUpdate (float lfo, float vib)
    {
        ctrlCut = (float) (p.cutoff * semisToRatio (p.lfoCutoff * lfo * 36.0 + mod * 24.0));
        // vibrato fades in after Vib Delay (approximation: depth scales with mod wheel too)
        ctrlVib = vib * (p.vibDepth + mod * 0.3f) * 0.5f;     // semitones
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const Expr& x = expr[v.note & 127];
            const float semis = x.bend + vib * x.press * 0.7f;
            v.exprMul = semis != 0.0f ? semisToRatio (semis) : 1.0;
            if (p.filterType == 0) continue;
            const float e = v.fenv.v;
            const double fc = ctrlCut * (x.slide != 0.0f ? semisToRatio (x.slide * 30.0) : 1.0) * v.cutMul * semisToRatio (p.filterEnv * e * 60.0);
            v.flt.set (fc, p.resonance, sr);
        }
    }

    void renderVoice (Voice& v, float& ol, float& orr)
    {
        const Sample& s = *v.smp;
        if (v.inc != v.targetInc) v.inc += (v.targetInc - v.inc) * v.glideCoef;
        const double vibMul = (ctrlVib != 0.0f && v.age > (int) (p.vibDelay * sr)) ? semisToRatio (ctrlVib) : 1.0;
        const double bendMul = bend != 0.0f ? semisToRatio (bend * p.bendRange) : 1.0;
        const int i0 = (int) v.pos;
        if (i0 < 0 || i0 >= s.frames - 1) { v.active = false; return; }
        const float fr = (float) (v.pos - i0);
        float l = s.L[(size_t) i0] + (s.L[(size_t) i0 + 1] - s.L[(size_t) i0]) * fr;
        float r = s.R[(size_t) i0] + (s.R[(size_t) i0 + 1] - s.R[(size_t) i0]) * fr;
        v.pos += v.inc * vibMul * bendMul * v.exprMul * v.dir;
        ++v.age;
        if (v.gateLeft > 0 && --v.gateLeft == 0 && ! v.released) { v.released = true; v.amp.release(); v.fenv.release(); }
        const float env = v.amp.tick();
        v.fenv.tick();
        if (v.amp.st == Adsr::Idle) { v.active = false; return; }
        if (v.fadeIn < 1.0f) { v.fadeIn = std::min (1.0f, v.fadeIn + v.fadeInc); l *= v.fadeIn; r *= v.fadeIn; }
        if (p.filterType > 0)
        {
            if (p.filterDrive > 0) { const float g = 1.0f + p.filterDrive * 6.0f; l = sp::dsp::fastTanh (l * g) / std::sqrt (g); r = sp::dsp::fastTanh (r * g) / std::sqrt (g); }
            v.flt.process (p.filterType, l, r);
        }
        if (v.crushSend > 0) { const float q = 12.0f; l = std::round (l * q) / q; r = std::round (r * q) / q; }
        ol += l * env * v.gl;
        orr += r * env * v.gr;
    }

    // ------------------------------------------------ fx
    void updateFx()
    {
        drive.set (p.driveType == 1 ? 0 : 0, p.driveType, p.driveType, p.driveAmt, p.driveAmt, p.driveTone, 0.0, p.driveAmt > 0.001f ? p.driveMix : 0.0, 800.0);
        crusher.set (p.crushBits, p.crushMix);
        lofi.set (p.crushRate, p.crushMix, sr);
        double dly = 0.015, width = 0.004, fb = p.chorusFeedback; int voicesN = 2;
        switch (p.chorusMode)
        {
            case 1: dly = 0.012; width = 0.006; voicesN = 3; break;
            case 2: dly = 0.0015; width = 0.003; fb = 0.3 + 0.6 * p.chorusFeedback; voicesN = 1; break;
            case 3: dly = 0.004; width = 0.003; voicesN = 1; break;
            case 4: dly = 0.025; width = 0.0015; voicesN = 2; break;
            default: break;
        }
        chorus.set (dly, p.chorusRate, width * (0.3 + p.chorusDepth), fb, p.chorusMode == 3 ? (p.chorusMix > 0 ? 1.0 : 0.0) : p.chorusMix * 0.6, 0.5, p.chorusWidth, 0, voicesN);
        phaser.set (p.phaserCentre, p.phaserDepth, p.phaserFeedback, p.phaserRate, p.phaserMix, p.phaserPoles);
        double t = p.delaySync ? delayTimeBeats (p.delayTime) * 60.0 / bpm : p.delayMs * 0.001;
        t = std::clamp (t, 0.01, 4.0);
        const double tR = p.delayPingPong ? std::min (4.0, t * 1.5) : t * (1.0 + 0.25 * p.delaySpread);
        const float mixPct = std::min (100.0f, (p.delayMix + delayBoost * 0.35f) * 100.0f);
        delay.set (t, tR, p.delayFeedback, p.delayFeedback, mixPct, mixPct);
        delayBoost *= 0.98f;
        delayLp = (float) (1.0 - std::exp (-2.0 * kPi * (500.0 * std::pow (2.0, p.delayTone * 5.0)) / sr));
        reverb.set (p.revSize, p.revMix, p.revDamp, p.revBright, p.revWidth, p.revPre);
        hpA = (float) (1.0 - std::exp (-2.0 * kPi * std::clamp ((double) p.lowCut, 10.0, 2000.0) / sr));
        lpA = (float) (1.0 - std::exp (-2.0 * kPi * std::clamp ((double) p.highCut, 500.0, 20000.0) / sr));
        limiter.set (-0.5, 0.0);
    }
    void fx (float& l, float& r)
    {
        l *= p.level; r *= p.level;
        if (p.driveAmt > 0.001f) drive.process (l, r);
        if (p.crushMix > 0.001f) { crusher.process (l, r); lofi.process (l, r); }
        if (p.chorusMix > 0.001f) chorus.process (l, r);
        if (p.phaserMix > 0.001f) phaser.process (l, r);
        if (p.delayMix > 0.001f || delayBoost > 0.01f)
        {
            // ping-pong: mono in, right side lands half a beat later than the left
            float dl = l, dr = r;
            if (p.delayPingPong) { const float m = 0.5f * (l + r); dl = m; dr = m; }
            dlpL += (dl - dlpL) * delayLp; dlpR += (dr - dlpR) * delayLp;
            float wl = dlpL, wr = dlpR;
            delay.process (wl, wr);
            l += wl - dlpL; r += wr - dlpR;
        }
        if (p.revMix > 0.001f) reverb.process (l, r);
        // width
        if (p.width != 1.0f) { const float m = 0.5f * (l + r), s = 0.5f * (l - r) * p.width; l = m + s; r = m - s; }
        // low / high cut
        eqL.hl += (l - eqL.hl) * hpA; eqR.hl += (r - eqR.hl) * hpA;
        if (p.lowCut > 21) { l -= (float) eqL.hl; r -= (float) eqR.hl; }
        eqL.lp1 += (l - eqL.lp1) * lpA; eqR.lp1 += (r - eqR.lp1) * lpA;
        if (p.highCut < 19900) { l = (float) eqL.lp1; r = (float) eqR.lp1; }
        const float g = dbToGain (p.outDb);
        l *= g; r *= g;
        if (p.limiter) limiter.process (l, r);
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0; }
        if (std::fabs (l) < 1e-15f) l = 0;
        if (std::fabs (r) < 1e-15f) r = 0;
    }
};

} // namespace cs
