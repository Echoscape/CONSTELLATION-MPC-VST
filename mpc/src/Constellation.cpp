// CONSTELLATION for the MPC (standalone) by ECHOSCAPE - one-shot randomiser instrument.
//
// Eight slots of one-shots. Play melodies and every note (or every beat, bar, chord...) picks a different
// slot, with per-note variation, a 16-step arpeggiator and a full FX chain. Sounds come from:
//   * 32 built-in ECHOSCAPE one-shots, synthesised when the plugin opens;
//   * WAVs at the root of an MPC drive in:  Constellation Samples/   One Shots/   Samples/   (sub-folders fine)
//   * the sample pools of saved MPC projects ("<project>_[ProjectData]" folders next to each .xpj).
// Loading and root-note detection run on a background thread, never in process().

#include "mpc_plugin.h"
#include "dsp/mpe.h"
#include "dsp/wav.h"
#include "core/Engine.h"
#include "core/Library.h"
#include "PresetLib.h"
#include "mpce_pads.h"
#include "Vis.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <dirent.h>
#include <map>
#include <memory>
#include <mutex>
#include <sys/stat.h>
#include <thread>

using namespace cs;

namespace {

constexpr int kMaxSounds = 4095;
const char* const kNotes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
std::string noteName (float midi) { const int m = (int) std::lround (midi); return std::string (kNotes[((m % 12) + 12) % 12]) + std::to_string (m / 12 - 2); }   // MPC convention: 60 = C3

struct Entry { std::string path, name, source; int cat = catOther; float root = -1; };

// one sample root: category from the organiser's index, else from the first folder, else from the names
void scanRoot (const std::string& root, const std::string& source, std::vector<Entry>& out, bool useFolders = true)
{
    const auto index = readIndex (root);
    struct Dir { std::string full, rel; int depth; };
    std::vector<Dir> stack { { root, std::string(), 0 } };
    while (! stack.empty())
    {
        const Dir cur = stack.back(); stack.pop_back();
        if (cur.depth > 6 || (int) out.size() >= kMaxSounds) continue;
        DIR* d = opendir (cur.full.c_str());
        if (! d) continue;
        std::vector<std::string> files, dirs;
        while (dirent* e = readdir (d))
        {
            const std::string n = e->d_name;
            if (n.empty() || n[0] == '.' || n == "__MACOSX") continue;
            const std::string full = cur.full + "/" + n;
            struct stat st {};
            if (stat (full.c_str(), &st) != 0) continue;
            if (S_ISDIR (st.st_mode)) dirs.push_back (n);
            else
            {
                const std::string ln = plib::lower (n);
                if (ln.size() > 4 && ln.compare (ln.size() - 4, 4, ".wav") == 0) files.push_back (n);
            }
        }
        closedir (d);
        std::sort (files.begin(), files.end(), plib::lessCI);
        std::sort (dirs.begin(), dirs.end(), plib::lessCI);
        for (auto& f : files)
        {
            if ((int) out.size() >= kMaxSounds) break;
            const std::string rel = cur.rel.empty() ? f : cur.rel + "/" + f;
            Entry e { cur.full + "/" + f, plib::stem (f), source };
            auto it = index.find (lowerStr (rel));
            int c = -1;
            if (it != index.end()) { c = it->second.category; e.root = it->second.root; }
            if (c < 0 && useFolders && ! cur.rel.empty()) c = categoryFromFolder (cur.rel.substr (0, cur.rel.find ('/')));
            if (c < 0) c = categoryFromText (e.name);
            if (c < 0 && ! cur.rel.empty()) c = categoryFromText (cur.rel);
            e.cat = c < 0 ? catOther : c;
            out.push_back (e);
        }
        for (auto it = dirs.rbegin(); it != dirs.rend(); ++it)
            stack.push_back ({ cur.full + "/" + *it, cur.rel.empty() ? *it : cur.rel + "/" + *it, cur.depth + 1 });
    }
}

void findProjectPools (const std::string& dir, std::vector<std::pair<std::string, std::string>>& pools, int depth = 0)
{
    if (depth > 3 || pools.size() > 256) return;
    DIR* d = opendir (dir.c_str());
    if (! d) return;
    std::vector<std::string> dirs;
    while (dirent* e = readdir (d))
    {
        const std::string n = e->d_name;
        if (n.empty() || n[0] == '.' || n == "VST2 Plugins" || n == "__MACOSX") continue;
        const std::string full = dir + "/" + n;
        struct stat st {};
        if (stat (full.c_str(), &st) != 0 || ! S_ISDIR (st.st_mode)) continue;
        const std::string tag = "_[ProjectData]";
        if (n.size() > tag.size() && n.compare (n.size() - tag.size(), tag.size(), tag) == 0) pools.push_back ({ full, n.substr (0, n.size() - tag.size()) });
        else dirs.push_back (full);
    }
    closedir (d);
    std::sort (dirs.begin(), dirs.end(), plib::lessCI);
    for (auto& s : dirs) findProjectPools (s, pools, depth + 1);
}

struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

// v1.2: FX presets (one knob per FX page). Entry 0 is "Manual": picking it changes nothing.
struct FxPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
const std::vector<std::vector<FxPreset>>& fxPresets()
{
    static const std::vector<std::vector<FxPreset>> v = {
        { { "Manual", {} },
          { "Clean", { { "Drive", 0 }, { "Crush Mix", 0 } } },
          { "Warm Tube", { { "Drive", 30 }, { "Drive Type", 3 }, { "Drive Tone", 60 }, { "Drive Mix", 100 }, { "Crush Mix", 0 } } },
          { "Hard Clip", { { "Drive", 45 }, { "Drive Type", 1 }, { "Drive Tone", 70 }, { "Drive Mix", 80 }, { "Crush Mix", 0 } } },
          { "Wavefold", { { "Drive", 50 }, { "Drive Type", 2 }, { "Drive Tone", 55 }, { "Drive Mix", 70 }, { "Crush Mix", 0 } } },
          { "Bitcrush 8", { { "Drive", 10 }, { "Drive Type", 0 }, { "Crush Bits", 8 }, { "Crush Rate", 22050 }, { "Crush Mix", 60 } } },
          { "Game Boy", { { "Drive", 0 }, { "Crush Bits", 4 }, { "Crush Rate", 11025 }, { "Crush Mix", 70 } } },
          { "Lo-fi Crunch", { { "Drive", 25 }, { "Drive Type", 3 }, { "Drive Tone", 40 }, { "Drive Mix", 100 }, { "Crush Bits", 10 }, { "Crush Rate", 16000 }, { "Crush Mix", 35 } } },
          { "Blown Out", { { "Drive", 80 }, { "Drive Type", 2 }, { "Drive Tone", 80 }, { "Drive Mix", 100 }, { "Crush Bits", 12 }, { "Crush Mix", 25 } } } },
        { { "Manual", {} },
          { "Off", { { "Chorus Mix", 0 } } },
          { "Classic", { { "Chorus Mode", 0 }, { "Chorus Rate", 0.6f }, { "Chorus Depth", 40 }, { "Chorus Fdbk", 0 }, { "Chorus Mix", 35 }, { "Chorus Width", 80 } } },
          { "Ensemble", { { "Chorus Mode", 1 }, { "Chorus Rate", 0.4f }, { "Chorus Depth", 55 }, { "Chorus Fdbk", 0 }, { "Chorus Mix", 45 }, { "Chorus Width", 100 } } },
          { "Jet Flanger", { { "Chorus Mode", 2 }, { "Chorus Rate", 0.15f }, { "Chorus Depth", 70 }, { "Chorus Fdbk", 70 }, { "Chorus Mix", 50 }, { "Chorus Width", 80 } } },
          { "Tape Wobble", { { "Chorus Mode", 3 }, { "Chorus Rate", 5.5f }, { "Chorus Depth", 25 }, { "Chorus Fdbk", 0 }, { "Chorus Mix", 100 }, { "Chorus Width", 60 } } },
          { "Wide Double", { { "Chorus Mode", 4 }, { "Chorus Rate", 0.3f }, { "Chorus Depth", 30 }, { "Chorus Fdbk", 0 }, { "Chorus Mix", 40 }, { "Chorus Width", 100 } } },
          { "Slow Shimmer", { { "Chorus Mode", 1 }, { "Chorus Rate", 0.08f }, { "Chorus Depth", 80 }, { "Chorus Fdbk", 20 }, { "Chorus Mix", 40 }, { "Chorus Width", 100 } } } },
        { { "Manual", {} },
          { "Off", { { "Phaser Mix", 0 } } },
          { "Classic", { { "Phaser Rate", 0.3f }, { "Phaser Depth", 50 }, { "Phaser Fdbk", 30 }, { "Phaser Center", 900 }, { "Phaser Poles", 2 }, { "Phaser Mix", 40 } } },
          { "Slow Sweep", { { "Phaser Rate", 0.08f }, { "Phaser Depth", 80 }, { "Phaser Fdbk", 50 }, { "Phaser Center", 600 }, { "Phaser Poles", 3 }, { "Phaser Mix", 50 } } },
          { "Fast Swirl", { { "Phaser Rate", 3 }, { "Phaser Depth", 60 }, { "Phaser Fdbk", 40 }, { "Phaser Center", 1500 }, { "Phaser Poles", 1 }, { "Phaser Mix", 40 } } },
          { "Deep Notch", { { "Phaser Rate", 0.2f }, { "Phaser Depth", 90 }, { "Phaser Fdbk", -70 }, { "Phaser Center", 700 }, { "Phaser Poles", 4 }, { "Phaser Mix", 60 } } },
          { "Laser", { { "Phaser Rate", 6 }, { "Phaser Depth", 40 }, { "Phaser Fdbk", 80 }, { "Phaser Center", 2500 }, { "Phaser Poles", 2 }, { "Phaser Mix", 35 } } } },
        { { "Manual", {} },
          { "Off", { { "Delay Mix", 0 } } },
          { "1/8 Ping-Pong", { { "Delay Sync", 1 }, { "Delay Time", 5 }, { "Delay Fdbk", 35 }, { "Delay Tone", 60 }, { "Delay Ping-Pong", 1 }, { "Delay Spread", 40 }, { "Delay Mix", 22 } } },
          { "Dotted 8th", { { "Delay Sync", 1 }, { "Delay Time", 6 }, { "Delay Fdbk", 40 }, { "Delay Tone", 55 }, { "Delay Ping-Pong", 0 }, { "Delay Spread", 30 }, { "Delay Mix", 25 } } },
          { "Quarter Echo", { { "Delay Sync", 1 }, { "Delay Time", 8 }, { "Delay Fdbk", 45 }, { "Delay Tone", 50 }, { "Delay Ping-Pong", 0 }, { "Delay Spread", 20 }, { "Delay Mix", 22 } } },
          { "Slapback", { { "Delay Sync", 0 }, { "Delay Ms", 90 }, { "Delay Fdbk", 10 }, { "Delay Tone", 70 }, { "Delay Ping-Pong", 0 }, { "Delay Spread", 10 }, { "Delay Mix", 25 } } },
          { "Chip Echo", { { "Delay Sync", 1 }, { "Delay Time", 2 }, { "Delay Fdbk", 55 }, { "Delay Tone", 80 }, { "Delay Ping-Pong", 1 }, { "Delay Spread", 60 }, { "Delay Mix", 20 } } },
          { "Dub Throw", { { "Delay Sync", 1 }, { "Delay Time", 8 }, { "Delay Fdbk", 75 }, { "Delay Tone", 30 }, { "Delay Ping-Pong", 1 }, { "Delay Spread", 50 }, { "Delay Mix", 30 } } },
          { "Tape Wash", { { "Delay Sync", 1 }, { "Delay Time", 7 }, { "Delay Fdbk", 65 }, { "Delay Tone", 25 }, { "Delay Ping-Pong", 1 }, { "Delay Spread", 70 }, { "Delay Mix", 28 } } } },
        { { "Manual", {} },
          { "Off", { { "Reverb Mix", 0 } } },
          { "Room", { { "Reverb Size", 1.2f }, { "Reverb Damp", 40 }, { "Reverb Bright", 55 }, { "Reverb Pre", 10 }, { "Reverb Width", 80 }, { "Reverb Mix", 18 } } },
          { "Hall", { { "Reverb Size", 4 }, { "Reverb Damp", 30 }, { "Reverb Bright", 60 }, { "Reverb Pre", 30 }, { "Reverb Width", 100 }, { "Reverb Mix", 28 } } },
          { "Plate", { { "Reverb Size", 2.2f }, { "Reverb Damp", 15 }, { "Reverb Bright", 80 }, { "Reverb Pre", 15 }, { "Reverb Width", 100 }, { "Reverb Mix", 24 } } },
          { "Cathedral", { { "Reverb Size", 10 }, { "Reverb Damp", 25 }, { "Reverb Bright", 55 }, { "Reverb Pre", 60 }, { "Reverb Width", 100 }, { "Reverb Mix", 40 } } },
          { "Galaxy Space", { { "Reverb Size", 14 }, { "Reverb Damp", 10 }, { "Reverb Bright", 85 }, { "Reverb Pre", 80 }, { "Reverb Width", 100 }, { "Reverb Mix", 45 } } },
          { "Lo-fi Small", { { "Reverb Size", 0.6f }, { "Reverb Damp", 70 }, { "Reverb Bright", 30 }, { "Reverb Pre", 5 }, { "Reverb Width", 50 }, { "Reverb Mix", 20 } } } } };
    return v;
}
const char* const kFxPresetParam[5] = { "Drive Preset", "Chorus Preset", "Phaser Preset", "Delay Preset", "Reverb Preset" };

// v1.2: mod matrix
constexpr int kModSlots = 8;
const std::vector<std::string>& modSourceNames()
{ static const std::vector<std::string> v = { "Off", "LFO A", "LFO B", "Velocity", "Mod Wheel", "Random", "Arp Ramp", "Note", "Pitch Bend",
    "Pad Press", "Pad Left-Right", "Pad Up-Down" }; return v; }
enum ModSource { msOff, msLfoA, msLfoB, msVelocity, msWheel, msRandom, msArpRamp, msNote, msBend, msPadPress, msPadX, msPadY };
const std::vector<std::string>& modDestNames()
{
    static const std::vector<std::string> v = { "Cutoff", "Resonance", "Filter Env", "Filter Drive", "Attack", "Decay", "Release", "Level", "Glide",
        "Vibrato", "Tremolo", "Auto Pan", "Rnd Pitch", "Rnd Octave", "Change Chance", "Ratchet Chance", "Arp Gate", "Arp Swing", "Arp Accent",
        "Drive", "Drive Mix", "Crush Bits", "Crush Rate", "Crush Mix", "Chorus Rate", "Chorus Depth", "Chorus Mix", "Phaser Rate", "Phaser Depth",
        "Phaser Center", "Phaser Mix", "Delay Fdbk", "Delay Tone", "Delay Mix", "Reverb Size", "Reverb Mix", "Space", "Width", "Low Cut", "High Cut",
        "Output", "S1 Level", "S2 Level", "S3 Level", "S4 Level", "S5 Level", "S6 Level", "S7 Level", "S8 Level" };
    return v;
}

} // namespace

