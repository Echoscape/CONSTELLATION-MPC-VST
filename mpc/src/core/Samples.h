// Constellation (ECHOSCAPE) - sample containers, root-note detection and the 32 built-in one-shots.
// The built-ins are synthesised from scratch when the plugin opens (no sample files ship with it),
// all rooted on C3 (MIDI 60) so they play in tune across the keyboard.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace cs {

constexpr double kTwoPi = 6.283185307179586;

struct Sample
{
    std::vector<float> L, R;
    double rate = 44100.0;
    int frames = 0;
    float root = 60.0f;          // detected (or built-in) root note
    bool rootDetected = false;
    std::string name;
};
using SamplePtr = std::shared_ptr<const Sample>;

// ---------------------------------------------------------------- root detection
// YIN on several windows after the attack, octave-error guard, median of the agreeing windows.
// midi = detected note (fractional: keeps the sample's fine tuning), conf = 0..1. False if no clear pitch.
inline bool yinWindow (const std::vector<double>& x, int start, int W, double rate, double& hz, double& ap)
{
    const int maxLag = std::min (W - 1, (int) (rate / 30.0)), minLag = std::max (2, (int) (rate / 1500.0));
    if (start + W + maxLag > (int) x.size()) return false;
    std::vector<double> d ((size_t) maxLag + 1, 0.0), cm ((size_t) maxLag + 1, 1.0);
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        double sum = 0;
        const double* a = x.data() + start; const double* b = a + tau;
        for (int i = 0; i < W; i += 2) { const double dd = a[i] - b[i]; sum += dd * dd; }
        d[(size_t) tau] = sum;
    }
    double run = 0;
    for (int tau = 1; tau <= maxLag; ++tau) { run += d[(size_t) tau]; cm[(size_t) tau] = run > 0 ? d[(size_t) tau] * tau / run : 1.0; }
    int best = -1;
    for (int tau = minLag; tau < maxLag; ++tau)
        if (cm[(size_t) tau] < 0.12) { while (tau + 1 < maxLag && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau; best = tau; break; }
    if (best < 0)
    {
        int t = minLag; for (int k = minLag; k < maxLag; ++k) if (cm[(size_t) k] < cm[(size_t) t]) t = k;
        if (cm[(size_t) t] > 0.35) return false;
        best = t;
    }
    for (int k : { 4, 3, 2 })        // a half / third / quarter lag that is nearly as periodic is the real pitch
    {
        const int t2 = (int) std::lround ((double) best / k);
        if (t2 < minLag + 1) continue;
        int tk = std::max (minLag, t2 - 2);
        for (int q = std::max (minLag, t2 - 2); q <= std::min (maxLag - 1, t2 + 2); ++q) if (cm[(size_t) q] < cm[(size_t) tk]) tk = q;
        if (cm[(size_t) tk] < std::min (0.2, cm[(size_t) best] + 0.08)) { best = tk; break; }
    }
    double t = best;
    if (best > 1 && best < maxLag)
    {
        const double y0 = cm[(size_t) best - 1], y1 = cm[(size_t) best], y2 = cm[(size_t) best + 1], den = y0 - 2 * y1 + y2;
        if (std::fabs (den) > 1e-12) t += 0.5 * (y0 - y2) / den;
    }
    hz = rate / t; ap = cm[(size_t) best];
    return true;
}

