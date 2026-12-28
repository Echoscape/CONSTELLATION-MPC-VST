// The drawn pages and the MPCe pads, driven through the VST2 entry point the way an MPC does it (see step_tap_test.cpp).
// Usage: touch_test [state file of an older version]            (exit code 0 = all passed)
#include "../src/Constellation.cpp"
#include <cstdlib>
#include <map>

static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); std::printf (ok_ ? "ok    " : "FAIL  "); std::printf (__VA_ARGS__); std::printf ("\n"); if (! ok_) ++fails; } while (0)

static std::mutex shownMutex;
static std::map<int, float> shown;
static std::thread::id audioThread;
static std::atomic<int> onAudio { 0 };
static VstIntPtr hostCallback (AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate)
    {
        if (std::this_thread::get_id() == audioThread) ++onAudio;
        { std::lock_guard<std::mutex> l (shownMutex); shown[index] = v; }
        e->setParameter (e, index, v);  // the MPC echoes a reported value straight back
    }
    return 0;
}

struct Mpc
{
    AEffect* e = VSTPluginMain (hostCallback);
    Constellation& c = *static_cast<Constellation*> (e->object);
    float peak = 0;
    Mpc() { e->dispatcher (e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher (e, effSetBlockSize, 0, 128, nullptr, 0); e->dispatcher (e, effMainsChanged, 0, 1, nullptr, 0); run (2200); }
    ~Mpc() { e->dispatcher (e, effClose, 0, 0, nullptr, 0); }
    void run (int ms)
    {
        float L[128], R[128]; float* io[2] = { L, R }; peak = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms);
        do { e->processReplacing (e, io, io, 128); for (float x : L) peak = std::max (peak, std::fabs (x)); std::this_thread::sleep_for (std::chrono::microseconds (2900)); } while (std::chrono::steady_clock::now() < end);
    }
    int P (const std::string& n) { const int i = c.paramIndex (n); if (i < 0) { std::printf ("no parameter %s\n", n.c_str()); std::exit (2); } return i; }
    float get (const std::string& n) { return c.get (P (n)); }
    void put (const std::string& n, float plain) { const int i = P (n); e->setParameter (e, i, c.param (i).toNormalised (plain)); }
    void tap (const std::string& n, int gapMs = 90)
    {
        const int t = P (n); const float to = e->getParameter (e, t) >= 0.5f ? 0.0f : 1.0f;
        e->setParameter (e, t, to); run (gapMs); e->setParameter (e, t, to); run (300);
    }
    float told (const std::string& n) { std::lock_guard<std::mutex> l (shownMutex); const int i = P (n); auto it = shown.find (i); return it == shown.end() ? -999.0f : c.param (i).toPlain (it->second); }
    void midi (int a, int b, int d)
    {
        VstMidiEvent ev {}; ev.type = kVstMidiType; ev.byteSize = sizeof ev; ev.midiData[0] = (char) a; ev.midiData[1] = (char) b; ev.midiData[2] = (char) d;
        VstEvents list {}; list.numEvents = 1; list.events[0] = (VstEvent*) &ev; e->dispatcher (e, effProcessEvents, 0, 0, &list, 0);
        float L[128], R[128]; float* io[2] = { L, R }; e->processReplacing (e, io, io, 128);
    }
    // a finger on a pad: x, y -1..1 from the middle, the way the SDK describes MPE (bend and CC 74 just before the note)
    void place (int ch, float x, float y) { const int b = (int) (8192 + x * 1000); midi (0xE0 | ch, b & 127, b >> 7); midi (0xB0 | ch, 74, (int) std::lround (64 + y * 60)); }
    void pad (int ch, int note, float x, float y) { place (ch, x, y); midi (0x90 | ch, note, 100); }
    void lift (int ch, int note) { midi (0x80 | ch, note, 0); }
    std::vector<float> all() { std::vector<float> v; for (int i = 0; i < c.firstPage(); ++i) if (c.param (i).name.rfind ("Vis ", 0) && c.param (i).name.find ("Info") == std::string::npos && c.param (i).name.rfind ("Step Tap ", 0)) v.push_back (c.get (i)); return v; }
    std::vector<uint8_t> state() { void* p = nullptr; const VstIntPtr n = e->dispatcher (e, effGetChunk, 0, 0, &p, 0); return { (uint8_t*) p, (uint8_t*) p + n }; }
    void load (std::vector<uint8_t>& s) { e->dispatcher (e, effSetChunk, 0, (VstIntPtr) s.size(), s.data(), 0); }
};