class Constellation : public mpc::Plugin
{
public:
    Constellation() : mpc::Plugin (makeInfo())
    {
        for (int i = 0; i < numBuiltIns(); ++i) builtIns.push_back (makeBuiltIn (i, 44100.0));
        // Preset first: projects restore parameters in index order, so a preset change lands before the rest
        pPreset = addParam (mpc::intParam ("preset", "Preset", 1, (int) presets().size(), 1));
        pDiceSlots = addParam (mpc::boolParam ("dice_slots", "Dice Slots", false));
        pDiceVar = addParam (mpc::boolParam ("dice_var", "Dice Variation", false));
        pDiceFx = addParam (mpc::boolParam ("dice_fx", "Dice FX", false));
        pDiceAll = addParam (mpc::boolParam ("dice_all", "Dice All", false));
        pDiceAmt = addParam (mpc::floatParam ("dice_amt", "Dice Amount", 0, 100, 60, "%", 0));
        pDiceSrc = addParam (mpc::choiceParam ("dice_src", "Dice Source", { "Everything", "Built-in", "My Samples", "Sample Pools" }, 0));
        // slots
        for (int s = 0; s < kSlots; ++s)
        {
            const std::string n = std::to_string (s + 1), S = "S" + n + " ";
            SlotIdx& x = slot[s];
            x.sound = addParam (mpc::intParam (keep ("s" + n + "_sound"), keep (S + "Sound"), 0, kMaxSounds, s < 4 ? s + 1 : 0));
            x.on = addParam (mpc::boolParam (keep ("s" + n + "_on"), keep (S + "On"), s < 4));
            x.weight = addParam (mpc::floatParam (keep ("s" + n + "_weight"), keep (S + "Weight"), 0, 100, 50, "%", 0));
            x.level = addParam (mpc::floatParam (keep ("s" + n + "_level"), keep (S + "Level"), -36, 6, 0, "dB", 1));
            x.pan = addParam (mpc::floatParam (keep ("s" + n + "_pan"), keep (S + "Pan"), -100, 100, 0, "", 0));
            x.tune = addParam (mpc::intParam (keep ("s" + n + "_tune"), keep (S + "Tune"), -24, 24, 0, "st"));
            x.fine = addParam (mpc::floatParam (keep ("s" + n + "_fine"), keep (S + "Fine"), -100, 100, 0, "ct", 0));
            x.root = addParam (mpc::intParam (keep ("s" + n + "_root"), keep (S + "Root"), 0, 108, 0));
            x.start = addParam (mpc::floatParam (keep ("s" + n + "_start"), keep (S + "Start"), 0, 90, 0, "%", 0));
            x.reverse = addParam (mpc::boolParam (keep ("s" + n + "_rev"), keep (S + "Reverse"), false));
            x.lock = addParam (mpc::boolParam (keep ("s" + n + "_lock"), keep (S + "Lock"), false));
            auto info = mpc::intParam (keep ("s" + n + "_info"), keep (S + "Info"), 0, 1, 0); info.automatable = false;
            x.info = addParam (info);
        }
        // pick
        pPickMode = addParam (mpc::choiceParam ("pick_mode", "Pick Mode", pickModeNames(), pmNoRepeat));
        pChange = addParam (mpc::choiceParam ("change_every", "Change Every", changeEveryNames(), ceNote));
        pStack = addParam (mpc::intParam ("stack", "Stack", 1, 4, 1));
        pChance = addParam (mpc::floatParam ("change_chance", "Change Chance", 0, 100, 100, "%", 0));
        pFreeze = addParam (mpc::boolParam ("freeze", "Freeze", false));
        // variation
        pRndPitch = addParam (mpc::floatParam ("rnd_pitch", "Rnd Pitch", 0, 100, 0, "ct", 0));
        pRndOct = addParam (mpc::floatParam ("rnd_oct", "Rnd Octave", 0, 100, 0, "%", 0));
        pOctRange = addParam (mpc::choiceParam ("oct_range", "Octave Range", octRangeNames(), 0));
        pRndLevel = addParam (mpc::floatParam ("rnd_level", "Rnd Level", 0, 100, 0, "%", 0));
        pRndPan = addParam (mpc::floatParam ("rnd_pan", "Rnd Pan", 0, 100, 0, "%", 0));
        pRndStart = addParam (mpc::floatParam ("rnd_start", "Rnd Start", 0, 100, 0, "%", 0));
        pRndRev = addParam (mpc::floatParam ("rnd_rev", "Rnd Reverse", 0, 100, 0, "%", 0));
        pRndFilter = addParam (mpc::floatParam ("rnd_filter", "Rnd Filter", 0, 100, 0, "%", 0));
        pRndAttack = addParam (mpc::floatParam ("rnd_attack", "Rnd Attack", 0, 100, 0, "%", 0));
        pRndDecay = addParam (mpc::floatParam ("rnd_decay", "Rnd Decay", 0, 100, 0, "%", 0));
        pRndTiming = addParam (mpc::floatParam ("rnd_timing", "Rnd Timing", 0, 60, 0, "ms", 0));
        pRatchetChance = addParam (mpc::floatParam ("ratchet_chance", "Ratchet Chance", 0, 100, 0, "%", 0));
        pRatchetRate = addParam (mpc::choiceParam ("ratchet_rate", "Ratchet Rate", arpRateNames(), 6));
        pRatchetCount = addParam (mpc::intParam ("ratchet_count", "Ratchet Count", 2, 8, 2));
        pRndDelay = addParam (mpc::floatParam ("rnd_delay", "Rnd Delay Throw", 0, 100, 0, "%", 0));
        pRndCrush = addParam (mpc::floatParam ("rnd_crush", "Rnd Crush", 0, 100, 0, "%", 0));
        pRndGlide = addParam (mpc::floatParam ("rnd_glide", "Rnd Glide", 0, 100, 0, "%", 0));
        // voice
        pVoiceMode = addParam (mpc::choiceParam ("voice_mode", "Voice Mode", voiceModeNames(), 0));
        pPoly = addParam (mpc::intParam ("polyphony", "Polyphony", 1, kVoices, 12));
        pGlide = addParam (mpc::floatParam ("glide", "Glide", 0, 1000, 0, "ms", 0, 0.5f));
        pAttack = addParam (mpc::floatParam ("attack", "Attack", 0, 2000, 2, "ms", 0, 0.4f));
        pDecay = addParam (mpc::floatParam ("decay", "Decay", 10, 8000, 1200, "ms", 0, 0.4f));
        pSustain = addParam (mpc::floatParam ("sustain", "Sustain", 0, 100, 100, "%", 0));
        pRelease = addParam (mpc::floatParam ("release", "Release", 5, 6000, 350, "ms", 0, 0.4f));
        pVel = addParam (mpc::floatParam ("velocity", "Velocity", 0, 100, 70, "%", 0));
        pTranspose = addParam (mpc::intParam ("transpose", "Transpose", -24, 24, 0, "st"));
        pBend = addParam (mpc::intParam ("bend_range", "Bend Range", 0, 24, 2, "st"));
        pKeyTrack = addParam (mpc::boolParam ("key_track", "Key Track", true));
        pStartFade = addParam (mpc::floatParam ("start_fade", "Start Fade", 0, 100, 0, "ms", 0));
        pLevel = addParam (mpc::floatParam ("level", "Level", -36, 6, -3, "dB", 1));
        // filter
        pFType = addParam (mpc::choiceParam ("filter_type", "Filter Type", filterTypeNames(), 1));
        pCutoff = addParam (mpc::logParam ("cutoff", "Cutoff", 40, 18000, 18000, "Hz", 0));
        pReso = addParam (mpc::floatParam ("resonance", "Resonance", 0, 100, 10, "%", 0));
        pFEnv = addParam (mpc::floatParam ("filter_env", "Filter Env", -100, 100, 0, "%", 0));
        pFAtt = addParam (mpc::floatParam ("filter_attack", "Filter Attack", 0, 2000, 1, "ms", 0, 0.4f));
        pFDec = addParam (mpc::floatParam ("filter_decay", "Filter Decay", 10, 5000, 300, "ms", 0, 0.4f));
        pFKey = addParam (mpc::floatParam ("filter_key", "Filter Key", 0, 100, 50, "%", 0));
        pFVel = addParam (mpc::floatParam ("filter_vel", "Filter Vel", 0, 100, 30, "%", 0));
        pFDrive = addParam (mpc::floatParam ("filter_drive", "Filter Drive", 0, 100, 0, "%", 0));
        // motion
        pLfoShape = addParam (mpc::choiceParam ("lfo_shape", "LFO Shape", lfoShapeNames(), 0));
        pLfoSync = addParam (mpc::choiceParam ("lfo_sync", "LFO Sync", syncRateNames(), 0));
        pLfoRate = addParam (mpc::logParam ("lfo_rate", "LFO Rate", 0.05f, 20, 2, "Hz", 2));
        pLfoCut = addParam (mpc::floatParam ("lfo_cutoff", "LFO > Cutoff", -100, 100, 0, "%", 0));
        pVib = addParam (mpc::floatParam ("vibrato", "Vibrato", 0, 100, 0, "%", 0));
        pVibRate = addParam (mpc::floatParam ("vib_rate", "Vib Rate", 0.5f, 12, 5.5f, "Hz", 1));
        pVibDelay = addParam (mpc::floatParam ("vib_delay", "Vib Delay", 0, 2000, 300, "ms", 0));
        pTrem = addParam (mpc::floatParam ("tremolo", "Tremolo", 0, 100, 0, "%", 0));
        pTremRate = addParam (mpc::floatParam ("trem_rate", "Trem Rate", 0.2f, 20, 4, "Hz", 1));
        pPan = addParam (mpc::floatParam ("auto_pan", "Auto Pan", 0, 100, 0, "%", 0));
        pPanRate = addParam (mpc::floatParam ("pan_rate", "Pan Rate", 0.05f, 10, 0.5f, "Hz", 2));
        // arp
        pArpOn = addParam (mpc::boolParam ("arp_on", "Arp On", false));
        pArpMode = addParam (mpc::choiceParam ("arp_mode", "Arp Mode", arpModeNames(), 0));
        pArpRate = addParam (mpc::choiceParam ("arp_rate", "Arp Rate", arpRateNames(), 6));
        pArpOct = addParam (mpc::intParam ("arp_oct", "Arp Octaves", 1, 4, 1));
        pArpGate = addParam (mpc::floatParam ("arp_gate", "Arp Gate", 5, 100, 60, "%", 0));
        pArpSwing = addParam (mpc::floatParam ("arp_swing", "Arp Swing", 0, 100, 0, "%", 0));
        pArpLatch = addParam (mpc::boolParam ("arp_latch", "Arp Latch", false));
        pArpSteps = addParam (mpc::intParam ("arp_steps", "Arp Steps", 1, kArpSteps, 16));
        pArpAccent = addParam (mpc::floatParam ("arp_accent", "Arp Accent", 0, 100, 30, "%", 0));
        pArpRatchet = addParam (mpc::intParam ("arp_ratchet", "Arp Ratchet", 2, 4, 2));
        pArpNewSlot = addParam (mpc::boolParam ("arp_new_slot", "Arp New Slot", true));
        for (int i = 0; i < kArpSteps; ++i)
            pArpStep[i] = addParam (mpc::choiceParam (keep ("arp_step_" + std::to_string (i + 1)), keep ("Arp Step " + std::to_string (i + 1)), arpStepNames(), asOn));
        // fx
        pDrive = addParam (mpc::floatParam ("drive", "Drive", 0, 100, 0, "%", 0));
        pDriveType = addParam (mpc::choiceParam ("drive_type", "Drive Type", driveTypeNames(), 0));
        pDriveTone = addParam (mpc::floatParam ("drive_tone", "Drive Tone", 0, 100, 70, "%", 0));
        pDriveMix = addParam (mpc::floatParam ("drive_mix", "Drive Mix", 0, 100, 100, "%", 0));
        pCrushBits = addParam (mpc::floatParam ("crush_bits", "Crush Bits", 2, 16, 8, "bit", 1));
        pCrushRate = addParam (mpc::logParam ("crush_rate", "Crush Rate", 1000, 44100, 11025, "Hz", 0));
        pCrushMix = addParam (mpc::floatParam ("crush_mix", "Crush Mix", 0, 100, 0, "%", 0));
        pChMode = addParam (mpc::choiceParam ("chorus_mode", "Chorus Mode", chorusModeNames(), 0));
        pChRate = addParam (mpc::floatParam ("chorus_rate", "Chorus Rate", 0.05f, 8, 0.6f, "Hz", 2));
        pChDepth = addParam (mpc::floatParam ("chorus_depth", "Chorus Depth", 0, 100, 40, "%", 0));
        pChFb = addParam (mpc::floatParam ("chorus_fb", "Chorus Fdbk", 0, 90, 0, "%", 0));
        pChMix = addParam (mpc::floatParam ("chorus_mix", "Chorus Mix", 0, 100, 0, "%", 0));
        pChWidth = addParam (mpc::floatParam ("chorus_width", "Chorus Width", 0, 100, 80, "%", 0));
        pPhRate = addParam (mpc::floatParam ("phaser_rate", "Phaser Rate", 0.02f, 8, 0.3f, "Hz", 2));
        pPhDepth = addParam (mpc::floatParam ("phaser_depth", "Phaser Depth", 0, 100, 50, "%", 0));
        pPhFb = addParam (mpc::floatParam ("phaser_fb", "Phaser Fdbk", -90, 90, 30, "%", 0));
        pPhCentre = addParam (mpc::logParam ("phaser_centre", "Phaser Center", 100, 8000, 900, "Hz", 0));
        pPhPoles = addParam (mpc::choiceParam ("phaser_poles", "Phaser Poles", { "2", "4", "6", "8", "12" }, 2));
        pPhMix = addParam (mpc::floatParam ("phaser_mix", "Phaser Mix", 0, 100, 0, "%", 0));
        pDlSync = addParam (mpc::boolParam ("delay_sync", "Delay Sync", true));
        pDlTime = addParam (mpc::choiceParam ("delay_time", "Delay Time", delayTimeNames(), 6));
        pDlMs = addParam (mpc::floatParam ("delay_ms", "Delay Ms", 10, 2000, 350, "ms", 0, 0.5f));
        pDlFb = addParam (mpc::floatParam ("delay_fb", "Delay Fdbk", 0, 92, 35, "%", 0));
        pDlTone = addParam (mpc::floatParam ("delay_tone", "Delay Tone", 0, 100, 60, "%", 0));
        pDlPing = addParam (mpc::boolParam ("delay_ping", "Delay Ping-Pong", true));
        pDlSpread = addParam (mpc::floatParam ("delay_spread", "Delay Spread", 0, 100, 30, "%", 0));
        pDlMix = addParam (mpc::floatParam ("delay_mix", "Delay Mix", 0, 100, 0, "%", 0));
        pRvSize = addParam (mpc::floatParam ("reverb_size", "Reverb Size", 0.3f, 15, 3, "s", 1, 0.5f));
        pRvDamp = addParam (mpc::floatParam ("reverb_damp", "Reverb Damp", 0, 95, 30, "%", 0));
        pRvBright = addParam (mpc::floatParam ("reverb_bright", "Reverb Bright", 0, 100, 60, "%", 0));
        pRvPre = addParam (mpc::floatParam ("reverb_pre", "Reverb Pre", 0, 250, 20, "ms", 0));
        pRvWidth = addParam (mpc::floatParam ("reverb_width", "Reverb Width", 0, 100, 100, "%", 0));
        pRvMix = addParam (mpc::floatParam ("reverb_mix", "Reverb Mix", 0, 100, 0, "%", 0));
        pSpace = addParam (mpc::floatParam ("space", "Space", 0, 100, 0, "%", 0));
        pWidth = addParam (mpc::floatParam ("width", "Width", 0, 200, 100, "%", 0));
        pLowCut = addParam (mpc::logParam ("low_cut", "Low Cut", 20, 1000, 20, "Hz", 0));
        pHighCut = addParam (mpc::logParam ("high_cut", "High Cut", 1000, 20000, 20000, "Hz", 0));
        pLimiter = addParam (mpc::boolParam ("limiter", "Limiter", true));
        pOut = addParam (mpc::floatParam ("output", "Output", -24, 12, 0, "dB", 1));
        // performance
        pStrip = addParam (mpc::floatParam ("xy_strip", "XY Strip", 0, 1, 0, "", 3));
        pStripPath = addParam (mpc::choiceParam ("strip_path", "Strip Path", { "Diagonal", "Cutoff", "Space", "Orbit" }, 0));
        // visuals (display only)
        auto vis = [&] (const std::string& id, const std::string& name, int steps)
        {
            std::vector<std::string> v; for (int i = 0; i < steps; ++i) v.push_back (std::to_string (i));
            auto p = mpc::choiceParam (keep (id), keep (name), v, 0); p.automatable = false; return addParam (p);
        };
        pVisSlot = vis ("vis_slot_1", "Vis Slot 1", 8);
        for (int s = 1; s < kSlots; ++s) vis ("vis_slot_" + std::to_string (s + 1), "Vis Slot " + std::to_string (s + 1), 8);
        pVisNow = vis ("vis_now", "Vis Now", kSlots + 1);
        pVisOrbit = vis ("vis_orbit", "Vis Orbit", 24);
        pVisArp = vis ("vis_arp", "Vis Arp", kArpSteps + 1);
        pVisOut = vis ("vis_out", "Vis Out", 16);
        pVisSpec = vis ("vis_spec_1", "Vis Spec 1", 12);
        for (int b = 1; b < vis::Spectrum::kBands; ++b) vis ("vis_spec_" + std::to_string (b + 1), "Vis Spec " + std::to_string (b + 1), 12);
        // v1.1: sound categories (added last so older projects keep their parameter order)
        for (int s = 0; s < kSlots; ++s)
            slotCat[s] = addParam (mpc::choiceParam (keep ("s" + std::to_string (s + 1) + "_category"), keep ("S" + std::to_string (s + 1) + " Category"), categoryNames(), 0));
        pDiceCat = addParam (mpc::choiceParam ("dice_category", "Dice Category", categoryNames(), 0));
        pFineTune = addParam (mpc::choiceParam ("fine_tune", "Fine Tune", { "Exact", "Semitone" }, 0));
        // v1.2 (added last so older projects keep their parameter order): FX presets, step sequencer, mod matrix
        static const char* const fxIds[5] = { "drive_preset", "chorus_preset", "phaser_preset", "delay_preset", "reverb_preset" };
        for (int f = 0; f < 5; ++f)
        {
            std::vector<std::string> names;
            for (const auto& fp : fxPresets()[(size_t) f]) names.push_back (fp.name);
            pFxPre[f] = addParam (mpc::choiceParam (fxIds[f], kFxPresetParam[f], names, 0));
        }
        pStepMode = addParam (mpc::choiceParam ("step_tap_mode", "Step Tap Mode", { "On / Off", "Cycle" }, 0));
        for (int i = 0; i < kArpSteps; ++i)
        {
            auto t = mpc::boolParam (keep ("step_tap_" + std::to_string (i + 1)), keep ("Step Tap " + std::to_string (i + 1)), false);
            t.automatable = false;
            pStepTap[i] = addParam (t);
        }
        for (int m = 0; m < kModSlots; ++m)
        {
            const std::string n = std::to_string (m + 1);
            pModSrc[m] = addParam (mpc::choiceParam (keep ("mod" + n + "_src"), keep ("Mod " + n + " Source"), modSourceNames(), 0));
            pModDst[m] = addParam (mpc::choiceParam (keep ("mod" + n + "_dst"), keep ("Mod " + n + " Dest"), modDestNames(), 0));
            pModAmt[m] = addParam (mpc::floatParam (keep ("mod" + n + "_amt"), keep ("Mod " + n + " Amount"), -100, 100, 0, "%", 0));
        }
        for (int l = 0; l < 2; ++l)
        {
            const std::string L = l == 0 ? "A" : "B", id = l == 0 ? "a" : "b";
            pMLfoShape[l] = addParam (mpc::choiceParam (keep ("mlfo_" + id + "_shape"), keep ("LFO " + L + " Shape"), lfoShapeNames(), 0));
            pMLfoSync[l] = addParam (mpc::choiceParam (keep ("mlfo_" + id + "_sync"), keep ("LFO " + L + " Sync"), syncRateNames(), 0));
            pMLfoRate[l] = addParam (mpc::logParam (keep ("mlfo_" + id + "_rate"), keep ("LFO " + L + " Rate"), 0.05f, 20, l == 0 ? 1.0f : 0.25f, "Hz", 2));
        }
        // the step blocks' display: frame = step type + 8 x (0 normal, 1 playing now, 2 past the pattern length)
        for (int i = 0; i < kArpSteps; ++i)
        {
            std::vector<std::string> v; for (int k = 0; k < 24; ++k) v.push_back (std::to_string (k));
            auto vp = mpc::choiceParam (keep ("vis_step_" + std::to_string (i + 1)), keep ("Vis Step " + std::to_string (i + 1)), v, 0);
            vp.automatable = false;
            pVisStep[i] = addParam (vp);
        }
        // v1.3 (added last so older projects keep their parameter order): what the drawn pages need, and the MPCe pads.
        // Presets leave everything from here on alone.
        firstPageParam = numParams();
        auto quiet = [&] (mpc::Param q) { q.automatable = false; return addParam (q); };
        auto tapSwitch = [&] (const std::string& id, const std::string& name) { return quiet (mpc::boolParam (keep (id), keep (name), false)); };
        for (int i = 0; i < kArpSteps; ++i) pTap[i] = pStepTap[i];
        for (int s = 0; s < kSlots; ++s) pTap[tStar + s] = tapSwitch ("star_tap_" + std::to_string (s + 1), "Star Tap " + std::to_string (s + 1));
        pTap[tPrev] = tapSwitch ("preset_prev", "Preset Back");
        pTap[tNext] = tapSwitch ("preset_next", "Preset Forward");
        static const char* const rolls[4] = { "Stars", "Drift", "Space", "Sky" };
        for (int r = 0; r < 4; ++r) pTap[tRoll + r] = tapSwitch ("roll_" + std::to_string (r + 1), std::string ("New ") + rolls[r]);
        pStarView = quiet (mpc::choiceParam ("star_view", "Star View", { "1", "2", "3", "4", "5", "6", "7", "8" }, 0));
        pSpaceView = quiet (mpc::choiceParam ("space_view", "Space View", { "Drive", "Chorus", "Phaser", "Delay", "Reverb", "Output" }, 4));
        pRoutePage = quiet (mpc::choiceParam ("route_page", "Route Page", { "1 to 4", "5 to 8" }, 0));
        pFigure = numParams();
        for (int s = 0; s < kSlots; ++s) vis ("vis_figure_" + std::to_string (s + 1), "Vis Figure " + std::to_string (s + 1), kCats);
        pLit = numParams();
        for (int s = 0; s < kSlots; ++s) vis ("vis_lit_" + std::to_string (s + 1), "Vis Lit " + std::to_string (s + 1), 2);
        pPortrait = vis ("vis_portrait", "Vis Portrait", kCats);
        pPortraitColour = vis ("vis_portrait_colour", "Vis Portrait Colour", kSlots * 2);
        pPadOn = addParam (mpc::boolParam ("pad_on", "MPCe Pads", false));
        pPadStyle = addParam (mpc::choiceParam ("pad_style", "Pad Style", { "Hit", "Slide" }, 0));
        static const char* const cornerId[4] = { "tl", "tr", "ll", "lr" };
        static const char* const cornerName[4] = { "Pad Top Left", "Pad Top Right", "Pad Low Left", "Pad Low Right" };
        for (int c = 0; c < 4; ++c)
            pPadStar[c] = addParam (mpc::choiceParam (keep (std::string ("pad_star_") + cornerId[c]), cornerName[c], cornerStarNames(), c + 1));
        for (int c = 0; c < 4; ++c) pPadPic[c] = vis (std::string ("vis_pad_") + cornerId[c], "Vis " + std::string (cornerName[c]), 1 + kSlots * kCats);
        pPadCorner = vis ("vis_pad_corner", "Vis Pad Corner", 6);           // 0 pads off, 1 nothing held, 2-5 the corner under the finger
        pPadX = quiet (mpc::floatParam ("vis_pad_x", "Vis Pad X", -100, 100, 0, "", 0));
        pPadY = quiet (mpc::floatParam ("vis_pad_y", "Vis Pad Y", -100, 100, 0, "", 0));
        pPadPress = quiet (mpc::floatParam ("vis_pad_press", "Vis Pad Press", 0, 100, 0, "%", 0));
        enableMpe();
        moved.reset (new std::atomic<bool>[(size_t) numParams()] {});
        told.reset (new Told[(size_t) numParams()]);

        for (const auto& d : modDestNames()) destParam.push_back (paramIndex (d));
        modOff.assign ((size_t) numParams(), 0.0f);
        for (int& v : stepMem) v = asOn;

        // the sound list starts with the built-ins; the worker adds the drive's WAVs and project pools
        for (int i = 0; i < numBuiltIns(); ++i) sounds.push_back ({ std::string(), builtInNames()[(size_t) i], "Built-in", builtInCategory (i), 60.0f });
        rebuildCategories();
        std::vector<float> init;
        for (int i = 0; i < numParams(); ++i) init.push_back (get (i));
        addProgram ("Init", init);
        applyPreset (0);
        // install the built-ins the first preset uses right away, so the first note already sounds
        for (int s = 0; s < kSlots; ++s) loadSlotLocked (s);
        fillParams();
        worker = std::thread ([this] { workerLoop(); });
        for (int i = 0; i < kTaps; ++i) tapValue[i].store (getBool (pTap[i]));
        for (int s = 0; s < kSlots; ++s) seenCat[s].store (getInt (slotCat[s]));
        screen = std::thread ([this] { screenLoop(); });
    }

