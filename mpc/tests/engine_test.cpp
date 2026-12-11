// Offline engine test: renders demo WAVs and checks slot switching, arp and stability.
#include "../src/core/Engine.h"
#include <cstdio>
#include <vector>
#include <memory>
using namespace cs;
static void wav (const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path, "wb"); if (! f) return;
    const uint32_t n = (uint32_t) L.size(), data = n * 4, riff = 36 + data; const uint16_t ch = 2, bits = 16, fmt = 1, ba = 4; const uint32_t br = sr * 4, fl = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&fl, 4, 1, f); std::fwrite (&fmt, 2, 1, f);
    std::fwrite (&ch, 2, 1, f); std::fwrite (&sr, 4, 1, f); std::fwrite (&br, 4, 1, f); std::fwrite (&ba, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&data, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i) { int16_t a = (int16_t) std::clamp (L[i] * 32767.0f, -32767.0f, 32767.0f), b = (int16_t) std::clamp (R[i] * 32767.0f, -32767.0f, 32767.0f); std::fwrite (&a, 2, 1, f); std::fwrite (&b, 2, 1, f); }
    std::fclose (f);
}
int main()
{
    const int sr = 44100; int fails = 0;
    std::vector<std::shared_ptr<const Sample>> keep;
    for (int i = 0; i < numBuiltIns(); ++i) keep.push_back (makeBuiltIn (i, sr));
    struct Demo { const char* name; int slots[8]; bool arp; int pick; };
    Demo demos[] = { { "demo_galaxy_bells.wav", { 2, 9, 21, 26, 20, 7, 0, 0 }, false, pmNoRepeat },
                     { "demo_chiptune_arp.wav", { 3, 4, 5, 6, 28, 32, 0, 0 }, true, pmCycleUp },
                     { "demo_hyperpop.wav", { 13, 1, 21, 32, 25, 4, 2, 28 }, true, pmShuffle } };
    for (auto& d : demos)
    {
        Engine e; e.prepare (sr);
        for (int s = 0; s < 8; ++s) { e.p.slot[s].on = d.slots[s] > 0; if (d.slots[s]) e.setSample (s, keep[(size_t) d.slots[s] - 1].get()); }
        e.p.pickMode = d.pick; e.p.arpOn = d.arp; e.p.arpOctaves = 2; e.p.arpMode = d.arp && d.pick == pmCycleUp ? amTrill : amUpDown;
        e.p.revMix = 0.25f; e.p.delayMix = 0.15f; e.p.rndPan = 0.4f; e.p.rndPitchCents = 5;
        const int len = sr * 6; std::vector<float> L (len), R (len);
        const int chords[4][3] = { { 60, 64, 67 }, { 57, 60, 64 }, { 65, 69, 72 }, { 67, 71, 74 } };
        uint32_t lastHits[8] {}; int used = 0; float peak = 0;
        for (int pos = 0, blk = 0; pos < len; pos += 128, ++blk)
        {
            e.setTransport (true, pos / (double) sr * 2.0, 120.0);
            const int bar = pos / (sr * 3 / 2);
            if (pos % (sr * 3 / 2) == 0 || (d.arp == false && pos % (sr / 4) < 128))
            {
                e.allNotesOff();
                if (d.arp) for (int k : chords[bar % 4]) e.noteOn (k, 0.9f);
                else e.noteOn (chords[bar % 4][(pos / (sr / 4)) % 3] + 12 * ((pos / sr) % 2), 0.85f);
            }
            const int n = std::min (128, len - pos);
            e.process (&L[(size_t) pos], &R[(size_t) pos], n);
            for (int s = 0; s < 8; ++s) { const uint32_t h = e.slotHits[s].load(); if (h != lastHits[s]) { used |= 1 << s; lastHits[s] = h; } }
        }
        for (int i = 0; i < len; ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) { ++fails; break; } peak = std::max (peak, std::max (std::fabs (L[i]), std::fabs (R[i]))); }
        int nUsed = 0; for (int s = 0; s < 8; ++s) nUsed += (used >> s) & 1;
        std::printf ("%-24s peak %.2f  slots used %d  hits %u\n", d.name, peak, nUsed, e.totalHits.load());
        if (nUsed < 3 || peak < 0.05f || peak > 1.01f) ++fails;
        wav (d.name, L, R, sr);
    }
    std::printf (fails ? "FAIL %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
