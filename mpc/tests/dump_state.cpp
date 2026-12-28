// Prints the plugin's state the way the desktop test host's --dump does, for tools/preview.py:
//   dump_state <preset> [Name=value ...] [play]      (values are plain values)
#define CONSTELLATION_MPC_SCREEN
#include "../src/Constellation.cpp"
int main (int argc, char** argv)
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/v12drive/x", 1);
    Constellation c; c.prepare (44100, 256);
    std::vector<float> L (256), R (256);
    auto run = [&] (int blocks, int note = -1) {
        for (int b = 0; b < blocks; ++b) {
            mpc::MidiEvent ev {}; int n = 0;
            if (note >= 0 && b == 0) { ev.data[0] = 0x90; ev.data[1] = (uint8_t) note; ev.data[2] = 100; ev.size = 3; n = 1; }
            float* o[2] = { L.data(), R.data() }; mpc::ProcessContext x {}; x.outputs = o; x.numOutputs = 2; x.numFrames = 256; x.midi = &ev; x.numMidiEvents = n;
            x.transport.valid = true; x.transport.playing = true; x.transport.ppqValid = true; x.transport.tempoValid = true; x.transport.bpm = 120;
            static double ppq = 0; x.transport.ppqPos = ppq; ppq += 256 / 44100.0 * 2; c.process (x); } };
    c.set (c.paramIndex ("Preset"), (float) std::atof (argv[1])); c.waitIdle(); run (4);
    bool play = false;
    for (int k = 2; k < argc; ++k) { std::string kv = argv[k]; if (kv == "play") { play = true; continue; }
        const size_t eq = kv.find ('='); const int i = c.paramIndex (kv.substr (0, eq)); if (i >= 0) c.set (i, (float) std::atof (kv.c_str() + eq + 1)); run (1); }
    c.waitIdle();
    run ((int) (2.3 * 44100 / 256));
    if (play) for (int k : { 60, 64, 67 }) run (20, k);
    for (int i = 0; i < c.numParams(); ++i)
    {
        const auto& p = c.param (i);
        const bool stepped = ! p.choices.empty() || p.kind == mpc::Param::Kind::Int || p.kind == mpc::Param::Kind::Bool;
        const float v = stepped ? c.get (i) : c.getNormalised (i);
        std::printf ("P\t%d\t%g\t%s\t%s\t%g\t%g\n", i, v, c.displayText (i).c_str(), p.name.c_str(), stepped ? p.min : 0.0f, stepped ? p.max : 1.0f);
    }
    std::fflush (stdout); _exit (0);
}
