// Step boxes on the STEPS page, driven through the VST2 entry point the way an MPC does it.
//
// Two things about the MPC matter here (both measured on hardware by the open-mpc project, docs/NOTES.md there):
//  - one tap on a drawn button reaches the plugin as two writes, 30-140 ms apart: the finger going down, then lifting;
//  - a button's picture only follows a value the plugin changes itself once the plugin reports it (audioMasterAutomate).
// Usage: step_tap_test            (exit code 0 = all passed)
#include "../src/Constellation.cpp"
#include <cstdlib>
#include <map>

static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); std::printf (ok_ ? "ok    " : "FAIL  "); std::printf (__VA_ARGS__); std::printf ("\n"); if (! ok_) ++fails; } while (0)

static std::mutex shownMutex;
static std::map<int, float> shown;      // what the MPC's screen was last told, by parameter index
static VstIntPtr hostCallback (AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate)
    {
        { std::lock_guard<std::mutex> l (shownMutex); shown[index] = v; }
        e->setParameter (e, index, v);  // the MPC echoes a reported value straight back
    }
    return 0;
}

struct Mpc
{
    AEffect* e = VSTPluginMain (hostCallback);
    Constellation& c = *static_cast<Constellation*> (e->object);
    Mpc() { e->dispatcher (e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher (e, effSetBlockSize, 0, 128, nullptr, 0); e->dispatcher (e, effMainsChanged, 0, 1, nullptr, 0); run (2200); }
    ~Mpc() { e->dispatcher (e, effClose, 0, 0, nullptr, 0); }
    void run (int ms)       // real time, because the plugin's worker and tap guard use the clock
    {
        float L[128], R[128]; float* io[2] = { L, R };
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms);
        do { e->processReplacing (e, io, io, 128); std::this_thread::sleep_for (std::chrono::microseconds (2900)); } while (std::chrono::steady_clock::now() < end);
    }
    int P (const std::string& n) { const int i = c.paramIndex (n); if (i < 0) { std::printf ("no parameter %s\n", n.c_str()); std::exit (2); } return i; }
    // One finger tap. The button is a toggle: it sends the opposite of the value it had when the finger landed, twice.
    void tap (int step, int gapMs = 100)
    {
        const int t = P ("Step Tap " + std::to_string (step));
        const float to = e->getParameter (e, t) >= 0.5f ? 0.0f : 1.0f;
        e->setParameter (e, t, to); run (gapMs);
        e->setParameter (e, t, to); run (300);
    }
    int step (int s) { return c.getInt (P ("Arp Step " + std::to_string (s))); }
    int picture (int s)     // the frame the MPC is showing in box s, -1 = never told
    {
        std::lock_guard<std::mutex> l (shownMutex);
        const int i = P ("Vis Step " + std::to_string (s)); auto it = shown.find (i);
        return it == shown.end() ? -1 : (int) std::lround (c.param (i).toPlain (it->second));
    }
};

int main()
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/steptap/VST2 Plugins/ECHOSCAPE - VST - Constellation", 1);
    {
        Mpc m; auto& c = m.c;
        c.set (m.P ("Arp Steps"), 16); c.set (m.P ("Arp Step 3"), cs::asAccent); m.run (100);
        for (int gap : { 30, 140, 600 })        // 600 = a slow, deliberate press
        {
            m.tap (3, gap); CHECK (m.step (3) == cs::asRest, "On / Off, %d ms press: a tap mutes the step (type %d)", gap, m.step (3));
            CHECK (m.picture (3) % 8 == cs::asRest, "    and the box shows it (frame %d)", m.picture (3));
            m.tap (3, gap); CHECK (m.step (3) == cs::asAccent, "On / Off, %d ms press: the next tap brings the accent back (type %d)", gap, m.step (3));
            CHECK (m.picture (3) % 8 == cs::asAccent, "    and the box shows it (frame %d)", m.picture (3));
        }
        CHECK (c.getBool (m.P ("Arp On")), "tapping a step turns the arp on");
        c.set (m.P ("Step Tap Mode"), 1);
        for (int k = 1; k <= 8; ++k) { m.tap (3); CHECK (m.step (3) == (cs::asAccent + k) % 8, "Cycle: tap %d moves one type on (type %d)", k, m.step (3)); }
        c.set (m.P ("Step Tap Mode"), 0);
        // every box, and only that box
        for (int s = 1; s <= 16; ++s) c.set (m.P ("Arp Step " + std::to_string (s)), cs::asOn);
        for (int s = 1; s <= 16; ++s)
        {
            m.tap (s, 30); int others = 0;
            for (int o = 1; o <= 16; ++o) others += o != s && m.step (o) != cs::asOn;
            if (m.step (s) != cs::asRest || others) CHECK (false, "box %d: type %d, %d other boxes changed", s, m.step (s), others);
            m.tap (s, 30); if (m.step (s) != cs::asOn) CHECK (false, "box %d does not come back", s);
        }
        std::printf ("ok    all 16 boxes tried\n");
        // two boxes at once
        const int a = m.P ("Step Tap 1"), b = m.P ("Step Tap 2");
        const float va = 1 - m.e->getParameter (m.e, a), vb = 1 - m.e->getParameter (m.e, b);
        m.e->setParameter (m.e, a, va); m.e->setParameter (m.e, b, vb); m.run (60); m.e->setParameter (m.e, a, va); m.e->setParameter (m.e, b, vb); m.run (300);
        CHECK (m.step (1) == cs::asRest && m.step (2) == cs::asRest, "two fingers mute two boxes");
        // a saved project comes back with the same steps, whatever the tap switches were left at
        m.tap (5); m.tap (7); m.tap (7); m.tap (9);
        void* p = nullptr; const VstIntPtr size = m.e->dispatcher (m.e, effGetChunk, 0, 0, &p, 0);
        std::vector<uint8_t> state ((uint8_t*) p, (uint8_t*) p + size);
        std::vector<int> want; for (int s = 1; s <= 16; ++s) want.push_back (m.step (s));
        Mpc n; n.e->dispatcher (n.e, effSetChunk, 0, (VstIntPtr) state.size(), state.data(), 0); n.run (500);
        std::vector<int> got; for (int s = 1; s <= 16; ++s) got.push_back (n.step (s));
        CHECK (want == got, "a restored project keeps its steps");
        // the same, with audio blocks running in the middle of the restore
        std::atomic<bool> stop { false };
        int bad = 0;
        {
            Mpc r; std::thread audio ([&] { float L[32], R[32]; float* io[2] = { L, R }; while (! stop.load()) r.e->processReplacing (r.e, io, io, 32); });
            for (int k = 0; k < 40; ++k)
            {
                r.e->dispatcher (r.e, effSetProgram, 0, 0, nullptr, 0); std::this_thread::sleep_for (std::chrono::milliseconds (5));
                r.e->dispatcher (r.e, effSetChunk, 0, (VstIntPtr) state.size(), state.data(), 0); std::this_thread::sleep_for (std::chrono::milliseconds (5));
                for (int s = 1; s <= 16; ++s) bad += r.step (s) != want[(size_t) s - 1];
            }
            stop = true; audio.join();
        }
        CHECK (bad == 0, "restoring while audio runs never flips a step (%d wrong)", bad);
        n.run (400); const int before = n.step (5); n.tap (5); CHECK (n.step (5) != before, "boxes work after a restore");
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