inline bool detectRoot (const Sample& s, float& midi, float* confOut = nullptr)
{
    const int n = s.frames;
    if (n < 4096) return false;
    float pk = 0; for (int i = 0; i < std::min (n, (int) s.rate); ++i) pk = std::max (pk, std::fabs (0.5f * (s.L[(size_t) i] + s.R[(size_t) i])));
    if (pk < 1e-3f) return false;
    int a = 0; while (a < n && std::fabs (0.5f * (s.L[(size_t) a] + s.R[(size_t) a])) < pk * 0.3f) ++a;
    std::vector<double> x ((size_t) n);
    for (int i = 0; i < n; ++i) x[(size_t) i] = 0.5 * (s.L[(size_t) i] + s.R[(size_t) i]);
    struct R { double m, ap; };
    std::vector<R> res;
    for (double h : { 0.04, 0.12, 0.25, 0.45 })
    {
        double hz, ap;
        if (yinWindow (x, a + (int) (s.rate * h), 2048, s.rate, hz, ap)) res.push_back ({ 69.0 + 12.0 * std::log2 (hz / 440.0), ap });
    }
    if (res.empty()) return false;
    std::sort (res.begin(), res.end(), [] (const R& p, const R& q) { return p.m < q.m; });
    // the largest group of windows within a semitone of each other
    size_t bestLo = 0, bestN = 0;
    for (size_t i = 0; i < res.size(); ++i)
    {
        size_t j = i; while (j + 1 < res.size() && res[j + 1].m - res[j].m < 0.6) ++j;
        if (j - i + 1 > bestN) { bestN = j - i + 1; bestLo = i; }
    }
    double minAp = 1; for (size_t k = bestLo; k < bestLo + bestN; ++k) minAp = std::min (minAp, res[k].ap);
    midi = (float) res[bestLo + bestN / 2].m;
    const float conf = (float) (std::max (0.0, 1.0 - minAp * 3.0) * (double) bestN / (double) res.size());
    if (confOut) *confOut = conf;
    midi = std::clamp (midi, 18.0f, 108.0f);
    return true;
}

// ---------------------------------------------------------------- built-ins
inline const std::vector<std::string>& builtInNames()
{
    static const std::vector<std::string> n = {
        "Star Pluck", "Glass Bell", "Chip Square", "Chip Pulse 25", "Chip Pulse 12", "Chip Triangle", "Kalimba", "Marimba",
        "Music Box", "Comet EP", "Soft Keys", "Vapor Stab", "Hyper Pluck", "Koto", "Nylon", "Vox Ah",
        "Bass Pluck", "Sub Boop", "Steel Pan", "Nebula Bell", "Celesta", "Organ Blip", "Brass Stab", "Laser Zap",
        "Sync Lead", "Saturn Bell", "Wood Flute", "Pixel Arp", "Moon Harp", "Quasar Chord", "Dream Piano", "Orbit Blip",
        // v1.2
        "808 Boom", "808 Punch", "808 Dirty", "Sub Bass", "Reese Bass", "Acid Bass", "Chip Bass", "Grand Piano",
        "Lo-fi Piano", "Toy Piano", "Tubular Bell", "Crystal Bell", "Bright Pluck", "Chip Lead", "Chip Arp Major", "Chip Bell" };
    return n;
}
inline int numBuiltIns() { return (int) builtInNames().size(); }

namespace detail {
struct Rng { uint32_t s = 1; float bi() { s = s * 1664525u + 1013904223u; return ((s >> 9) / 4194304.0f) - 1.0f; } };

inline float polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}
// band-limited saw / pulse
inline float saw (double& ph, double dt) { ph += dt; if (ph >= 1) ph -= 1; return (float) (2 * ph - 1) - polyBlep (ph, dt); }
inline float pulse (double& ph, double dt, double w)
{
    ph += dt; if (ph >= 1) ph -= 1;
    float v = ph < w ? 1.0f : -1.0f;
    v += polyBlep (ph, dt);
    double t2 = ph - w; if (t2 < 0) t2 += 1;
    v -= polyBlep (t2, dt);
    return v;
}
inline float env (double t, double att, double dec) { return (float) ((t < att ? t / att : std::exp (-(t - att) / dec))); }

struct Lp  // one-pole + resonant-ish two-pole (simple SVF)
{
    double ic1 = 0, ic2 = 0;
    float run (float x, double fc, double q, double sr)
    {
        const double g = std::tan (3.14159265 * std::min (fc, sr * 0.45) / sr), k = 1.0 / q;
        const double a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return (float) v2;
    }
};
} // namespace detail

