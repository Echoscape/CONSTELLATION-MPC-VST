// v1.2: presets resolve and play, FX presets, step taps (On/Off and Cycle), mod matrix, step block display
#include "../src/Constellation.cpp"
#include <cstdlib>
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); ++fails; } } while (0)
struct Host
{
    Constellation c; std::vector<float> L, R; mpc::MidiEvent ev[4]; int nev = 0; double ppq = 0;
    Host() { c.prepare (44100, 256); L.resize (256); R.resize (256); }
    float block (int note = -1, bool off = false)
    {
        nev = 0;
        if (note >= 0) { auto& e = ev[nev++]; e = {}; e.sampleOffset = 0; e.data[0] = (uint8_t) (off ? 0x80 : 0x90); e.data[1] = (uint8_t) note; e.data[2] = off ? 0 : 100; e.size = 3; }
        float* outs[2] = { L.data(), R.data() };
        mpc::ProcessContext ctx {}; ctx.outputs = outs; ctx.numOutputs = 2; ctx.numFrames = 256; ctx.midi = ev; ctx.numMidiEvents = nev;
        ctx.transport.valid = true; ctx.transport.playing = true; ctx.transport.ppqValid = true; ctx.transport.tempoValid = true; ctx.transport.bpm = 120; ctx.transport.ppqPos = ppq;
        ppq += 256 / 44100.0 * 2.0;
        c.process (ctx);
        float pk = 0; for (int i = 0; i < 256; ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) return 1e9f; pk = std::max ({ pk, std::fabs (L[i]), std::fabs (R[i]) }); }
        return pk;
    }
    int P (const char* n) { const int i = c.paramIndex (n); if (i < 0) { std::printf ("no param %s\n", n); ++fails; } return i; }
};
int main()
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/v12drive/VST2 Plugins/ECHOSCAPE - VST - Constellation", 1);
    Host h; auto& c = h.c;
    for (auto& b : c.unresolvedNames()) { std::printf ("unresolved: %s\n", b.c_str()); ++fails; }
    std::printf ("presets: %d, params: %d, built-ins: %d\n", c.presetCount(), c.numParams(), cs::numBuiltIns());
    // every preset plays a short phrase cleanly
    for (int i = 0; i < c.presetCount(); ++i)
    {
        c.set (h.P ("Preset"), (float) (i + 1)); c.waitIdle();
        float pk = 0; double e = 0;
        const int notes[4] = { 48, 55, 60, 63 };
        for (int b = 0; b < 520; ++b)
        {
            const int k = b / 130;
            const float p = h.block (b % 130 == 0 ? notes[k] : (b % 130 == 100 ? notes[k] : -1), b % 130 == 100);
            pk = std::max (pk, p); for (int j = 0; j < 256; ++j) e += h.L[(size_t) j] * h.L[(size_t) j];
        }
        for (int b = 0; b < 400; ++b) h.block();   // let tails die before the next preset
        const double rms = std::sqrt (e / (520.0 * 256));
        std::printf ("%2d %-26s peak %.2f rms %.3f\n", i + 1, c.presetName (i).c_str(), pk, rms);
        CHECK (pk < 4.0f && pk > 0.01f, "preset %s level (peak %.2f)", c.presetName (i).c_str(), pk);
    }
    c.set (h.P ("Preset"), 13); c.waitIdle();   // Init
    // FX presets
    c.set (h.P ("Drive Preset"), 2); h.block();
    CHECK (std::fabs (c.get (h.P ("Drive")) - 30) < 0.5f && c.getInt (h.P ("Drive Type")) == 3, "Drive preset Warm Tube");
    c.set (h.P ("Reverb Preset"), 5); h.block();
    CHECK (std::fabs (c.get (h.P ("Reverb Size")) - 10) < 0.2f && std::fabs (c.get (h.P ("Reverb Mix")) - 40) < 0.5f, "Reverb preset Cathedral");
    c.set (h.P ("Delay Preset"), 5); h.block();
    CHECK (c.getInt (h.P ("Delay Sync")) == 0 && std::fabs (c.get (h.P ("Delay Ms")) - 90) < 1, "Delay preset Slapback");
    // step taps: On / Off
    const int s3 = h.P ("Arp Step 3"), t3 = h.P ("Step Tap 3");
    // (how the MPC delivers a tap is covered in step_tap_test.cpp; here: every change of the switch is one tap)
    auto tap = [&] { std::this_thread::sleep_for (std::chrono::milliseconds (320)); c.set (t3, c.getBool (t3) ? 0.0f : 1.0f); h.block(); };
    c.set (s3, cs::asAccent);
    tap(); CHECK (c.getInt (s3) == cs::asRest, "tap 1 -> rest (got %d)", c.getInt (s3));
    CHECK (c.getBool (h.P ("Arp On")), "tapping a step turns the arp on");
    tap(); CHECK (c.getInt (s3) == cs::asAccent, "tap 2 -> accent comes back (got %d)", c.getInt (s3));
    // Cycle
    c.set (h.P ("Step Tap Mode"), 1);
    int seen = 0; for (int k = 0; k < 8; ++k) { tap(); seen |= 1 << c.getInt (s3); }
    CHECK (seen == 0xFF && c.getInt (s3) == cs::asAccent, "cycle visits all 8 types and wraps (mask %x, now %d)", seen, c.getInt (s3));
    // step block display: type + playing / past length
    c.set (h.P ("Arp Steps"), 8); for (int b = 0; b < 60; ++b) h.block();
    CHECK (c.getInt (h.P ("Vis Step 3")) % 8 == cs::asAccent, "block 3 shows its type");
    CHECK (c.getInt (h.P ("Vis Step 12")) / 8 == 2, "block 12 is past the 8-step length (got %d)", c.getInt (h.P ("Vis Step 12")));
    // mod matrix: LFO A -> Cutoff moves the engine's cutoff, the knob stays put
    c.set (h.P ("Cutoff"), 1500); c.set (h.P ("Filter Type"), 1);
    c.set (h.P ("Mod 1 Source"), msLfoA); c.set (h.P ("Mod 1 Dest"), 0); c.set (h.P ("Mod 1 Amount"), 40); c.set (h.P ("LFO A Sync"), 5);
    float lo = 1e9f, hi = 0;
    for (int b = 0; b < 400; ++b) { h.block(); lo = std::min (lo, c.eng().p.cutoff); hi = std::max (hi, c.eng().p.cutoff); }
    std::printf ("mod LFO A -> Cutoff: engine cutoff %.0f .. %.0f Hz (knob %.0f)\n", lo, hi, c.get (h.P ("Cutoff")));
    CHECK (lo < 900 && hi > 2500 && std::fabs (c.get (h.P ("Cutoff")) - 1500) < 2, "LFO sweeps cutoff");
    // velocity -> S1 Level
    c.set (h.P ("Mod 1 Source"), 0);
    c.set (h.P ("Mod 2 Source"), msVelocity); c.set (h.P ("Mod 2 Dest"), 35 /* Reverb Mix */); c.set (h.P ("Mod 2 Amount"), 50);
    h.block (60); const float rv = c.eng().p.revMix; h.block (60, true);
    CHECK (rv > 0.3f, "velocity -> reverb mix (%.2f)", rv);
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails;
}
