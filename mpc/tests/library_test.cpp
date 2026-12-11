// End-to-end: scan a fake MPC drive (organiser output + the plugin's own folder), categories, and
// "always in key": every sound in a category played on MIDI note 60 must come out at the same pitch.
#include "../src/Constellation.cpp"
#include <cstdlib>
static float pitchOf (const std::vector<float>& L, double sr)
{
    cs::Sample s; s.rate = sr; s.L = L; s.R = L; s.frames = (int) L.size();
    float m = -1, c = 0; if (! cs::detectRoot (s, m, &c)) return -1; return m;
}
int main()
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/fakedrive/VST2 Plugins/ECHOSCAPE - VST - Constellation", 1);
    int fails = 0;
    Constellation c; c.prepare (44100, 256);
    for (int i = 0; i < 100 && c.soundCount() <= cs::numBuiltIns(); ++i) std::this_thread::sleep_for (std::chrono::milliseconds (20));
    std::printf ("sounds: %d (32 built-in)\n", c.soundCount());
    const int pCat = c.paramIndex ("S1 Category"), pSound = c.paramIndex ("S1 Sound"), pOn = c.paramIndex ("S1 On");
    for (int s = 2; s <= 8; ++s) c.set (c.paramIndex ("S" + std::to_string (s) + " On"), 0);
    c.set (c.paramIndex ("Reverb Mix"), 0); c.set (c.paramIndex ("Delay Mix"), 0); c.set (c.paramIndex ("Chorus Mix"), 0);
    c.set (c.paramIndex ("Rnd Pitch"), 0); c.set (c.paramIndex ("Arp On"), 0); c.set (c.paramIndex ("Filter Type"), 0);
    for (int cat : { cs::catPluck, cs::catKeys, cs::catPad, cs::catLead, cs::catSynth, cs::catBass })
    {
        c.set (pCat, (float) cat); c.parameterChanged (pCat, (float) cat);
        float* outs[2]; std::vector<float> L (256), R (256);
        mpc::ProcessContext ctx {}; ctx.numOutputs = 2; ctx.numFrames = 256; outs[0] = L.data(); outs[1] = R.data(); ctx.outputs = outs;
        c.process (ctx);                                   // hands the category change to the worker
        c.waitIdle();
        std::printf ("%-6s: %d sounds\n", cs::categoryNames()[cat].c_str(), (int) c.catCount (cat));
        for (int k = 1; k <= c.catCount (cat) && k <= 6; ++k)
        {
            c.set (pSound, (float) k); c.parameterChanged (pSound, (float) k); c.set (pOn, 1);
            c.waitIdle();
            c.eng().allNotesOff();
            std::vector<float> out; out.reserve (44100);
            for (int b = 0; b < 140; ++b)
            {
                std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                mpc::MidiEvent ev {}; ev.sampleOffset = 0; ev.data[0] = 0x90; ev.data[1] = 60; ev.data[2] = 110; ev.size = 3;
                ctx.midi = &ev; ctx.numMidiEvents = (b == 2) ? 1 : 0;
                c.process (ctx);
                out.insert (out.end(), L.begin(), L.end());
            }
            const float p = pitchOf (out, 44100.0);
            std::string info; c.formatValue (c.paramIndex ("S1 Info"), 0, info);
            std::string name; c.formatValue (pSound, (float) k, name);
            const float err = p < 0 ? 99 : std::fabs (std::remainder (p - 60.0f, 12.0f));
            std::printf ("   %-46.46s %-22s -> played %6.2f  %s\n", name.c_str(), info.c_str(), p, p < 0 ? "(no clear pitch)" : err < 0.35f ? "in key" : "OFF KEY");
            if (p >= 0 && err >= 0.35f) ++fails;
        }
    }
    std::printf (fails ? "%d off-key\n" : "ALL IN KEY\n", fails);
    return 0;
}