// v1.2 built-ins (32...47). Basses are rendered low and rooted there, so they keep their weight when played low.
inline float extraRoot (int k) { switch (k) { case 0: case 1: case 2: case 3: case 4: case 6: return 36.0f; case 5: return 48.0f; default: return 60.0f; } }
inline double extraLength (int k) { switch (k) { case 0: case 2: return 2.6; case 1: return 1.6; case 7: case 8: return 3.2; case 10: return 4.5; case 11: return 3.0; default: return 1.8; } }
inline float renderExtra (int k, double t, double sr, double* p, detail::Lp& lp, detail::Lp& lp2, detail::Rng& rng)
{
    using namespace detail;
    const double f = 440.0 * std::pow (2.0, (extraRoot (k) - 69.0) / 12.0);   // MIDI 60 (C3 on the MPC) = 261.6 Hz
    const double dt = f / sr;
    auto partials = [&] (const double* ratio, const double* amp, const double* dec, int n, double detune)
    {
        double a = 0;
        for (int i = 0; i < n; ++i) a += amp[i] * std::sin (kTwoPi * f * ratio[i] * (1.0 + detune * i) * t) * std::exp (-t / dec[i]);
        return a;
    };
    switch (k)
    {
        case 0: case 1: case 2: { // 808s: sine with a fast pitch drop, long body; Punch is shorter with more click, Dirty is driven
            const double drop = k == 1 ? 3.0 : 1.6, dropT = k == 1 ? 0.018 : 0.035;
            p[0] += f * (1.0 + drop * std::exp (-t / dropT)) / sr; if (p[0] >= 1) p[0] -= 1;
            const double body = std::exp (-t / (k == 1 ? 0.45 : 0.9)) * (t < 0.002 ? t / 0.002 : 1.0);
            double v = std::sin (kTwoPi * p[0]) * body;
            v += (k == 1 ? 0.5 : 0.25) * std::exp (-t / 0.004) * rng.bi();                       // click
            if (k == 0) v = std::tanh (v * 1.6) / std::tanh (1.6);
            if (k == 1) v = std::tanh (v * 2.2) / std::tanh (2.2);
            if (k == 2) v = lp.run ((float) std::tanh (v * 6.0), 2600, 0.8, sr) * 0.9;
            return (float) v; }
        case 3: return (float) (std::sin (kTwoPi * f * t) * (t < 0.008 ? t / 0.008 : 1.0) * (t < 1.4 ? 1.0 : std::exp (-(t - 1.4) / 0.12)) * 0.9);
        case 4: { const float a = saw (p[0], dt * 1.007) + saw (p[1], dt * 0.993) + 0.6f * (float) std::sin (kTwoPi * f * t);   // Reese
                  return lp.run (a * 0.4f, 380 + 220 * std::sin (kTwoPi * 0.4 * t), 1.1, sr) * (t < 0.01 ? (float) (t / 0.01) : 1.0f) * (t < 1.5 ? 1.0f : env (t - 1.5, 0.001, 0.12)); }
        case 5: { const float a = saw (p[0], dt);                                                                                  // Acid
                  return lp.run (a, 180 + 3200 * std::exp (-t / 0.09), 7.0, sr) * env (t, 0.002, 0.5) * 0.7f; }
        case 6: { p[0] += dt; if (p[0] >= 1) p[0] -= 1;                                                                           // NES triangle bass
                  const double q = std::floor ((p[0] < 0.5 ? p[0] * 4 - 1 : 3 - p[0] * 4) * 8) / 8;
                  return (float) q * 0.7f * (t < 0.003 ? (float) (t / 0.003) : 1.0f) * (t < 1.2 ? 1.0f : env (t - 1.2, 0.001, 0.15)); }
        case 7: case 8: { // Grand Piano: stretched partials, faster decay up high, a soft hammer; Lo-fi adds wow and a darker top
            static const double r[8] = { 1, 2.002, 3.006, 4.012, 5.02, 6.03, 7.045, 8.06 };
            static const double a[8] = { 1, 0.55, 0.32, 0.2, 0.12, 0.08, 0.05, 0.03 };
            static const double d[8] = { 2.6, 1.6, 1.1, 0.8, 0.6, 0.45, 0.35, 0.28 };
            double v = 0;
            const double wow = k == 8 ? 0.004 * std::sin (kTwoPi * 0.9 * t) : 0.0;
            for (int i = 0; i < 8; ++i) v += a[i] * std::sin (kTwoPi * f * r[i] * (1.0 + wow) * t + 0.3 * i) * std::exp (-t / d[i]);
            v += 0.25 * std::exp (-t / 0.006) * lp2.run (rng.bi(), 3000, 0.7, sr);
            v *= (t < 0.002 ? t / 0.002 : 1.0) * 0.45;
            if (k == 8) v = lp.run ((float) v, 3200, 0.7, sr) + 0.012 * rng.bi() * std::exp (-t / 2.0);
            return (float) v; }
        case 9: { static const double r[4] = { 1, 3.9, 9.4, 13.1 }, a[4] = { 1, 0.45, 0.2, 0.1 }, d[4] = { 0.9, 0.25, 0.08, 0.05 };  // Toy Piano (struck rods)
                  return (float) (partials (r, a, d, 4, 0) * (t < 0.001 ? t / 0.001 : 1.0) * 0.5); }
        case 10: { static const double r[6] = { 1, 2.76, 5.4, 8.93, 13.34, 18.64 }, a[6] = { 1, 0.6, 0.4, 0.25, 0.15, 0.1 }, d[6] = { 4.0, 2.8, 1.8, 1.2, 0.8, 0.5 };
                   return (float) ((partials (r, a, d, 6, 0) + 0.2 * std::sin (kTwoPi * f * 0.5 * t) * std::exp (-t / 3.0)) * 0.35); }   // Tubular Bell
        case 11: { const double m = std::sin (kTwoPi * f * 7.0 * t) * 1.6 * std::exp (-t / 0.25);                                   // Crystal Bell (FM, glassy top)
                   return (float) ((std::sin (kTwoPi * f * 2 * t + m) * std::exp (-t / 1.6) * 0.5 + std::sin (kTwoPi * f * 4.01 * t) * 0.18 * std::exp (-t / 0.7))); }
        case 12: { const float a = pulse (p[0], dt, 0.3) + 0.6f * saw (p[1], dt * 2.002);                                          // Bright Pluck
                   return lp.run (a * 0.4f, 600 + 9000 * std::exp (-t / 0.07), 1.4, sr) * env (t, 0.001, 0.28); }
        case 13: { const double vib = 1.0 + (t > 0.25 ? 0.012 * std::sin (kTwoPi * 6.0 * t) * std::min (1.0, (t - 0.25) * 4) : 0.0);   // NES lead with delayed vibrato
                   const double w = 0.5 - 0.375 * std::min (1.0, t / 0.6);                                                          // duty slides 50% -> 12.5%
                   return pulse (p[0], dt * vib, w) * 0.32f * (t < 0.003 ? (float) (t / 0.003) : 1.0f) * (t < 1.3 ? 1.0f : env (t - 1.3, 0.001, 0.15)); }
        case 14: { const int step = (int) (t / 0.033) % 4; static const double iv[4] = { 1.0, 1.259921, 1.498307, 2.0 };           // major arp: root 3rd 5th octave
                   return pulse (p[0], dt * iv[step], 0.5) * 0.3f * env (t, 0.001, 0.8); }
        case 15: { const double e = std::exp (-t / 0.09);                                                                          // 8-bit bell: square with a built-in echo
                   double v = (std::fmod (t * f, 1.0) < 0.5 ? 1 : -1) * e;
                   for (int r = 1; r <= 3; ++r) { const double tr = t - 0.18 * r; if (tr > 0) v += (std::fmod (tr * f, 1.0) < 0.5 ? 1 : -1) * std::exp (-tr / 0.09) * std::pow (0.45, r); }
                   return (float) v * 0.3f; }
        default: return 0.0f;
    }
}