int main (int argc, char** argv)
{
    audioThread = std::this_thread::get_id();
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/touchtest/VST2 Plugins/ECHOSCAPE - VST - Constellation", 1);
    {
        Mpc m; auto& c = m.c;
        m.put ("Preset", 1); m.run (1000);
        // ---- SKY
        CHECK (m.get ("S1 On") == 1 && m.get ("S7 On") == 0 && m.get ("S7 Sound") == 0, "Galaxy Bells: star 1 lit, place 7 empty");
        CHECK (m.told ("Vis Lit 1") == 1 && m.told ("Vis Figure 1") == catBell, "    and the MPC was told: lit, a bell (figure %g)", m.told ("Vis Figure 1"));
        m.tap ("Star Tap 1"); CHECK (m.get ("S1 On") == 0 && m.told ("Vis Lit 1") == 0, "tap star 1: out, and it shows");
        CHECK (m.get ("Star View") == 0, "    and the STAR page shows star 1");
        m.tap ("Star Tap 1", 30); CHECK (m.get ("S1 On") == 1 && m.told ("Vis Lit 1") == 1, "tap again: lit");
        m.tap ("Star Tap 7"); m.run (200);
        CHECK (m.get ("S7 On") == 1 && m.get ("S7 Sound") > 0, "tap an empty place: a new sound (%g)", m.get ("S7 Sound"));
        CHECK (m.told ("Star View") == 6 && m.told ("Vis Figure 7") > 0 && m.told ("Vis Portrait") == m.told ("Vis Figure 7"), "    the STAR page and its picture follow (figure %g)", m.told ("Vis Portrait"));
        // ---- preset arrows
        m.tap ("Preset Forward"); CHECK (m.get ("Preset") == 2 && m.told ("Preset") == 2, "arrow: preset 2 (%g), one step per tap", m.get ("Preset"));
        CHECK (m.get ("Arp On") == 1 && m.told ("Arp On") == 1, "    Chiptune Rush turned the arp on and the MPC knows");
        m.tap ("Preset Forward", 30); CHECK (m.get ("Preset") == 3, "again: preset 3");
        m.tap ("Preset Back"); m.tap ("Preset Back"); m.tap ("Preset Back"); CHECK (m.get ("Preset") == c.presetCount(), "back three times wraps to the last (%g)", m.get ("Preset"));
        m.put ("Cutoff", 777); m.run (900); CHECK (std::fabs (m.get ("Cutoff") - 777) < 1, "a knob turned after an arrow stays (%g)", m.get ("Cutoff"));
        m.put ("Preset", 1); m.run (400); m.put ("Cutoff", 777); m.run (50); m.put ("Preset", 1); m.run (300);
        CHECK (m.get ("Cutoff") > 17000, "picking the same preset from the list loads it again");
        // ---- rolls: exactly one per tap
        for (const char* r : { "New Stars", "New Drift", "New Space", "New Sky" })
        {
            m.put ("Preset", 1); m.put ("Dice Amount", 100); m.run (800);
            const int t = m.P (r); const auto before = m.all();
            const float to = m.e->getParameter (m.e, t) >= 0.5f ? 0.0f : 1.0f;
            m.e->setParameter (m.e, t, to); m.run (60); const auto first = m.all();
            m.e->setParameter (m.e, t, to); m.run (800); const auto second = m.all();
            int d1 = 0, d2 = 0; for (size_t i = 0; i < first.size(); ++i) { d1 += first[i] != before[i]; d2 += second[i] != first[i]; }
            CHECK (d1 > 3 && d2 == 0, "%s: one tap rolls once (%d values changed, %d more after lifting the finger)", r, d1, d2);
        }
        m.put ("S3 Lock", 1); const float keep = m.get ("S3 Sound"); for (int k = 0; k < 4; ++k) m.tap ("New Stars"); CHECK (m.get ("S3 Sound") == keep, "a kept star keeps its sound"); m.put ("S3 Lock", 0);
        // ---- SPACE presets
        m.put ("Reverb Preset", 5); m.run (900); CHECK (std::fabs (m.told ("Reverb Mix") - 40) < 0.5f, "Cathedral moves the dials on screen (mix %g)", m.told ("Reverb Mix"));
        m.put ("Reverb Mix", 12); m.run (900); CHECK (std::fabs (m.get ("Reverb Mix") - 12) < 0.5f, "a dial turned afterwards stays");
        // ---- categories roll once, and not on a restore
        m.put ("S2 Category", catBass); m.run (400); const float bass = m.get ("S2 Sound"); m.put ("S2 Category", catBass); m.run (900);
        CHECK (m.get ("S2 Sound") == bass, "a sound type picked by touch gives one new sound");
        // ---- save and restore
        m.put ("MPCe Pads", 1); m.put ("Pad Top Left", 3); m.put ("Space View", 2);
        m.run (400);
        auto st = m.state(); const auto want = m.all();
        Mpc n; n.tap ("New Sky"); n.load (st); n.run (1500);
        const auto got = n.all(); int diff = 0; for (size_t i = 0; i < want.size(); ++i) diff += want[i] != got[i];
        CHECK (diff == 0 && n.get ("MPCe Pads") == 1 && n.get ("Pad Top Left") == 3, "a restored project is the same (%d differences)", diff);
        CHECK (n.told ("Vis Figure 2") == catBass, "    and shows its creatures");
        n.tap ("Star Tap 2"); CHECK (n.get ("S2 On") != m.get ("S2 On"), "    and its stars can be tapped");
    }
    {   // ---- pads
        Mpc m; auto& c = m.c; auto& E = c.eng();
        m.put ("Preset", 1); m.run (900);
        auto last = [&] { return E.lastSlot.load() + 1; };
        const float corner[4][2] = { { -0.8f, 0.8f }, { 0.8f, 0.8f }, { -0.8f, -0.8f }, { 0.8f, -0.8f } };
        std::map<int, int> seen; for (int k = 0; k < 24; ++k) { m.pad (1 + k % 8, 60, 0.8f, 0.8f); m.run (5); ++seen[last()]; m.lift (1 + k % 8, 60); }
        CHECK (seen.size() > 2, "pads off: the comet picks, wherever the finger lands (%d stars)", (int) seen.size());
        m.put ("MPCe Pads", 1); m.run (100); CHECK (m.told ("Vis Pad Corner") == 1, "pads on: ready");
        int wrong = 0;
        for (int k = 0; k < 40; ++k) { const int q = k % 4; m.pad (1 + k % 15, 48 + k, corner[q][0], corner[q][1]); m.run (4); wrong += last() != q + 1; m.lift (1 + k % 15, 48 + k); }
        CHECK (wrong == 0, "each corner plays its own star (%d of 40 wrong)", wrong);
        m.pad (2, 60, 0.8f, -0.8f); m.run (150); CHECK (m.told ("Vis Pad Corner") == 5 && m.told ("Vis Pad X") > 60 && m.told ("Vis Pad Y") < -60, "the page shows the corner and the finger (%g, %g, %g)", m.told ("Vis Pad Corner"), m.told ("Vis Pad X"), m.told ("Vis Pad Y"));
        const uint32_t h1 = E.slotHits[0].load(); m.place (2, -0.8f, 0.8f); m.run (50); CHECK (E.slotHits[0].load() == h1, "Hit: sliding changes nothing"); m.lift (2, 60);
        m.put ("Pad Style", 1); m.run (30); m.pad (2, 60, 0.8f, -0.8f); m.run (20); const uint32_t h2 = E.slotHits[0].load(); m.place (2, -0.8f, 0.8f); m.run (50);
        CHECK (E.slotHits[0].load() == h2 + 1, "Slide: the star of the new corner joins in once"); m.lift (2, 60); m.run (30);
        m.put ("Pad Top Left", 0); m.run (30); seen.clear(); for (int k = 0; k < 24; ++k) { m.pad (3, 60, -0.8f, 0.8f); m.run (4); ++seen[last()]; m.lift (3, 60); }
        CHECK (seen.size() > 2, "a corner set to Comet picks lets it pick (%d stars)", (int) seen.size());
        m.put ("Pad Low Left", 7); m.run (30); m.pad (3, 60, -0.8f, -0.8f); m.run (30); CHECK (E.activeVoices() > 0 && std::isfinite (m.peak), "a corner set to an empty star still plays something"); m.lift (3, 60);
        m.put ("Pad Top Right", 2); m.put ("Arp On", 1); m.put ("Arp Octaves", 3); m.run (30); m.pad (4, 60, 0.8f, 0.8f); wrong = 0; int hits = 0; uint32_t tot = E.totalHits.load();
        for (int k = 0; k < 200; ++k) { m.run (5); if (E.totalHits.load() != tot) { tot = E.totalHits.load(); ++hits; wrong += last() != 2; } }
        CHECK (hits > 3 && wrong == 0, "the arp keeps the corner's star across octaves (%d notes, %d wrong)", hits, wrong); m.lift (4, 60); m.put ("Arp On", 0); m.run (50);
        m.put ("Mod 1 Source", msPadPress); m.put ("Mod 1 Dest", 0); m.put ("Mod 1 Amount", -80); m.pad (5, 60, 0.5f, 0.5f); m.run (20); const float c0 = E.p.cutoff; m.midi (0xD5, 120, 0); m.run (30);
        CHECK (E.p.cutoff < c0 * 0.5f, "pad pressure moves the filter through the matrix (%.0f to %.0f Hz)", c0, E.p.cutoff); m.lift (5, 60);
        m.put ("MPCe Pads", 0); m.run (100); CHECK (m.told ("Vis Pad Corner") == 0, "pads off again"); m.pad (6, 60, 0, 0); m.midi (0xE0, 0, 127); m.run (20); CHECK (m.peak < 4, "and ordinary bend still arrives"); m.lift (6, 60);
    }
    if (argc > 1)
    {   // ---- a project saved by an older version
        FILE* f = std::fopen (argv[1], "rb"); std::vector<uint8_t> s (1 << 20); s.resize (f ? std::fread (s.data(), 1, s.size(), f) : 0); if (f) std::fclose (f);
        Mpc m; m.load (s); m.run (900);
        CHECK (s.size() > 1000 && m.get ("Preset") == 3 && std::fabs (m.get ("Cutoff") - 1234) < 2 && m.get ("S2 On") == 0 && m.get ("Mod 2 Dest") == 26 && m.get ("Arp Step 5") == asFifth, "a project saved in 1.2 opens the same");
        CHECK (m.get ("MPCe Pads") == 0, "    with the pads off"); 
    }
    CHECK (onAudio.load() == 0, "nothing is reported from the audio thread (%d)", onAudio.load());
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