    ~Constellation() override
    {
        { std::lock_guard<std::mutex> l (wakeMutex); quit = true; }
        wake.notify_all(); screenWake.notify_all();
        if (screen.joinable()) screen.join();
        if (worker.joinable()) worker.join();
    }

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        engine.prepare (sr);
        mpeIn.reset(); pads.reset(); for (int& n : padNote) n = -1;
        mOut[0].prepare (sr); mOut[1].prepare (sr); spec.prepare (sr); clock.prepare (sr);
    }
    void reset() override { engine.allNotesOff(); clock.holdFor (sr, 2.0); }

    void process (mpc::ProcessContext& ctx) override
    {
        if (ctx.numOutputs < 2) return;
        const int n = ctx.numFrames;
        float* L = ctx.outputs[0];
        float* R = ctx.outputs[1];
        for (int t : { pDiceSlots, pDiceVar, pDiceFx, pDiceAll }) if (getBool (t)) set (t, 0.0f);
        // dice and category picks only change parameters: done right here, between blocks, so they can never
        // interleave with a project save / restore (sample loading still happens on the worker)
        if (const int d = diceReq.exchange (0)) { doDice (d); poke(); }
        if (const uint32_t c = catReq.exchange (0)) { pickFromCategories (c); poke(); }
        if (const uint32_t f = fxReq.exchange (0)) applyFxPresets (f);
        if (const uint32_t t = tapReq.exchange (0)) doTaps (t);
        applyStrip();
        updatePads();
        const auto& t = ctx.transport;
        updateMod (n, t.valid && t.playing && t.ppqValid, t.ppqValid ? t.ppqPos : 0.0, (t.valid && t.tempoValid) ? t.bpm : 120.0);
        fillParams();
        engine.setTransport (t.valid && t.playing && t.ppqValid, t.ppqValid ? t.ppqPos : 0.0, (t.valid && t.tempoValid) ? t.bpm : 120.0);
        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const auto& ev = ctx.midi[e];
            const int at = std::clamp (ev.sampleOffset, 0, n);
            if (at > pos) { engine.process (L + pos, R + pos, at - pos); pos = at; }
            if (mpeIn.handle (ev)) { padMoved (ev.channel()); continue; }
            if (ev.isNoteOn()) { padDown (ev); engine.noteOn (ev.note(), ev.velocity() / 127.0f); lastVelocity = ev.velocity() / 127.0f; lastNote = (float) ev.note(); rndNow = rnd() * 2 - 1; }
            else if (ev.isNoteOff()) { padUp (ev); engine.noteOff (ev.note()); }
            else if (ev.status() == 0xD0) plainPress = ev.data[1] / 127.0f;
            else if (ev.isAllNotesOff()) engine.allNotesOff();
            else if (ev.isPitchBend()) { bendNow = (((ev.data[2] << 7) | ev.data[1]) - 8192) / 8192.0f; engine.pitchBend (bendNow); }
            else if (ev.isController() && ev.controller() == 1) { wheel = ev.controllerValue() / 127.0f; engine.modWheel (wheel); }
        }
        if (pos < n) engine.process (L + pos, R + pos, n - pos);
        for (int i = 0; i < n; ++i) { mOut[0].push (L[i]); mOut[1].push (R[i]); spec.push (L[i], R[i]); }
        if (clock.tick (n)) updateVisuals();
    }

    void parameterChanged (int index, float plain) override
    {
        // a project or program restore writes Preset first, then every other parameter: tap switches it moves are not taps
        if (index == pPreset && isEcho (index, plain)) return;
        if (index == pPreset && ! stepping) tapsFrom.store (nowMs() + 300);
        if (index == pPreset) { if (! applying) applyPreset ((int) std::lround (plain) - 1); return; }
        if (plain >= 0.5f)
        {
            if (index == pDiceSlots) { diceReq.fetch_or (1); return; }
            if (index == pDiceVar) { diceReq.fetch_or (2); return; }
            if (index == pDiceFx) { diceReq.fetch_or (4); return; }
            if (index == pDiceAll) { diceReq.fetch_or (8 | 1 | 2 | 4); return; }
        }
        for (int f = 0; f < 5; ++f) if (index == pFxPre[f]) { if (! applying && ! isEcho (index, plain)) fxReq.fetch_or (1u << f); return; }
        for (int i = 0; i < kTaps; ++i) if (index == pTap[i]) { tapped (i, plain >= 0.5f); return; }
        for (int s = 0; s < kSlots; ++s) if (index == slot[s].sound) { slotDirty.fetch_or (1u << s); poke(); return; }
        for (int s = 0; s < kSlots; ++s) if (index == slotCat[s]) { if (seenCat[s].exchange ((int) std::lround (plain)) != (int) std::lround (plain) && ! applying) catReq.fetch_or (1u << s); return; }
    }

    bool formatValue (int index, float plain, std::string& out) override
    {
        if (index == pPreset) { const int i = std::clamp ((int) std::lround (plain) - 1, 0, (int) presets().size() - 1); out = std::to_string (i + 1) + " " + presets()[(size_t) i].name; return true; }
        for (int s = 0; s < kSlots; ++s)
        {
            if (index == slot[s].sound) { out = soundLabel (globalIndex (s, (int) std::lround (plain))); return true; }
            if (index == slot[s].root) { const int v = (int) std::lround (plain); out = v == 0 ? "Auto" : noteName ((float) (v + 11)); return true; }
            if (index == slot[s].info) { std::lock_guard<std::mutex> l (infoMutex); out = info[s].empty() ? "-" : info[s]; return true; }
        }
#ifdef CONSTELLATION_MPC_SCREEN      // the MPC shows this text as it is; the desktop bridge adds the units itself
        const auto& p = param (index);
        if (p.kind != mpc::Param::Kind::Float || p.unit.empty()) return false;
        const bool ms = p.unit == "ms" && plain >= 999.5f, khz = p.unit == "Hz" && plain >= 999.5f;
        if (ms || khz) { char t[32]; std::snprintf (t, sizeof t, plain >= 9995.0f ? "%.0f %s" : "%.1f %s", plain / 1000.0, ms ? "s" : "kHz"); out = t; }
        else out = p.display (plain) + (p.unit == "%" ? "" : " ") + p.unit;
        return true;
#else
        return false;
#endif
    }

    // state: the file behind each slot, so a re-sorted drive still finds it
    void saveExtraState (std::vector<uint8_t>& out) override
    {
        std::lock_guard<std::mutex> l (workMutex);
        out.assign ({ 'C', 'S', 'T', '1' });
        for (int s = 0; s < kSlots; ++s)
        {
            const std::string path = slotPath[s];
            const uint32_t len = (uint32_t) path.size();
            out.insert (out.end(), (const uint8_t*) &len, (const uint8_t*) &len + 4);
            out.insert (out.end(), path.begin(), path.end());
        }
    }
    void loadExtraState (const uint8_t* d, size_t size) override
    {
        std::lock_guard<std::mutex> l (workMutex);
        clock.holdFor (sr, 2.0);
        presetReq.store (0); diceReq.store (0); catReq.store (0); diceGo.store (0); catGo.store (0); fxReq.store (0); tapReq.store (0);   // a restore wins over pending rolls
        for (int i = pFigure; i <= pPadPress; ++i) reshow (i);
        lastStrip = get (pStrip);                      // the restored Cutoff / Space win over the strip
        if (size < 4 || std::memcmp (d, "CST1", 4) != 0) return;
        size_t at = 4;
        for (int s = 0; s < kSlots; ++s)
        {
            uint32_t len = 0;
            if (at + 4 > size) break;
            std::memcpy (&len, d + at, 4); at += 4;
            if (at + len > size) break;
            pendingPath[s].assign ((const char*) d + at, len); at += len;
            if (! pendingPath[s].empty()) slotDirty.fetch_or (1u << s);
        }
        poke();
    }

    // the plugin's own changes: the value, and a note that the MPC has to be told (see "telling the MPC")
    void set (int i, float plain) { if (i >= 0 && i < numParams()) setNormalised (i, param (i).toNormalised (plain)); }
    void setNormalised (int i, float v)
    {
        if (i < 0 || i >= numParams()) return;
        const float before = getNormalised (i);
        mpc::Plugin::setNormalised (i, v);
        if (getNormalised (i) != before) reshow (i);
    }

    // for the offline tests
    int firstPage() const { return firstPageParam; }
    Engine& eng() { return engine; }
    int soundCount() { std::lock_guard<std::mutex> l (infoMutex); return (int) sounds.size(); }
    int catCount (int c) { return categorySize (c); }
    void waitIdle() { for (int i = 0; i < 200 && (slotDirty.load() || diceReq.load() || diceGo.load() || presetReq.load()); ++i) std::this_thread::sleep_for (std::chrono::milliseconds (10)); std::this_thread::sleep_for (std::chrono::milliseconds (60)); }
    int paramIndex (const std::string& name) { for (int i = 0; i < numParams(); ++i) if (param (i).name == name) return i; return -1; }
    int presetCount() { return (int) presets().size(); }
    std::string presetName (int i) { return presets()[(size_t) i].name; }
    std::vector<std::string> unresolvedNames()
    {
        std::vector<std::string> bad;
        for (const auto& p : presets()) for (const auto& kv : p.values) if (paramIndex (kv.first) < 0) bad.push_back (std::string (p.name) + ": " + kv.first);
        for (const auto& l : fxPresets()) for (const auto& p : l) for (const auto& kv : p.values) if (paramIndex (kv.first) < 0) bad.push_back (std::string ("FX ") + p.name + ": " + kv.first);
        for (size_t d = 0; d < destParam.size(); ++d) if (destParam[d] < 0) bad.push_back ("mod dest " + modDestNames()[d]);
        return bad;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "Constellation";
        info.vendor = "ECHOSCAPE";
        info.uniqueId = MPC_FOURCC ('E', 'C', 's', 't');
        info.version = 1300;
        info.isInstrument = true;
        info.numInputs = 0;
        info.numOutputs = 2;
        info.tailSamples = 44100 * 6;
        return info;
    }
    std::vector<std::unique_ptr<std::string>> strings;
    const char* keep (const std::string& s) { strings.push_back (std::make_unique<std::string> (s)); return strings.back()->c_str(); }

    struct SlotIdx { int sound, on, weight, level, pan, tune, fine, root, start, reverse, lock, info; };

    // ------------------------------------------------------------ presets
    static const std::vector<Preset>& presets()
    {
        // built-in sound numbers: 1 Star Pluck 2 Glass Bell 3 Chip Square 4 Chip Pulse 25 5 Chip Pulse 12 6 Chip Triangle 7 Kalimba
        // 8 Marimba 9 Music Box 10 Comet EP 11 Soft Keys 12 Vapor Stab 13 Hyper Pluck 14 Koto 15 Nylon 16 Vox Ah 17 Bass Pluck
        // 18 Sub Boop 19 Steel Pan 20 Nebula Bell 21 Celesta 22 Organ Blip 23 Brass Stab 24 Laser Zap 25 Sync Lead 26 Saturn Bell
        // 27 Wood Flute 28 Pixel Arp 29 Moon Harp 30 Quasar Chord 31 Dream Piano 32 Orbit Blip
        static const std::vector<Preset> p = {
            { "Galaxy Bells", { { "S1 Sound", 2 }, { "S2 Sound", 9 }, { "S3 Sound", 21 }, { "S4 Sound", 26 }, { "S5 Sound", 20 }, { "S6 Sound", 7 },
                                { "Pick Mode", pmNoRepeat }, { "Rnd Pitch", 6 }, { "Rnd Pan", 40 }, { "Reverb Mix", 32 }, { "Reverb Size", 5 }, { "Delay Mix", 18 } } },
            { "Chiptune Rush", { { "S1 Sound", 3 }, { "S2 Sound", 4 }, { "S3 Sound", 5 }, { "S4 Sound", 6 }, { "S5 Sound", 28 }, { "S6 Sound", 32 },
                                 { "Pick Mode", pmCycleUp }, { "Arp On", 1 }, { "Arp Mode", amTrill }, { "Arp Rate", 9 }, { "Arp Gate", 70 }, { "Arp Octaves", 2 },
                                 { "Release", 60 }, { "Delay Mix", 15 }, { "Delay Time", 2 }, { "Crush Mix", 25 }, { "Crush Bits", 8 } } },
            { "Hyperpop Sparkle", { { "S1 Sound", 13 }, { "S2 Sound", 1 }, { "S3 Sound", 21 }, { "S4 Sound", 32 }, { "S5 Sound", 25 }, { "S6 Sound", 4 }, { "S7 Sound", 2 }, { "S8 Sound", 28 },
                                    { "Pick Mode", pmShuffle }, { "Rnd Octave", 25 }, { "Octave Range", 2 }, { "Ratchet Chance", 15 }, { "Ratchet Rate", 9 }, { "Chorus Mix", 35 },
                                    { "Delay Mix", 22 }, { "Reverb Mix", 20 }, { "Drive", 18 } } },
            { "Slushwave Dream", { { "S1 Sound", 31 }, { "S2 Sound", 12 }, { "S3 Sound", 10 }, { "S4 Sound", 30 }, { "S5 Sound", 16 }, { "S6 Sound", 11 },
                                   { "Pick Mode", pmWeighted }, { "Change Every", ceChord }, { "Attack", 40 }, { "Release", 1600 }, { "Chorus Mix", 50 }, { "Chorus Mode", 1 },
                                   { "Reverb Mix", 45 }, { "Reverb Size", 9 }, { "Vibrato", 12 }, { "Low Cut", 60 }, { "High Cut", 9000 }, { "Rnd Pitch", 12 } } },
            { "PlugnB Keys", { { "S1 Sound", 10 }, { "S2 Sound", 31 }, { "S3 Sound", 9 }, { "S4 Sound", 11 }, { "S5 Sound", 26 },
                               { "Pick Mode", pmNoRepeat }, { "Change Every", ce2 }, { "Delay Mix", 25 }, { "Delay Time", 8 }, { "Reverb Mix", 28 }, { "Rnd Start", 10 },
                               { "Cutoff", 6000 }, { "Rnd Filter", 20 } } },
            { "Future R&B Pluck", { { "S1 Sound", 1 }, { "S2 Sound", 14 }, { "S3 Sound", 15 }, { "S4 Sound", 29 }, { "S5 Sound", 7 },
                                    { "Pick Mode", pmDrunk }, { "Filter Env", 45 }, { "Cutoff", 1800 }, { "Resonance", 25 }, { "Phaser Mix", 20 }, { "Delay Mix", 20 } } },
            { "K-pop Bright Arp", { { "S1 Sound", 13 }, { "S2 Sound", 21 }, { "S3 Sound", 9 }, { "S4 Sound", 28 }, { "S5 Sound", 3 },
                                    { "Arp On", 1 }, { "Arp Mode", amUpDown }, { "Arp Rate", 6 }, { "Arp Octaves", 2 }, { "Pick Mode", pmCycleUp }, { "Change Every", ceNote },
                                    { "Arp Step 4", asAccent }, { "Arp Step 8", asOctUp }, { "Arp Step 12", asAccent }, { "Arp Step 16", asRatchet }, { "Delay Mix", 16 }, { "Reverb Mix", 18 } } },
            { "Velocity Zones", { { "S1 Sound", 11 }, { "S2 Sound", 10 }, { "S3 Sound", 31 }, { "S4 Sound", 2 }, { "Pick Mode", pmVelZones }, { "Velocity", 85 }, { "Reverb Mix", 22 } } },
            { "Bar by Bar", { { "S1 Sound", 12 }, { "S2 Sound", 30 }, { "S3 Sound", 23 }, { "S4 Sound", 22 }, { "Pick Mode", pmCycleUp }, { "Change Every", ceBar },
                              { "Chorus Mix", 30 }, { "Reverb Mix", 24 } } },
            { "Lo-fi Toybox", { { "S1 Sound", 9 }, { "S2 Sound", 7 }, { "S3 Sound", 6 }, { "S4 Sound", 19 }, { "S5 Sound", 27 }, { "Pick Mode", pmRandom },
                                { "Crush Mix", 45 }, { "Crush Bits", 9 }, { "Crush Rate", 16000 }, { "Rnd Pitch", 20 }, { "Tremolo", 15 }, { "High Cut", 7000 }, { "Reverb Mix", 18 } } },
            { "Stacked Nebula", { { "S1 Sound", 20 }, { "S2 Sound", 12 }, { "S3 Sound", 2 }, { "S4 Sound", 16 }, { "S5 Sound", 26 }, { "Stack", 2 }, { "Pick Mode", pmShuffle },
                                  { "Attack", 15 }, { "Release", 2000 }, { "Reverb Mix", 40 }, { "Reverb Size", 8 }, { "Chorus Mix", 25 }, { "Level", -6 } } },
            { "Glitch Ratchets", { { "S1 Sound", 24 }, { "S2 Sound", 32 }, { "S3 Sound", 28 }, { "S4 Sound", 4 }, { "S5 Sound", 17 }, { "Pick Mode", pmRandom },
                                   { "Ratchet Chance", 40 }, { "Ratchet Rate", 9 }, { "Ratchet Count", 4 }, { "Rnd Reverse", 20 }, { "Rnd Delay Throw", 25 }, { "Delay Mix", 10 }, { "Rnd Crush", 15 } } },
            { "Init", {} },
            // v1.2: presets by instrument type (built-ins 33-48 are new: 33 808 Boom 34 808 Punch 35 808 Dirty 36 Sub Bass 37 Reese Bass
            // 38 Acid Bass 39 Chip Bass 40 Grand Piano 41 Lo-fi Piano 42 Toy Piano 43 Tubular Bell 44 Crystal Bell 45 Bright Pluck
            // 46 Chip Lead 47 Chip Arp Major 48 Chip Bell)
            { "Bass: Sub Deep", { { "S1 Sound", 36 }, { "S2 Sound", 18 }, { "Pick Mode", pmNoRepeat }, { "Voice Mode", 1 }, { "Glide", 40 },
                                  { "Release", 180 }, { "Cutoff", 2400 }, { "Limiter", 1 } } },
            { "Bass: Reese Rumble", { { "S1 Sound", 37 }, { "S2 Sound", 36 }, { "S2 Level", -8 }, { "Stack", 2 }, { "Voice Mode", 2 }, { "Glide", 60 },
                                      { "Cutoff", 1400 }, { "Resonance", 20 }, { "Drive", 25 }, { "Drive Type", 3 }, { "Width", 120 },
                                      { "Mod 1 Source", 1 }, { "Mod 1 Dest", 0 }, { "Mod 1 Amount", 22 }, { "LFO A Sync", 4 }, { "LFO A Shape", 1 } } },
            { "Bass: Acid Line", { { "S1 Sound", 38 }, { "S2 Sound", 17 }, { "Pick Mode", pmRandom }, { "Arp On", 1 }, { "Arp Mode", amUp }, { "Arp Rate", 6 },
                                   { "Arp Gate", 45 }, { "Filter Type", 1 }, { "Cutoff", 520 }, { "Resonance", 62 }, { "Filter Env", 55 }, { "Filter Decay", 220 },
                                   { "Rnd Filter", 30 }, { "Delay Mix", 14 }, { "Delay Time", 6 }, { "Arp Step 3", asAccent }, { "Arp Step 7", asOctUp },
                                   { "Arp Step 11", asAccent }, { "Arp Step 14", asTie }, { "Mod 1 Source", 6 }, { "Mod 1 Dest", 0 }, { "Mod 1 Amount", 18 } } },
            { "Bass: Pluck Groove", { { "S1 Sound", 17 }, { "S2 Sound", 18 }, { "S3 Sound", 39 }, { "Pick Mode", pmRandom }, { "Release", 120 },
                                      { "Filter Env", 30 }, { "Cutoff", 1800 }, { "Rnd Level", 20 }, { "Voice Mode", 1 } } },
            { "808: Boom Glide", { { "S1 Sound", 33 }, { "Voice Mode", 2 }, { "Glide", 120 }, { "Decay", 4000 }, { "Release", 500 }, { "Drive", 10 },
                                   { "Drive Type", 3 }, { "Low Cut", 25 }, { "Limiter", 1 } } },
            { "808: Punch Slide", { { "S1 Sound", 34 }, { "Voice Mode", 2 }, { "Glide", 70 }, { "Release", 250 }, { "Drive", 20 }, { "Drive Type", 1 },
                                    { "Low Cut", 28 }, { "Limiter", 1 } } },
            { "808: Dirty Trap", { { "S1 Sound", 35 }, { "S2 Sound", 33 }, { "Pick Mode", pmRandom }, { "Voice Mode", 2 }, { "Glide", 90 }, { "Release", 400 },
                                   { "Drive", 35 }, { "Drive Type", 3 }, { "Low Cut", 25 }, { "Limiter", 1 } } },
            { "808: Hyperpop Blown", { { "S1 Sound", 35 }, { "S2 Sound", 34 }, { "Pick Mode", pmNoRepeat }, { "Voice Mode", 2 }, { "Glide", 150 }, { "Drive", 60 },
                                       { "Drive Type", 2 }, { "Crush Mix", 20 }, { "Crush Bits", 10 }, { "Rnd Octave", 15 }, { "Octave Range", 2 }, { "Limiter", 1 },
                                       { "Output", -3 } } },
            { "Piano: Grand Room", { { "S1 Sound", 40 }, { "S2 Sound", 31 }, { "Pick Mode", pmNoRepeat }, { "Velocity", 90 }, { "Release", 600 },
                                     { "Reverb Mix", 22 }, { "Reverb Size", 2.5f }, { "Rnd Level", 10 } } },
            { "Piano: Lo-fi Tape", { { "S1 Sound", 41 }, { "S2 Sound", 31 }, { "S3 Sound", 11 }, { "Pick Mode", pmShuffle }, { "Crush Mix", 20 }, { "Crush Bits", 11 },
                                     { "Vibrato", 6 }, { "Vib Rate", 0.8f }, { "Vib Delay", 0 }, { "High Cut", 6500 }, { "Rnd Pitch", 8 }, { "Reverb Mix", 20 } } },
            { "Piano: Toy Box", { { "S1 Sound", 42 }, { "S2 Sound", 9 }, { "S3 Sound", 7 }, { "Pick Mode", pmRandom }, { "Rnd Octave", 10 }, { "Octave Range", 2 },
                                  { "Delay Mix", 18 }, { "Delay Time", 6 }, { "Reverb Mix", 20 } } },
            { "Keys: Neo Soul EP", { { "S1 Sound", 10 }, { "S2 Sound", 11 }, { "S3 Sound", 31 }, { "Pick Mode", pmNoRepeat }, { "Chorus Mix", 30 },
                                     { "Phaser Mix", 15 }, { "Tremolo", 20 }, { "Trem Rate", 4.5f }, { "Reverb Mix", 18 }, { "Change Every", ceChord } } },
            { "Bell: Tubular Hall", { { "S1 Sound", 43 }, { "S2 Sound", 26 }, { "Pick Mode", pmNoRepeat }, { "Release", 2500 }, { "Reverb Mix", 40 },
                                      { "Reverb Size", 7 }, { "Reverb Pre", 40 } } },
            { "Bell: Crystal Shimmer", { { "S1 Sound", 44 }, { "S2 Sound", 2 }, { "S3 Sound", 21 }, { "Pick Mode", pmShuffle }, { "Rnd Octave", 20 },
                                         { "Octave Range", 2 }, { "Delay Mix", 25 }, { "Delay Time", 6 }, { "Reverb Mix", 35 }, { "Chorus Mix", 20 } } },
            { "Bell: Music Box Lullaby", { { "S1 Sound", 9 }, { "S2 Sound", 21 }, { "S3 Sound", 48 }, { "S4 Sound", 42 }, { "Pick Mode", pmDrunk },
                                           { "Rnd Pitch", 10 }, { "Tremolo", 10 }, { "Reverb Mix", 30 } } },
            { "Pluck: Bright Stack", { { "S1 Sound", 45 }, { "S2 Sound", 13 }, { "S3 Sound", 1 }, { "Stack", 2 }, { "Pick Mode", pmShuffle },
                                       { "Filter Env", 35 }, { "Cutoff", 3500 }, { "Delay Mix", 20 }, { "Reverb Mix", 15 } } },
            { "Pluck: Koto Garden", { { "S1 Sound", 14 }, { "S2 Sound", 15 }, { "S3 Sound", 29 }, { "S4 Sound", 7 }, { "Pick Mode", pmDrunk },
                                      { "Reverb Mix", 25 }, { "Delay Mix", 15 }, { "Rnd Pan", 40 } } },
            { "Pluck: Future Arp", { { "S1 Sound", 45 }, { "S2 Sound", 1 }, { "S3 Sound", 13 }, { "Pick Mode", pmCycleUp }, { "Arp On", 1 }, { "Arp Mode", amUpDown },
                                     { "Arp Rate", 6 }, { "Arp Octaves", 2 }, { "Delay Mix", 20 }, { "Delay Time", 6 },
                                     { "Mod 1 Source", 1 }, { "Mod 1 Dest", 0 }, { "Mod 1 Amount", 25 }, { "LFO A Sync", 3 }, { "Cutoff", 5000 } } },
            { "Lead: Sync Scream", { { "S1 Sound", 25 }, { "S2 Sound", 46 }, { "Pick Mode", pmNoRepeat }, { "Voice Mode", 2 }, { "Glide", 40 }, { "Vibrato", 15 },
                                     { "Drive", 20 }, { "Delay Mix", 18 }, { "Delay Time", 6 } } },
            { "Pad: Nebula Wash", { { "S1 Sound", 20 }, { "S2 Sound", 12 }, { "S3 Sound", 30 }, { "S4 Sound", 16 }, { "Stack", 2 }, { "Attack", 400 },
                                    { "Release", 2500 }, { "Reverb Mix", 55 }, { "Reverb Size", 10 }, { "Chorus Mix", 35 }, { "Level", -6 },
                                    { "Mod 1 Source", 2 }, { "Mod 1 Dest", 0 }, { "Mod 1 Amount", 18 }, { "LFO B Rate", 0.15f } } },
            { "Chip: NES Hero Lead", { { "S1 Sound", 46 }, { "S2 Sound", 3 }, { "Pick Mode", pmNoRepeat }, { "Voice Mode", 1 }, { "Glide", 15 }, { "Release", 80 },
                                       { "Delay Mix", 20 }, { "Delay Time", 5 }, { "Crush Mix", 20 }, { "Crush Bits", 8 } } },
            { "Chip: Game Boy Arp", { { "S1 Sound", 47 }, { "S2 Sound", 4 }, { "S3 Sound", 5 }, { "Pick Mode", pmCycleUp }, { "Arp On", 1 }, { "Arp Mode", amUp },
                                      { "Arp Rate", 9 }, { "Arp Octaves", 2 }, { "Arp Gate", 55 }, { "Release", 50 }, { "Crush Mix", 30 }, { "Crush Bits", 6 },
                                      { "Crush Rate", 16000 } } },
            { "Chip: Boss Battle", { { "S1 Sound", 3 }, { "S2 Sound", 39 }, { "S3 Sound", 46 }, { "S4 Sound", 5 }, { "Pick Mode", pmCycleUp }, { "Arp On", 1 },
                                     { "Arp Mode", amTrill }, { "Arp Rate", 9 }, { "Arp Octaves", 2 }, { "Drive", 15 }, { "Drive Type", 1 }, { "Ratchet Chance", 20 },
                                     { "Ratchet Rate", 9 }, { "Arp Step 4", asOctUp }, { "Arp Step 8", asRatchet }, { "Arp Step 12", asOctUp }, { "Arp Step 16", asRatchet } } },
            { "Chip: 8-bit Bells", { { "S1 Sound", 48 }, { "S2 Sound", 6 }, { "S3 Sound", 28 }, { "Pick Mode", pmShuffle }, { "Delay Mix", 25 }, { "Delay Time", 4 },
                                     { "Reverb Mix", 15 } } },
            { "Chip: Arcade Bass", { { "S1 Sound", 39 }, { "S2 Sound", 6 }, { "Pick Mode", pmNoRepeat }, { "Arp On", 1 }, { "Arp Mode", amUp }, { "Arp Rate", 3 },
                                     { "Arp Octaves", 2 }, { "Arp Gate", 70 }, { "Release", 40 }, { "Arp Step 2", asOctUp }, { "Arp Step 6", asOctUp } } },
            { "Chip: Pixel Trills", { { "S1 Sound", 28 }, { "S2 Sound", 32 }, { "S3 Sound", 4 }, { "Pick Mode", pmRandom }, { "Arp On", 1 }, { "Arp Mode", amTrill },
                                      { "Arp Rate", 9 }, { "Arp Step 3", asOctUp }, { "Arp Step 6", asRatchet }, { "Arp Step 9", asFifth }, { "Arp Step 12", asOctDown },
                                      { "Arp Step 15", asRatchet }, { "Delay Mix", 12 } } },
            { "Chip: Overworld Theme", { { "S1 Sound", 46 }, { "S2 Sound", 6 }, { "S3 Sound", 3 }, { "Pick Mode", pmNoRepeat }, { "Change Every", ce2 },
                                         { "Delay Mix", 15 }, { "Delay Ping-Pong", 1 }, { "Delay Time", 5 }, { "Release", 120 } } } };
        return p;
    }
    void applyPreset (int i)
    {
        const auto& ps = presets();
        i = std::clamp (i, 0, (int) ps.size() - 1);
        applying = true;
        // back to defaults (except the preset selector and the visuals)
        for (int k = 0; k < numParams(); ++k)
        {
            if (k >= firstPageParam) break;
            if (k == pPreset || k == pStepMode || param (k).name.rfind ("Vis ", 0) == 0) continue;
            set (k, param (k).def);
        }
        for (int s = 0; s < kSlots; ++s) set (slot[s].sound, 0.0f), set (slot[s].on, 0.0f);
        int used = 0;
        for (const auto& kv : ps[(size_t) i].values)
        {
            const int k = paramIndex (kv.first);
            if (k < 0) continue;
            set (k, kv.second);
            for (int s = 0; s < kSlots; ++s) if (k == slot[s].sound && kv.second > 0) { set (slot[s].on, 1.0f); used |= 1 << s; }
        }
        if (ps[(size_t) i].values.empty()) for (int s = 0; s < 4; ++s) { set (slot[s].sound, (float) (s + 1)); set (slot[s].on, 1.0f); }
        applying = false;
        lastStrip = get (pStrip);   // v1.1.1: a preset (or a new instance) must not trigger the XY strip
        slotDirty.fetch_or (0xFF);
        (void) used;
    }

    // ------------------------------------------------------------ sounds
    std::string soundLabel (int v)
    {
        if (v <= 0) return "Empty";
        std::lock_guard<std::mutex> l (infoMutex);
        if (v > (int) sounds.size()) return scanned ? "-" : "Scanning...";
        const Entry& e = sounds[(size_t) v - 1];
        if (e.source == "Built-in" || e.source == "My Samples") return e.name;
        return e.name + " (" + e.source + ")";
    }

    std::shared_ptr<Sample> loadWavSample (const std::string& path, int category, float knownRoot)
    {
        dsp::WavData w;
        if (! dsp::loadWav (path, w) || w.numFrames() < 64) return nullptr;
        auto s = std::make_shared<Sample>();
        s->rate = w.sampleRate;
        const size_t len = std::min (w.numFrames(), (size_t) (w.sampleRate * 8.0));
        s->L.assign (w.channels[0].begin(), w.channels[0].begin() + (long) len);
        const auto& rc = w.channels[w.numChannels() > 1 ? 1 : 0];
        s->R.assign (rc.begin(), rc.begin() + (long) len);
        s->frames = (int) len;
        s->name = plib::stem (path);
        if (knownRoot > 0) { s->root = knownRoot; s->rootDetected = true; }         // the organiser already measured it
        else
        {
            float m = -1, conf = 0;
            if (! detectRoot (*s, m, &conf)) m = -1;
            int oct = -1000;
            const int pc = keyFromName (s->name, &oct);
            bool known = false;
            s->root = decideRoot (m, conf, pc, oct, category, known);
            s->rootDetected = known;
        }
        // a short fade at the end so cut samples don't click
        const int fade = std::min (s->frames / 4, (int) (s->rate * 0.01));
        for (int i = 0; i < fade; ++i) { const float g = (float) i / fade; s->L[(size_t) (s->frames - 1 - i)] *= g; s->R[(size_t) (s->frames - 1 - i)] *= g; }
        return s;
    }

    // loads whatever the slot's Sound knob points at (worker thread / constructor, under workMutex)
    void loadSlotLocked (int s)
    {
        const int v = getInt (slot[s].sound);
        std::shared_ptr<const Sample> smp;
        std::string path;
        const int g = globalIndex (s, v);
        int cat = catOther; float known = -1;
        if (g >= 1 && g <= numBuiltIns()) { smp = builtIns[(size_t) g - 1]; cat = builtInCategory (g - 1); }
        else if (g > numBuiltIns())
        {
            { std::lock_guard<std::mutex> l (infoMutex); if (g <= (int) sounds.size()) { path = sounds[(size_t) g - 1].path; cat = sounds[(size_t) g - 1].cat; known = sounds[(size_t) g - 1].root; } }
            if (! path.empty()) smp = loadWavSample (path, cat, known);
        }
        if (slotSample[s]) graveyard.push_back ({ slotSample[s], std::chrono::steady_clock::now() });
        slotSample[s] = smp;
        slotPath[s] = smp ? path : std::string();
        loadedValue[s] = v; loadedCat[s] = getInt (slotCat[s]);
        engine.setSample (s, smp.get());
        std::string t;
        if (smp)
        {
            char b[64];
            std::snprintf (b, sizeof b, "%s%s  %.1fs  %s", noteName (smp->root).c_str(), smp->rootDetected ? "" : "?", smp->frames / smp->rate, categoryNames()[(size_t) cat].c_str());
            t = b;
        }
        bool changed;
        { std::lock_guard<std::mutex> l (infoMutex); changed = info[s] != t; info[s] = t; }
        figure[s].store (smp ? cat : catAny);
        reshow (slot[s].sound);
        if (changed) { set (slot[s].info, getBool (slot[s].info) ? 0.0f : 1.0f); requestDisplayUpdate(); }    // the switch makes the MPC read the text again
    }

    // ------------------------------------------------------------ categories
    // S<n> Sound counts through every sound when the slot's Category is Any (as in v1.0), otherwise through that category
    void rebuildCategories() { std::lock_guard<std::mutex> l (infoMutex); rebuildCategoriesLocked(); }
    void rebuildCategoriesLocked()
    {
        for (auto& v : catList) v.clear();
        for (size_t i = 0; i < sounds.size(); ++i)
        {
            catList[catAny].push_back ((int) i + 1);
            const int c = std::clamp (sounds[i].cat, 1, kCats - 1);
            catList[c].push_back ((int) i + 1);
        }
    }
    int categorySize (int c) { std::lock_guard<std::mutex> l (infoMutex); return (int) catList[std::clamp (c, 0, kCats - 1)].size(); }
    int globalIndex (int s, int v)
    {
        const int c = getInt (slotCat[s]);
        if (v <= 0 || c == catAny) return v;
        std::lock_guard<std::mutex> l (infoMutex);
        const auto& L = catList[std::clamp (c, 0, kCats - 1)];
        return v <= (int) L.size() ? L[(size_t) v - 1] : 0;
    }
    int localIndex (int c, int global)
    {
        if (c == catAny) return global;
        std::lock_guard<std::mutex> l (infoMutex);
        const auto& L = catList[std::clamp (c, 0, kCats - 1)];
        for (size_t i = 0; i < L.size(); ++i) if (L[i] == global) return (int) i + 1;
        return 0;
    }
    // the user picked a new category for these slots: drop in a random sound from it
    void pickFromCategories (uint32_t mask)
    {
        applying = true;
        for (int s = 0; s < kSlots; ++s)
        {
            if (! (mask & (1u << s))) continue;
            const int c = getInt (slotCat[s]);
            if (c == catAny) { slotDirty.fetch_or (1u << s); continue; }
            const int n = categorySize (c);
            set (slot[s].sound, n > 0 ? (float) (1 + std::min (n - 1, (int) (rnd() * n))) : 0.0f);
            if (n > 0) set (slot[s].on, 1.0f);
            slotDirty.fetch_or (1u << s);
        }
        applying = false;
    }

    int findSoundByPath (const std::string& p)
    {
        std::lock_guard<std::mutex> l (infoMutex);
        for (size_t i = 0; i < sounds.size(); ++i) if (sounds[i].path == p) return (int) i + 1;
        return 0;
    }

    void poke() { wake.notify_all(); }

    void workerLoop()
    {
        {   // find the user's one-shots and the saved projects' sample pools
            std::vector<Entry> found;
            scanRoot (mpc::contentPath ("Samples"), "My Samples", found);          // the plugin's own folder
            const std::string drive = plib::driveRoot();
            if (! drive.empty())
            {
                for (const char* f : { "Constellation Samples", "One Shots", "Samples" }) scanRoot (drive + "/" + f, "My Samples", found);
                std::vector<std::pair<std::string, std::string>> pools;
                findProjectPools (drive, pools);
                for (auto& pl : pools) scanRoot (pl.first, "Pool: " + pl.second, found, false);
            }
            std::lock_guard<std::mutex> l (infoMutex);
            for (auto& e : found) if ((int) sounds.size() < kMaxSounds) sounds.push_back (e);
            scanned = true;
            rebuildCategoriesLocked();
        }
        for (int s = 0; s < kSlots; ++s) reshow (slot[s].sound);
        requestDisplayUpdate();
        while (true)
        {
            {
                std::unique_lock<std::mutex> lk (wakeMutex);
                wake.wait_for (lk, std::chrono::milliseconds (40));
                if (quit) return;
            }
            std::lock_guard<std::mutex> l (workMutex);
            const int pr = presetReq.exchange (0);
            if (pr > 0) applyPreset (pr - 1);
            const uint32_t dirty = slotDirty.exchange (0);
            for (int s = 0; s < kSlots; ++s)
            {
                if (! pendingPath[s].empty())
                {
                    const int k = findSoundByPath (pendingPath[s]);
                    pendingPath[s].clear();
                    if (k > 0)
                    {
                        applying = true;
                        int local = localIndex (getInt (slotCat[s]), k);
                        if (local <= 0) { set (slotCat[s], 0.0f); local = k; }        // not in the slot's category: show it under Any
                        set (slot[s].sound, (float) local);
                        applying = false; loadSlotLocked (s); continue;
                    }
                }
                if (! (dirty & (1u << s))) continue;
                if (getInt (slot[s].sound) == loadedValue[s] && getInt (slotCat[s]) == loadedCat[s] && (slotSample[s] || loadedValue[s] == 0)) continue;
                loadSlotLocked (s);
            }
            // free replaced samples once no voice can still be playing them (longest sample is 8 s)
            const auto now = std::chrono::steady_clock::now();
            graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(), [&] (const Grave& g) { return now - g.when > std::chrono::seconds (12); }), graveyard.end());
        }
    }

    // ------------------------------------------------------------ dice
    uint32_t rs = 0xC0FFEEu;
    float rnd() { rs = rs * 1664525u + 1013904223u + (uint32_t) std::chrono::steady_clock::now().time_since_epoch().count(); return (rs >> 8) / 16777216.0f; }
    void setN (int k, float n01) { setNormalised (k, std::clamp (n01, 0.0f, 1.0f)); }

    // the sounds a roll may use, as places in the full list
    std::vector<int> dicePool()
    {
        std::vector<int> pool;
        const int src = getInt (pDiceSrc);
        {
            std::lock_guard<std::mutex> l (infoMutex);
            for (size_t i = 0; i < sounds.size(); ++i)
            {
                const std::string& so = sounds[i].source;
                const bool ok = src == 0 || (src == 1 && so == "Built-in") || (src == 2 && so == "My Samples") || (src == 3 && so.rfind ("Pool:", 0) == 0);
                const int dc = getInt (pDiceCat);
                if (ok && (dc == catAny || sounds[i].cat == dc)) pool.push_back ((int) i + 1);
            }
        }
        if (pool.empty()) for (int i = 0; i < numBuiltIns(); ++i) pool.push_back (i + 1);
        return pool;
    }

    void doDice (int what)
    {
        const float amt = get (pDiceAmt) / 100.0f;
        applying = true;
        if (what & 1)
        {   // new sounds for the unlocked slots (Dice Amount = how many of them change)
            const std::vector<int> pool = dicePool();
            for (int s = 0; s < kSlots; ++s)
            {
                if (getBool (slot[s].lock)) continue;
                if (getInt (slot[s].sound) > 0 && rnd() > std::max (0.15f, amt)) continue;
                const int sc = getInt (slotCat[s]);
                if (sc != catAny)
                {   // a slot with a category rolls inside it
                    const int n = categorySize (sc);
                    if (n > 0) set (slot[s].sound, (float) (1 + std::min (n - 1, (int) (rnd() * n))));
                }
                else set (slot[s].sound, (float) pool[(size_t) std::min ((int) pool.size() - 1, (int) (rnd() * pool.size()))]);
                set (slot[s].on, 1.0f);
                set (slot[s].tune, 0.0f); set (slot[s].fine, 0.0f); set (slot[s].start, 0.0f);
                set (slot[s].pan, (rnd() - 0.5f) * 60.0f * amt);
                set (slot[s].weight, 30.0f + rnd() * 70.0f);
                set (slot[s].reverse, rnd() < 0.08f * amt ? 1.0f : 0.0f);
                slotDirty.fetch_or (1u << s);
            }
        }
        if (what & 2)
        {   // variation amounts, scaled by Dice Amount (kept musical: pitch drift and octaves stay modest)
            set (pRndPitch, rnd() * 25.0f * amt);
            set (pRndOct, rnd() < 0.5f ? rnd() * 40.0f * amt : 0.0f);
            set (pOctRange, (float) (int) (rnd() * 5));
            set (pRndLevel, rnd() * 40.0f * amt);
            set (pRndPan, rnd() * 80.0f * amt);
            set (pRndStart, rnd() < 0.3f ? rnd() * 30.0f * amt : 0.0f);
            set (pRndRev, rnd() < 0.25f ? rnd() * 30.0f * amt : 0.0f);
            set (pRndFilter, rnd() * 50.0f * amt);
            set (pRndAttack, rnd() < 0.3f ? rnd() * 40.0f * amt : 0.0f);
            set (pRndDecay, rnd() * 50.0f * amt);
            set (pRndTiming, rnd() < 0.4f ? rnd() * 20.0f * amt : 0.0f);
            set (pRatchetChance, rnd() < 0.4f ? rnd() * 35.0f * amt : 0.0f);
            set (pRatchetRate, (float) (6 + (int) (rnd() * 4)));
            set (pRndDelay, rnd() < 0.4f ? rnd() * 30.0f * amt : 0.0f);
            set (pRndCrush, rnd() < 0.2f ? rnd() * 25.0f * amt : 0.0f);
        }
        if (what & 4)
        {
            for (int f : pFxPre) set (f, 0.0f);         // the effects no longer match a named preset
            set (pChMix, rnd() < 0.6f ? rnd() * 50.0f * amt : 0.0f); set (pChMode, (float) (int) (rnd() * 5)); setN (pChRate, rnd() * 0.6f);
            set (pPhMix, rnd() < 0.35f ? rnd() * 45.0f * amt : 0.0f); setN (pPhRate, rnd() * 0.5f); setN (pPhCentre, rnd());
            set (pDlMix, rnd() < 0.7f ? rnd() * 35.0f * amt : 0.0f); set (pDlTime, (float) (int) (1 + rnd() * 9)); set (pDlFb, 15.0f + rnd() * 50.0f);
            set (pRvMix, rnd() * 45.0f * amt); set (pRvSize, 1.0f + rnd() * 9.0f);
            set (pDrive, rnd() < 0.4f ? rnd() * 40.0f * amt : 0.0f); set (pDriveType, (float) (int) (rnd() * 4));
            set (pCrushMix, rnd() < 0.25f ? rnd() * 50.0f * amt : 0.0f); set (pCrushBits, 6.0f + rnd() * 8.0f);
            set (pTrem, rnd() < 0.2f ? rnd() * 40.0f * amt : 0.0f);
        }
        if (what & 8)
        {   // Dice All also rolls the pick behaviour
            const int modes[] = { pmRandom, pmNoRepeat, pmShuffle, pmCycleUp, pmPingPong, pmWeighted, pmDrunk };
            set (pPickMode, (float) modes[(int) (rnd() * 7) % 7]);
            const int ce[] = { ceNote, ceNote, ce2, ce4, ceBeat, ceChord };
            set (pChange, (float) ce[(int) (rnd() * 6) % 6]);
        }
        applying = false;
    }

    // ------------------------------------------------------------ parameters -> engine
    void fillParams()
    {
        Params& p = engine.p;
        for (int s = 0; s < kSlots; ++s)
        {
            SlotParams& o = p.slot[s];
            const SlotIdx& x = slot[s];
            o.on = getBool (x.on) && getInt (x.sound) > 0;
            o.weight = mg (x.weight) / 100.0f;
            o.gain = dbToGain (mg (x.level));
            o.pan = mg (x.pan) / 100.0f;
            o.tune = (float) getInt (x.tune) + mg (x.fine) / 100.0f;
            o.start = mg (x.start) / 100.0f;
            o.reverse = getBool (x.reverse);
            const int root = getInt (x.root);
            o.rootOverride = root > 0 ? (float) (root + 11) : -1.0f;
        }
        p.pickMode = getInt (pPickMode); p.changeEvery = getInt (pChange); p.stack = getInt (pStack);
        p.changeChance = mg (pChance) / 100.0f; p.freeze = getBool (pFreeze);
        p.rndPitchCents = mg (pRndPitch); p.rndOctChance = mg (pRndOct) / 100.0f; p.octRange = getInt (pOctRange);
        p.rndLevel = mg (pRndLevel) / 100.0f; p.rndPan = mg (pRndPan) / 100.0f; p.rndStart = mg (pRndStart) / 100.0f;
        p.rndReverse = mg (pRndRev) / 100.0f; p.rndFilter = mg (pRndFilter) / 100.0f; p.rndAttack = mg (pRndAttack) / 100.0f;
        p.rndDecay = mg (pRndDecay) / 100.0f; p.rndTimingMs = mg (pRndTiming); p.ratchetChance = mg (pRatchetChance) / 100.0f;
        p.ratchetRate = getInt (pRatchetRate); p.ratchetCount = getInt (pRatchetCount); p.rndDelaySend = mg (pRndDelay) / 100.0f;
        p.rndCrush = mg (pRndCrush) / 100.0f; p.rndGlide = mg (pRndGlide) / 100.0f;
        p.voiceMode = getInt (pVoiceMode); p.polyphony = getInt (pPoly); p.glide = mg (pGlide) / 1000.0f;
        p.attack = mg (pAttack) / 1000.0f; p.decay = mg (pDecay) / 1000.0f; p.sustain = mg (pSustain) / 100.0f; p.release = mg (pRelease) / 1000.0f;
        p.velAmount = mg (pVel) / 100.0f; p.transpose = (float) getInt (pTranspose); p.bendRange = (float) getInt (pBend);
        p.keyTrack = getBool (pKeyTrack); p.roundRoot = getInt (pFineTune) == 1; p.startFade = mg (pStartFade) / 1000.0f; p.level = dbToGain (mg (pLevel));
        p.filterType = getInt (pFType); p.cutoff = mg (pCutoff); p.resonance = mg (pReso) / 100.0f; p.filterEnv = mg (pFEnv) / 100.0f;
        p.filterAttack = mg (pFAtt) / 1000.0f; p.filterDecay = mg (pFDec) / 1000.0f; p.filterKey = mg (pFKey) / 100.0f;
        p.filterVel = mg (pFVel) / 100.0f; p.filterDrive = mg (pFDrive) / 100.0f;
        p.lfoShape = getInt (pLfoShape); p.lfoSync = getInt (pLfoSync); p.lfoRate = mg (pLfoRate); p.lfoCutoff = mg (pLfoCut) / 100.0f;
        p.vibDepth = mg (pVib) / 100.0f; p.vibRate = mg (pVibRate); p.vibDelay = mg (pVibDelay) / 1000.0f;
        p.tremDepth = mg (pTrem) / 100.0f; p.tremRate = mg (pTremRate); p.panDepth = mg (pPan) / 100.0f; p.panRate = mg (pPanRate);
        p.arpOn = getBool (pArpOn); p.arpMode = getInt (pArpMode); p.arpRate = getInt (pArpRate); p.arpOctaves = getInt (pArpOct);
        p.arpGate = mg (pArpGate) / 100.0f; p.arpSwing = mg (pArpSwing) / 100.0f; p.arpLatch = getBool (pArpLatch); p.arpSteps = getInt (pArpSteps);
        p.arpAccent = mg (pArpAccent) / 100.0f; p.arpRatchet = getInt (pArpRatchet); p.arpNewSlotEveryStep = getBool (pArpNewSlot) ? 1.0f : 0.0f;
        for (int i = 0; i < kArpSteps; ++i) p.arpPattern[(size_t) i] = getInt (pArpStep[i]);
        p.driveAmt = mg (pDrive) / 100.0f; p.driveType = getInt (pDriveType); p.driveTone = mg (pDriveTone) / 100.0f; p.driveMix = mg (pDriveMix) / 100.0f;
        p.crushBits = mg (pCrushBits); p.crushRate = mg (pCrushRate); p.crushMix = mg (pCrushMix) / 100.0f;
        p.chorusMode = getInt (pChMode); p.chorusRate = mg (pChRate); p.chorusDepth = mg (pChDepth) / 100.0f; p.chorusFeedback = mg (pChFb) / 100.0f;
        p.chorusMix = mg (pChMix) / 100.0f; p.chorusWidth = mg (pChWidth) / 100.0f;
        static const int poles[5] = { 2, 4, 6, 8, 12 };
        p.phaserRate = mg (pPhRate); p.phaserDepth = mg (pPhDepth) / 100.0f; p.phaserFeedback = mg (pPhFb) / 100.0f; p.phaserCentre = mg (pPhCentre);
        p.phaserPoles = poles[std::clamp (getInt (pPhPoles), 0, 4)]; p.phaserMix = mg (pPhMix) / 100.0f;
        const float space = mg (pSpace) / 100.0f;
        p.delaySync = getBool (pDlSync); p.delayTime = getInt (pDlTime); p.delayMs = mg (pDlMs); p.delayFeedback = mg (pDlFb);
        p.delayTone = mg (pDlTone) / 100.0f; p.delayPingPong = getBool (pDlPing); p.delaySpread = mg (pDlSpread) / 100.0f;
        p.delayMix = std::min (1.0f, mg (pDlMix) / 100.0f + space * 0.3f);
        p.revSize = mg (pRvSize) * (1.0f + space); p.revDamp = mg (pRvDamp) / 100.0f; p.revBright = mg (pRvBright) / 100.0f;
        p.revPre = mg (pRvPre) / 1000.0f; p.revWidth = mg (pRvWidth) / 100.0f; p.revMix = std::min (1.0f, mg (pRvMix) / 100.0f + space * 0.5f);
        p.width = mg (pWidth) / 100.0f; p.lowCut = mg (pLowCut); p.highCut = mg (pHighCut); p.limiter = getBool (pLimiter); p.outDb = mg (pOut);
    }

    // ------------------------------------------------------------ v1.2: FX presets, step taps, mod matrix
    void applyFxPresets (uint32_t mask)
    {
        applying = true;
        for (int f = 0; f < 5; ++f)
        {
            if (! (mask & (1u << f))) continue;
            const auto& list = fxPresets()[(size_t) f];
            const int i = std::clamp (getInt (pFxPre[f]), 0, (int) list.size() - 1);
            for (const auto& kv : list[(size_t) i].values) { const int k = paramIndex (kv.first); if (k >= 0) set (k, kv.second); }
        }
        applying = false;
    }
    // The MPC sends one tap on a button as two writes, 30-140 ms apart (finger down, finger up). So a tap switch is a
    // plain toggle and every change of it is one tap: the second write repeats the value and does nothing, however long the
    // finger stays down. A switch that springs back to 0 would see two presses, and a step would flip and flip back.
    void tapped (int i, bool on)
    {
        if (tapValue[i].exchange (on) == on) return;
        const int64_t now = nowMs();
        if (now < tapsFrom.load() || now - tapTime[i].load() < 200) return;     // 200 ms: in case the finger-up write flips it back
        tapTime[i].store (now);
        tapReq.fetch_or (1u << i);
    }
    static int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

    void doTaps (uint32_t t)
    {
        if (const uint32_t steps = t & 0xFFFFu) tapSteps (steps);
        for (int s = 0; s < kSlots; ++s) if (t & (1u << (tStar + s))) tapStar (s);
        for (int d : { tPrev, tNext })
            if (t & (1u << d))
            {
                const int n = (int) presets().size(), i = getInt (pPreset) - 1 + (d == tNext ? 1 : n - 1);
                stepping = true; set (pPreset, (float) (i % n + 1)); stepping = false;
            }
        static const int rolls[4] = { 1, 2, 4, 15 };
        for (int r = 0; r < 4; ++r) if (t & (1u << (tRoll + r))) doDice (rolls[r]);
        poke();
    }
    // a tap on a star in the sky lights it or puts it out, and an empty place gets a new sound. The STAR page follows.
    void tapStar (int s)
    {
        set (pStarView, (float) s);
        if (getInt (slot[s].sound) > 0) { set (slot[s].on, getBool (slot[s].on) ? 0.0f : 1.0f); return; }
        const int c = getInt (slotCat[s]), n = categorySize (c);
        const std::vector<int> pool = dicePool();
        const int v = c != catAny ? (n > 0 ? 1 + std::min (n - 1, (int) (rnd() * n)) : 0) : pool[(size_t) std::min ((int) pool.size() - 1, (int) (rnd() * pool.size()))];
        applying = true; set (slot[s].sound, (float) v); set (slot[s].on, 1.0f); applying = false;
    }

    // ------------------------------------------------------------ telling the MPC
    // The MPC redraws a control only when the plugin reports its new value. Every change the plugin makes itself goes through
    // set() / setNormalised() above, which mark it, and the screen thread reports it. Changes the MPC makes don't come this way.
    void reshow (int i) { if (moved && ! (i >= pVisOrbit && i < pVisSpec + vis::Spectrum::kBands)) moved[(size_t) i].store (true); }   // the old meters are not drawn
    // The MPC writes a reported value straight back. For a control that acts when written, that is not the user.
    bool isEcho (int i, float plain) const
    {
        const Told& t = told[(size_t) i];
        return nowMs() - t.when.load() < 700 && std::fabs (t.plain.load() - plain) < 0.01f;
    }

    // Reporting can wait on the MPC's screen thread, so it has its own thread: never the audio thread, and never while holding
    // workMutex (which a project save needs).
    void screenLoop()
    {
        while (true)
        {
            {
                std::unique_lock<std::mutex> lk (wakeMutex);
                if (screenWake.wait_for (lk, std::chrono::milliseconds (30), [this] { return quit; })) return;
            }
            if (! picturesReady.load()) continue;           // nothing to report before the first audio blocks (the MPC is still loading us)
            for (int i = 0; i < numParams(); ++i)
            {
                if (! moved[(size_t) i].load (std::memory_order_relaxed) || ! moved[(size_t) i].exchange (false)) continue;
                told[(size_t) i].plain.store (get (i)); told[(size_t) i].when.store (nowMs());
                notifyHostParameterChanged (i);
            }
        }
    }

    // ------------------------------------------------------------ MPCe pads
    static const std::vector<std::string>& cornerStarNames()
    { static const std::vector<std::string> v = { "Comet picks", "Star 1", "Star 2", "Star 3", "Star 4", "Star 5", "Star 6", "Star 7", "Star 8" }; return v; }
    void updatePads()
    {
        mpc::MpeSettings m = mpe();
        const bool on = getBool (pPadOn);
        if (on) m.enabled = true;                           // one switch: the corners need a channel for every note
        if (on != pads.on() || m.enabled != mpeIn.enabled()) { engine.clearForced(); engine.clearExpression(); mpeIn.reset(); for (int& n : padNote) n = -1; }
        mpeIn.setSettings (m);
        pads.set (on, getInt (pPadStyle) == 1);
    }
    int cornerStar (int corner) const { return corner < 0 ? -1 : getInt (pPadStar[corner]) - 1; }
    void padDown (const mpc::MidiEvent& ev)
    {
        const int ch = ev.channel(), note = ev.note();
        plainPress = 0;
        if (! mpeIn.enabled()) return;
        padNote[ch] = note; padVel[ch] = ev.velocity() / 127.0f;
        pads.noteOn (ch);
        padCorner[ch] = pads.corner (ch);
        engine.setForced (note, pads.on() ? cornerStar (padCorner[ch]) : -1);
        express (ch);
    }
    void padUp (const mpc::MidiEvent& ev) { if (! mpeIn.enabled()) return; pads.noteOff (ev.channel()); if (padNote[ev.channel()] == ev.note()) padNote[ev.channel()] = -1; }
    void padMoved (int ch)
    {
        const bool own = mpeIn.settings().isNoteChannel (ch);
        if (! own) { bendNow = mpeIn.masterBend(); engine.pitchBend (bendNow); }
        pads.move (ch, own ? mpeIn.bend (ch) : 0.0f, mpeIn.slide (ch));
        if (padNote[ch] < 0) return;
        express (ch);
        const int c = pads.corner (ch);
        if (pads.on() && getInt (pPadStyle) == 1 && c >= 0 && c != padCorner[ch])
        {   // the finger slid to another corner: its star joins in
            const int s = cornerStar (c);
            engine.setForced (padNote[ch], s);
            if (s >= 0) engine.alsoPlay (padNote[ch], padVel[ch], s);
        }
        if (c >= 0) padCorner[ch] = c;
    }
    void express (int ch)
    {
        const mpc::MpePerformance m = mpePerformance();
        const bool corners = pads.on();                     // the corners own the position, so it neither bends nor filters
        engine.setExpression (padNote[ch], corners ? 0.0f : mpeIn.bendSemitones (ch), m.pressOn ? mpeIn.pressure (ch) : 0.0f,
                              corners || ! m.slideOn ? 0.0f : mpeIn.slide (ch) * 2 - 1 - (2 * mpc::dsp::MpeInput::kSlideNeutral - 1));
    }
    float padPress() const { return mpeIn.enabled() ? std::max (mpeIn.pressure (pads.on() ? pads.shownChannel() : mpeIn.settings().firstNoteChannel()), plainPress) : plainPress; }

    // a tap on a step block: On / Off toggles the step (it comes back as the type it had), Cycle steps through every type
    void tapSteps (uint32_t mask)
    {
        const bool cycle = getInt (pStepMode) == 1;
        for (int i = 0; i < kArpSteps; ++i)
        {
            if (! (mask & (1u << i))) continue;
            const int cur = getInt (pArpStep[i]);
            int next;
            if (cycle) next = (cur + 1) % (int) arpStepNames().size();
            else if (cur == asRest) next = stepMem[i] == asRest ? asOn : stepMem[i];
            else { stepMem[i] = cur; next = asRest; }
            set (pArpStep[i], (float) next);
            set (pArpOn, 1.0f);                 // tapping a step means you want to hear the pattern
        }
    }
    float lfoShapeValue (int shape, double ph, int l)
    {
        switch (shape)
        {
            case 0: return (float) std::sin (6.283185307 * ph);
            case 1: return (float) (ph < 0.5 ? ph * 4 - 1 : 3 - ph * 4);
            case 2: return (float) (ph * 2 - 1);
            case 3: return (float) (1 - ph * 2);
            case 4: return ph < 0.5 ? 1.0f : -1.0f;
            case 5: return mlfoHold[l];
            default: { const float x = (float) ph; const float sm = x * x * (3 - 2 * x); return mlfoPrev[l] + (mlfoNext[l] - mlfoPrev[l]) * sm; }
        }
    }
    void updateMod (int frames, bool playing, double ppq, double bpm)
    {
        float lfo[2];
        for (int l = 0; l < 2; ++l)
        {
            const int sync = getInt (pMLfoSync[l]);
            const double beats = syncRateBeats (sync);
            double ph = mlfoPhase[l];
            if (sync > 0 && playing) ph = std::fmod (ppq / beats, 1.0);
            else ph += frames / sr * (sync > 0 ? bpm / 60.0 / beats : (double) get (pMLfoRate[l]));
            if (ph >= 1.0 || ph < mlfoPhase[l] - 0.5)
            {   // a new cycle: new random targets
                mlfoHold[l] = rnd() * 2 - 1; mlfoPrev[l] = mlfoNext[l]; mlfoNext[l] = rnd() * 2 - 1;
            }
            mlfoPhase[l] = ph - std::floor (ph);
            lfo[l] = lfoShapeValue (getInt (pMLfoShape[l]), mlfoPhase[l], l);
        }
        const int step = engine.arpStepNow.load (std::memory_order_relaxed);
        if (step != lastArpStep) { lastArpStep = step; if (step >= 0) rndNow = rnd() * 2 - 1; }
        const int steps = std::max (1, getInt (pArpSteps));
        for (int k : modTouched) modOff[(size_t) k] = 0.0f;
        modTouched.clear();
        for (int m = 0; m < kModSlots; ++m)
        {
            const int src = getInt (pModSrc[m]);
            const float amt = get (pModAmt[m]) / 100.0f;
            if (src == msOff || amt == 0.0f) continue;
            float v = 0;
            switch (src)
            {
                case msLfoA: v = lfo[0]; break;
                case msLfoB: v = lfo[1]; break;
                case msVelocity: v = lastVelocity; break;
                case msWheel: v = wheel; break;
                case msRandom: v = rndNow; break;
                case msArpRamp: v = step < 0 ? 0.0f : (float) (step % steps) / (float) std::max (1, steps - 1); break;
                case msNote: v = std::clamp ((lastNote - 60.0f) / 24.0f, -1.0f, 1.0f); break;
                case msBend: v = bendNow; break;
                case msPadPress: v = padPress(); break;
                case msPadX: v = pads.shownX(); break;
                case msPadY: v = pads.shownY(); break;
                default: break;
            }
            const int d = std::clamp (getInt (pModDst[m]), 0, (int) destParam.size() - 1);
            const int k = destParam[(size_t) d];
            if (k < 0) continue;
            if (modOff[(size_t) k] == 0.0f) modTouched.push_back (k);
            modOff[(size_t) k] += v * amt;
        }
    }
    // a parameter's value with the mod matrix applied (plain units)
    float mg (int k) const
    {
        const float o = modOff[(size_t) k];
        if (o == 0.0f) return get (k);
        return param (k).toPlain (std::clamp (getNormalised (k) + o, 0.0f, 1.0f));
    }

    // XY strip: one touch-strip gesture moves Cutoff and Space along a path
    void applyStrip()
    {
        const float s = get (pStrip);
        if (s == lastStrip) return;
        lastStrip = s;
        float x = getNormalised (pCutoff), y = getNormalised (pSpace);
        const float a = 6.2831853f * s;
        switch (getInt (pStripPath))
        {
            case 0: x = 0.25f + 0.75f * s; y = s; break;
            case 1: x = 0.25f + 0.75f * s; break;
            case 2: y = s; break;
            default: x = 0.62f + 0.36f * std::sin (a); y = 0.5f - 0.45f * std::cos (a); break;
        }
        setNormalised (pCutoff, std::clamp (x, 0.0f, 1.0f)); setNormalised (pSpace, std::clamp (y, 0.0f, 1.0f));
    }

    // ------------------------------------------------------------ visuals
    void show (int index, float value) { if (std::fabs (get (index) - value) > 0.01f) set (index, value); }     // checked against the value itself, so a stray touch can't stick
    void updateVisuals()
    {
        for (int s = 0; s < kSlots; ++s)
        {
            const uint32_t h = engine.slotHits[s].load (std::memory_order_relaxed);
            if (h != lastHits[s]) { lastHits[s] = h; flash[s] = 7; }
            show (pVisSlot + s, flash[s]);
            if (flash[s] > 0) --flash[s];
        }
        show (pVisNow, engine.lastSlot.load (std::memory_order_relaxed) + 1);
        const uint32_t tot = engine.totalHits.load (std::memory_order_relaxed);
        show (pVisOrbit, (int) (tot % 24));
        show (pVisArp, engine.arpStepNow.load (std::memory_order_relaxed) + 1);
        {
            const int now = engine.arpStepNow.load (std::memory_order_relaxed), len = getInt (pArpSteps);
            for (int i = 0; i < kArpSteps; ++i)
            {
                const int state = i >= len ? 2 : (getBool (pArpOn) && i == now ? 1 : 0);
                const int v = getInt (pArpStep[i]) + 8 * state;
                show (pVisStep[i], v);
            }
        }
        for (int s = 0; s < kSlots; ++s) { show (pFigure + s, figure[s].load()); show (pLit + s, lit (s) ? 1 : 0); }
        {
            const int s = getInt (pStarView);
            show (pPortrait, figure[s].load()); show (pPortraitColour, s + (lit (s) ? 0 : kSlots));
        }
        for (int c = 0; c < 4; ++c)
        {
            const int s = cornerStar (c);
            show (pPadPic[c], s < 0 ? 0 : 1 + s * kCats + figure[s].load());
        }
        show (pPadCorner, ! pads.on() ? 0 : 2 + std::max (-1, pads.shownCorner()));
        const bool touching = pads.on() && padNote[pads.shownChannel()] >= 0;
        show (pPadX, touching ? std::round (pads.shownX() * 100) : 0); show (pPadY, touching ? std::round (pads.shownY() * 100) : 0);
        show (pPadPress, touching ? std::round (padPress() * 100) : 0);
        picturesReady.store (true);
        show (pVisOut, vis::level (std::max (mOut[0].env, mOut[1].env), -48.0f, 16));
        for (int b = 0; b < vis::Spectrum::kBands; ++b) show (pVisSpec + b, spec.band (b, 12));
        mOut[0].flush(); mOut[1].flush(); spec.flush();
    }

    bool lit (int s) const { return getBool (slot[s].on) && getInt (slot[s].sound) > 0; }

    // params
    int pPreset, pDiceSlots, pDiceVar, pDiceFx, pDiceAll, pDiceAmt, pDiceSrc;
    int slotCat[kSlots] {}, pDiceCat = 0, pFineTune = 0, loadedCat[kSlots] {};
    std::vector<int> catList[kCats];
    std::atomic<uint32_t> catReq { 0 }, catGo { 0 };
    SlotIdx slot[kSlots];
    int pPickMode, pChange, pStack, pChance, pFreeze;
    int pRndPitch, pRndOct, pOctRange, pRndLevel, pRndPan, pRndStart, pRndRev, pRndFilter, pRndAttack, pRndDecay, pRndTiming,
        pRatchetChance, pRatchetRate, pRatchetCount, pRndDelay, pRndCrush, pRndGlide;
    int pVoiceMode, pPoly, pGlide, pAttack, pDecay, pSustain, pRelease, pVel, pTranspose, pBend, pKeyTrack, pStartFade, pLevel;
    int pFType, pCutoff, pReso, pFEnv, pFAtt, pFDec, pFKey, pFVel, pFDrive;
    int pLfoShape, pLfoSync, pLfoRate, pLfoCut, pVib, pVibRate, pVibDelay, pTrem, pTremRate, pPan, pPanRate;
    int pArpOn, pArpMode, pArpRate, pArpOct, pArpGate, pArpSwing, pArpLatch, pArpSteps, pArpAccent, pArpRatchet, pArpNewSlot, pArpStep[kArpSteps];
    int pDrive, pDriveType, pDriveTone, pDriveMix, pCrushBits, pCrushRate, pCrushMix;
    int pChMode, pChRate, pChDepth, pChFb, pChMix, pChWidth, pPhRate, pPhDepth, pPhFb, pPhCentre, pPhPoles, pPhMix;
    int pDlSync, pDlTime, pDlMs, pDlFb, pDlTone, pDlPing, pDlSpread, pDlMix, pRvSize, pRvDamp, pRvBright, pRvPre, pRvWidth, pRvMix;
    int pSpace, pWidth, pLowCut, pHighCut, pLimiter, pOut, pStrip, pStripPath;
    int pVisSlot, pVisNow, pVisOrbit, pVisArp, pVisOut, pVisSpec;
    // v1.2
    int pFxPre[5] {}, pStepMode = 0, pStepTap[kArpSteps] {}, pModSrc[kModSlots] {}, pModDst[kModSlots] {}, pModAmt[kModSlots] {};
    int pMLfoShape[2] {}, pMLfoSync[2] {}, pMLfoRate[2] {}, pVisStep[kArpSteps] {};
    std::atomic<uint32_t> fxReq { 0 }, tapReq { 0 };
    int stepMem[kArpSteps] {};
    // v1.3
    enum Tap { tStar = kArpSteps, tPrev = tStar + kSlots, tNext, tRoll, kTaps = tRoll + 4 };
    int firstPageParam = 0, pTap[kTaps] {}, pStarView = 0, pSpaceView = 0, pRoutePage = 0, pFigure = 0, pLit = 0, pPortrait = 0, pPortraitColour = 0;
    int pPadOn = 0, pPadStyle = 0, pPadStar[4] {}, pPadPic[4] {}, pPadCorner = 0, pPadX = 0, pPadY = 0, pPadPress = 0;
    struct Told { std::atomic<float> plain { -1e9f }; std::atomic<int64_t> when { -100000 }; };
    std::unique_ptr<Told[]> told;
    std::unique_ptr<std::atomic<bool>[]> moved;             // values the plugin changed itself, for the screen thread to report
    std::atomic<int> figure[kSlots] {}, seenCat[kSlots] {};
    bool stepping = false;                                  // the preset arrows are writing Preset
    mpc::dsp::MpeInput mpeIn;
    MpcePads pads;
    int padNote[16] { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }, padCorner[16] {};
    float padVel[16] {}, plainPress = 0;
    std::atomic<bool> tapValue[kTaps] {};               // the tap switches as last written
    std::atomic<int64_t> tapTime[kTaps] {}, tapsFrom { 0 };
    std::atomic<bool> picturesReady { false };
    std::condition_variable screenWake;
    std::thread screen;
    std::vector<int> destParam, modTouched;
    std::vector<float> modOff;
    double mlfoPhase[2] {}; float mlfoHold[2] {}, mlfoPrev[2] {}, mlfoNext[2] {};
    float lastVelocity = 0.8f, wheel = 0, bendNow = 0, lastNote = 60, rndNow = 0;
    int lastArpStep = -1;

    Engine engine;
    double sr = 44100;
    std::vector<std::shared_ptr<const Sample>> builtIns;
    std::vector<Entry> sounds;
    std::shared_ptr<const Sample> slotSample[kSlots];
    struct Grave { std::shared_ptr<const Sample> s; std::chrono::steady_clock::time_point when; };
    std::vector<Grave> graveyard;
    std::string slotPath[kSlots], pendingPath[kSlots], info[kSlots];
    int loadedValue[kSlots] { -1, -1, -1, -1, -1, -1, -1, -1 };
    bool scanned = false, quit = false;
    std::atomic<bool> applying { false };
    std::atomic<uint32_t> slotDirty { 0 };
    std::atomic<int> diceReq { 0 }, diceGo { 0 }, presetReq { 0 };
    std::mutex infoMutex, workMutex, wakeMutex;
    std::condition_variable wake;
    std::thread worker;
    float lastStrip = -1;
    uint32_t lastHits[kSlots] {};
    int flash[kSlots] {};
    vis::Meter mOut[2];
    vis::Spectrum spec;
    vis::Clock clock;
};

MPC_PLUGIN_ENTRY (Constellation)