inline std::shared_ptr<Sample> makeBuiltIn (int which, double sr = 44100.0)
{
    using namespace detail;
    auto s = std::make_shared<Sample>();
    s->rate = sr; s->root = 60.0f; s->rootDetected = true;
    s->name = builtInNames()[(size_t) std::clamp (which, 0, numBuiltIns() - 1)];
    const double f = 261.6255653;               // C3 = MIDI 60
    double len = 1.6;
    switch (which) { case 1: case 8: case 19: case 20: case 25: len = 3.0; break; case 11: case 29: case 30: len = 2.4; break; case 17: len = 1.2; break; default: break; }
    if (which >= 32) { len = extraLength (which - 32); s->root = extraRoot (which - 32); }
    const int n = (int) (len * sr);
    s->L.assign ((size_t) n, 0.0f); s->R.assign ((size_t) n, 0.0f); s->frames = n;
    Rng rng; rng.s = 77u + (uint32_t) which * 131u;
    double p[8] = {}; Lp lp, lp2;
    const double dt = f / sr;
    auto fm = [&] (double t, double ratio, double index, double decI, double decA)
    {
        const double m = std::sin (kTwoPi * f * ratio * t) * index * std::exp (-t / decI);
        return std::sin (kTwoPi * f * t + m) * std::exp (-t / decA);
    };
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        float l = 0, r = 0, m = 0;
        if (which >= 32) m = renderExtra (which - 32, t, sr, p, lp, lp2, rng);
        else switch (which)
        {
            case 0: { // Star Pluck: detuned saws through a closing low-pass
                const float a = saw (p[0], dt * 1.003) + saw (p[1], dt * 0.997);
                m = lp.run (a * 0.5f, 300 + 7000 * std::exp (-t / 0.12), 1.2, sr) * env (t, 0.002, 0.45); break; }
            case 1: m = (float) (fm (t, 3.5, 2.2, 0.6, 1.4) * 0.7 + std::sin (kTwoPi * f * 2 * t) * 0.2 * std::exp (-t / 0.8)); break;
            case 2: m = pulse (p[0], dt, 0.5) * 0.35f * (t < 0.9 ? 1.0f : env (t - 0.9, 0.001, 0.15)) * (t < 0.003 ? (float) (t / 0.003) : 1.0f); break;
            case 3: m = pulse (p[0], dt, 0.25) * 0.35f * (t < 0.9 ? 1.0f : env (t - 0.9, 0.001, 0.15)) * (t < 0.003 ? (float) (t / 0.003) : 1.0f); break;
            case 4: m = pulse (p[0], dt, 0.125) * 0.35f * (t < 0.9 ? 1.0f : env (t - 0.9, 0.001, 0.15)) * (t < 0.003 ? (float) (t / 0.003) : 1.0f); break;
            case 5: { p[0] += dt; if (p[0] >= 1) p[0] -= 1; const double q = std::floor ((p[0] < 0.5 ? p[0] * 4 - 1 : 3 - p[0] * 4) * 8) / 8; // stepped like the NES
                      m = (float) q * 0.5f * (t < 0.9 ? 1.0f : env (t - 0.9, 0.001, 0.15)) * (t < 0.003 ? (float) (t / 0.003) : 1.0f); break; }
            case 6: m = (float) ((std::sin (kTwoPi * f * t) + 0.3 * std::sin (kTwoPi * f * 5.4 * t) * std::exp (-t / 0.05)) * std::exp (-t / 0.5) * (t < 0.001 ? t / 0.001 : 1.0)) * 0.6f; break;
            case 7: m = (float) ((std::sin (kTwoPi * f * t) + 0.5 * std::sin (kTwoPi * f * 4 * t) * std::exp (-t / 0.08) + 0.2 * std::sin (kTwoPi * f * 10 * t) * std::exp (-t / 0.02)) * std::exp (-t / 0.35)) * 0.55f; break;
            case 8: m = (float) (fm (t, 5.0, 1.3, 0.3, 1.6) * 0.6 + std::sin (kTwoPi * f * 4 * t) * 0.25 * std::exp (-t / 0.5)); break;
            case 9: m = (float) (fm (t, 1.0, 1.8, 0.4, 1.0) * 0.55 + fm (t, 14.0, 0.6, 0.02, 0.4) * 0.15); break;
            case 10: { const float a = pulse (p[0], dt, 0.35) * 0.5f + (float) std::sin (kTwoPi * f * t) * 0.5f;
                       m = lp.run (a, 900 + 2000 * std::exp (-t / 0.3), 0.8, sr) * env (t, 0.004, 0.7) * 0.8f; break; }
            case 11: { float a = 0; for (int k = 0; k < 5; ++k) a += saw (p[k], dt * (1.0 + (k - 2) * 0.006)); // Vapor Stab
                       m = lp.run (a * 0.22f, 1400 + 1800 * std::exp (-t / 0.4), 0.9, sr) * env (t, 0.03, 0.9) * 0.9f; break; }
            case 12: { float a = 0; for (int k = 0; k < 7; ++k) a += saw (p[k], dt * (1.0 + (k - 3) * 0.009));
                       m = lp.run (a * 0.17f, 500 + 9000 * std::exp (-t / 0.09), 1.0, sr) * env (t, 0.001, 0.3); break; }
            case 13: case 14: case 28: { // Karplus-Strong family: Koto, Nylon, Moon Harp
                static thread_local std::vector<float> ks; static thread_local int kp = 0;
                const int L = (int) std::lround (sr / f);
                if (i == 0) { ks.assign ((size_t) L, 0.0f); for (auto& v : ks) v = rng.bi(); kp = 0; if (which == 14) for (int k = 1; k < L; ++k) ks[(size_t) k] = 0.5f * (ks[(size_t) k] + ks[(size_t) k - 1]); }
                const float cur = ks[(size_t) kp], nxt = ks[(size_t) ((kp + 1) % L)];
                const float damp = which == 13 ? 0.996f : (which == 14 ? 0.994f : 0.998f);
                ks[(size_t) kp] = damp * 0.5f * (cur + nxt); kp = (kp + 1) % L;
                m = cur * (which == 28 ? 0.45f : 0.6f); break; }
            case 15: { // Vox Ah: pulse through two formants
                const float src = pulse (p[0], dt, 0.2) * 0.5f;
                m = (lp.run (src, 750, 6.0, sr) * 0.6f + lp2.run (src, 1150, 7.0, sr) * 0.4f) * env (t, 0.05, 0.9) * 0.8f; break; }
            case 16: { const float a = saw (p[0], dt * 0.5);
                       m = lp.run (a, 120 + 2500 * std::exp (-t / 0.06), 2.0, sr) * env (t, 0.002, 0.35) * 0.8f; break; }
            case 17: { const double pf = f * 0.5 * (1.0 + 1.5 * std::exp (-t / 0.03)); p[0] += pf / sr; m = (float) (std::sin (kTwoPi * p[0]) * env (t, 0.002, 0.4)) * 0.8f; break; }
            case 18: m = (float) ((std::sin (kTwoPi * f * t) + 0.5 * std::sin (kTwoPi * f * 2.0 * t) + 0.35 * std::sin (kTwoPi * f * 3.95 * t) * std::exp (-t / 0.3)) * std::exp (-t / 0.6)) * 0.45f; break;
            case 19: m = (float) (fm (t, 2.76, 2.5, 0.8, 1.8) * 0.4 + fm (t, 5.4, 1.0, 0.3, 1.0) * 0.25); break;
            case 20: m = (float) ((std::sin (kTwoPi * f * 2 * t) + 0.3 * std::sin (kTwoPi * f * 8 * t) * std::exp (-t / 0.2)) * std::exp (-t / 0.9) * (t < 0.002 ? t / 0.002 : 1.0)) * 0.5f; break;
            case 21: m = (float) ((std::sin (kTwoPi * f * t) + 0.6 * std::sin (kTwoPi * f * 2 * t) + 0.4 * std::sin (kTwoPi * f * 3 * t) + 0.2 * std::sin (kTwoPi * f * 4 * t)) * (t < 0.01 ? t / 0.01 : std::exp (-(t - 0.01) / 0.25))) * 0.35f; break;
            case 22: { float a = saw (p[0], dt) + saw (p[1], dt * 1.004);
                       m = lp.run (a * 0.5f, 400 + 3500 * env (t, 0.05, 0.25), 0.9, sr) * env (t, 0.02, 0.5) * 0.85f; break; }
            case 23: { const double pf = f * (1.0 + 3.0 * std::exp (-t / 0.08)); p[0] += pf / sr; if (p[0] >= 1) p[0] -= 1;
                       m = (float) (p[0] < 0.5 ? 0.4 : -0.4) * env (t, 0.001, 0.25); break; }
            case 24: { // Sync Lead: hard-synced saw, slave sweeps down
                p[0] += dt; if (p[0] >= 1) { p[0] -= 1; p[1] = 0; }
                p[1] += dt * (1.0 + 3.0 * std::exp (-t / 0.2)); if (p[1] >= 1) p[1] -= 1;
                m = (float) (2 * p[1] - 1) * 0.35f * (t < 1.1 ? (t < 0.003 ? (float) (t / 0.003) : 1.0f) : env (t - 1.1, 0.001, 0.15)); break; }
            case 25: m = (float) (fm (t, 1.41, 3.0, 1.0, 2.2) * 0.45); break;
            case 26: { const float breath = lp2.run (rng.bi(), 2000, 0.7, sr) * 0.08f * env (t, 0.04, 0.3);
                       m = ((float) std::sin (kTwoPi * f * t + 0.3 * std::sin (kTwoPi * 5.0 * t) * std::min (1.0, t)) * 0.5f + breath) * env (t, 0.06, 1.2); break; }
            case 27: { // Pixel Arp: square that hops octave / fifth every 1/32 s (classic chip arp in one shot)
                const int step = (int) (t / 0.04) % 3; const double mult = step == 0 ? 1.0 : (step == 1 ? 1.5 : 2.0);
                m = pulse (p[0], dt * mult, 0.25) * 0.3f * env (t, 0.001, 0.6); break; }
            case 29: { float a = 0; const double iv[3] = { 1.0, 1.189207, 1.498307 }; // minor triad stab
                       for (int k = 0; k < 3; ++k) a += saw (p[k], dt * iv[k] * 1.002) + saw (p[k + 3], dt * iv[k] * 0.998);
                       m = lp.run (a * 0.12f, 700 + 3000 * std::exp (-t / 0.35), 0.8, sr) * env (t, 0.01, 0.9); break; }
            case 30: m = (float) ((fm (t, 1.0, 1.2, 0.5, 1.3) * 0.5 + std::sin (kTwoPi * f * 2.001 * t) * 0.2 * std::exp (-t / 0.9)) * (t < 0.001 ? t / 0.001 : 1.0)); break;
            default: { const double pf = f * (1.0 + 0.5 * std::exp (-t / 0.02)); p[0] += pf / sr; m = (float) std::sin (kTwoPi * p[0]) * env (t, 0.001, 0.15) * 0.8f; break; }
        }
        // a touch of width for the lush ones
        const bool wide = which == 11 || which == 12 || which == 29 || which == 0 || which == 19 || which == 39 || which == 40 || which == 42 || which == 43 || which == 47;
        l = m; r = m;
        if (wide) { const float w = 0.12f * (float) std::sin (kTwoPi * 0.7 * t); l = m * (1 + w); r = m * (1 - w); }
        s->L[(size_t) i] = l; s->R[(size_t) i] = r;
    }
    // normalise to -3 dBFS and fade the tail
    float pk = 1e-6f; for (int i = 0; i < n; ++i) pk = std::max ({ pk, std::fabs (s->L[(size_t) i]), std::fabs (s->R[(size_t) i]) });
    const float g = 0.707f / pk;
    const int fade = (int) (0.05 * sr);
    for (int i = 0; i < n; ++i)
    {
        const float fg = i > n - fade ? (float) (n - i) / fade : 1.0f;
        s->L[(size_t) i] *= g * fg; s->R[(size_t) i] *= g * fg;
    }
    return s;
}

} // namespace cs
