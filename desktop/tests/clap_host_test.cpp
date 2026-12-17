// Minimal CLAP host used to test the desktop build:
//   clap-host-test <path/to/Constellation.clap>
// Loads the plugin like a DAW would, plays notes, checks the output is finite and in tune,
// round-trips the saved state and checks plugin-side parameter changes reach the host.
// SPDX-License-Identifier: MIT

#include <clap/clap.h>

#include <dlfcn.h>
#include <unistd.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); ++failures; } } while (0)

// ---- host --------------------------------------------------------------------------------------
static int rescans = 0;
static void hpRescan(const clap_host_t*, clap_param_rescan_flags) { ++rescans; }
static void hpClear(const clap_host_t*, clap_id, clap_param_clear_flags) {}
static void hpFlush(const clap_host_t*) {}
static const clap_host_params_t hostParams = { hpRescan, hpClear, hpFlush };
static const void* hostExt(const clap_host_t*, const char* id) { return !std::strcmp(id, CLAP_EXT_PARAMS) ? &hostParams : nullptr; }
static void hostNoop(const clap_host_t*) {}
static const clap_host_t host = { CLAP_VERSION_INIT, nullptr, "echo-test-host", "ECHOSCAPE", "", "1.0",
                                  hostExt, hostNoop, hostNoop, hostNoop };

// ---- event lists -------------------------------------------------------------------------------
struct InEvents
{
    std::vector<std::vector<uint8_t>> evs;
    clap_input_events_t list{ this, size, get };
    static uint32_t size(const clap_input_events_t* l) { return (uint32_t)((InEvents*)l->ctx)->evs.size(); }
    static const clap_event_header_t* get(const clap_input_events_t* l, uint32_t i) { return (const clap_event_header_t*)((InEvents*)l->ctx)->evs[i].data(); }
    template <class T> void push(const T& e) { std::vector<uint8_t> b(sizeof(T)); std::memcpy(b.data(), &e, sizeof(T)); evs.push_back(b); }
    void note(uint16_t type, int key, double vel, uint32_t t = 0)
    {
        clap_event_note_t e{};
        e.header = { sizeof(e), t, CLAP_CORE_EVENT_SPACE_ID, type, 0 };
        e.note_id = -1; e.port_index = 0; e.channel = 0; e.key = (int16_t)key; e.velocity = vel;
        push(e);
    }
    void param(clap_id id, double v)
    {
        clap_event_param_value_t e{};
        e.header = { sizeof(e), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0 };
        e.param_id = id; e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1; e.value = v;
        push(e);
    }
};

struct OutEvents
{
    int paramEvents = 0;
    clap_output_events_t list{ this, tryPush };
    static bool tryPush(const clap_output_events_t* l, const clap_event_header_t* h)
    { if (h->type == CLAP_EVENT_PARAM_VALUE) ((OutEvents*)l->ctx)->paramEvents++; return true; }
};

struct Streams
{
    std::vector<uint8_t> data; size_t pos = 0;
    clap_ostream_t os{ this, write };
    clap_istream_t is{ this, read };
    static int64_t write(const clap_ostream_t* s, const void* b, uint64_t n) { auto* m = (Streams*)s->ctx; m->data.insert(m->data.end(), (const uint8_t*)b, (const uint8_t*)b + n); return (int64_t)n; }
    static int64_t read(const clap_istream_t* s, void* b, uint64_t n) { auto* m = (Streams*)s->ctx; uint64_t k = std::min<uint64_t>(n, m->data.size() - m->pos); std::memcpy(b, m->data.data() + m->pos, k); m->pos += k; return (int64_t)k; }
};

// ---- helpers -----------------------------------------------------------------------------------
static const double SR = 48000.0;
static const uint32_t BLOCK = 256;

struct Inst
{
    const clap_plugin_t* p = nullptr;
    const clap_plugin_params_t* params = nullptr;
    const clap_plugin_state_t* state = nullptr;
    std::vector<float> L, R; float* ch[2];
    std::vector<float> IL, IR; float* ich[2];
    clap_audio_buffer_t out{}, inBuf{};
    bool hasInput = false;
    double phase = 0.0;
    clap_event_transport_t tr{};
    int64_t steady = 0;

    Inst(const clap_plugin_factory_t* f, const char* id)
    {
        p = f->create_plugin(f, &host, id);
        CHECK(p != nullptr, "create_plugin");
        CHECK(p->init(p), "init");
        params = (const clap_plugin_params_t*)p->get_extension(p, CLAP_EXT_PARAMS);
        state = (const clap_plugin_state_t*)p->get_extension(p, CLAP_EXT_STATE);
        CHECK(params && state, "params/state extensions");
        CHECK(p->activate(p, SR, 1, BLOCK), "activate");
        CHECK(p->start_processing(p), "start_processing");
        L.assign(BLOCK, 0); R.assign(BLOCK, 0); ch[0] = L.data(); ch[1] = R.data();
        out.data32 = ch; out.channel_count = 2;
        IL.assign(BLOCK, 0); IR.assign(BLOCK, 0); ich[0] = IL.data(); ich[1] = IR.data();
        inBuf.data32 = ich; inBuf.channel_count = 2;
        if (auto* ap = (const clap_plugin_audio_ports_t*)p->get_extension(p, CLAP_EXT_AUDIO_PORTS))
            hasInput = ap->count(p, true) > 0;
        tr.header = { sizeof(tr), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_TRANSPORT, 0 };
        tr.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_TIME_SIGNATURE;
        tr.tempo = 120; tr.tsig_num = 4; tr.tsig_denom = 4;
    }
    ~Inst() { p->stop_processing(p); p->deactivate(p); p->destroy(p); }

    // run n blocks, append output to rec (mono sum)
    void run(InEvents& in, int blocks, std::vector<float>* rec, OutEvents* outEv = nullptr)
    {
        OutEvents dummy;
        for (int b = 0; b < blocks; ++b)
        {
            clap_process_t pr{};
            pr.steady_time = steady; pr.frames_count = BLOCK; pr.transport = &tr;
            pr.audio_outputs = &out; pr.audio_outputs_count = 1;
            if (hasInput)
            {   // effects get a test signal: a saw chord pumped by a four-on-the-floor kick
                for (uint32_t i = 0; i < BLOCK; ++i)
                {
                    const double t = (steady + i) / SR, beat = std::fmod(t * 2.0, 1.0);
                    double v = 0;
                    for (double f : { 130.81, 164.81, 196.0, 246.94 }) v += 0.09 * (2.0 * std::fmod(t * f, 1.0) - 1.0);
                    v *= 0.35 + 0.65 * std::min(1.0, beat * 4.0);
                    v += 0.6 * std::exp(-beat * 18.0) * std::sin(6.2831853 * 52.0 * t);
                    IL[i] = (float)v; IR[i] = (float)(v * 0.97);
                }
                pr.audio_inputs = &inBuf; pr.audio_inputs_count = 1;
            }
            InEvents empty;
            pr.in_events = b == 0 ? &in.list : &empty.list;
            pr.out_events = outEv ? &outEv->list : &dummy.list;
            p->process(p, &pr);
            steady += BLOCK;
            tr.song_pos_beats += (clap_beattime)(BLOCK / SR * 2.0 * CLAP_BEATTIME_FACTOR);
            for (uint32_t i = 0; i < BLOCK; ++i)
            {
                CHECK(std::isfinite(L[i]) && std::isfinite(R[i]), "non-finite output");
                if (rec) rec->push_back(0.5f * (L[i] + R[i]));
            }
        }
    }
    clap_id findParam(const char* name)
    {
        for (uint32_t i = 0; i < params->count(p); ++i)
        { clap_param_info_t info; params->get_info(p, i, &info); if (!std::strcmp(info.name, name)) return info.id; }
        return CLAP_INVALID_ID;
    }
};

// YIN pitch estimate in Hz (0 if none)
static double yin(const float* x, int n)
{
    const int W = 2048, maxTau = 1200;
    if (n < W + maxTau) return 0;
    std::vector<double> d(maxTau, 0.0), c(maxTau, 0.0);
    for (int tau = 1; tau < maxTau; ++tau)
    { double s = 0; for (int i = 0; i < W; ++i) { double v = x[i] - x[i + tau]; s += v * v; } d[tau] = s; }
    double run = 0; c[0] = 1;
    for (int tau = 1; tau < maxTau; ++tau) { run += d[tau]; c[tau] = run > 0 ? d[tau] * tau / run : 1; }
    for (int tau = 20; tau < maxTau - 1; ++tau)
        if (c[tau] < 0.15) { while (tau + 1 < maxTau && c[tau + 1] < c[tau]) ++tau;
            double a = c[tau - 1], b = c[tau], cc = c[tau + 1], den = a - 2 * b + cc;
            double t = tau + (std::fabs(den) > 1e-12 ? 0.5 * (a - cc) / den : 0); return SR / t; }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: %s plugin.clap\n", argv[0]); return 2; }
    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { std::printf("dlopen failed: %s\n", dlerror()); return 1; }
    auto* entry = (const clap_plugin_entry_t*)dlsym(lib, "clap_entry");
    CHECK(entry != nullptr, "clap_entry symbol");
    if (!entry) return 1;
    CHECK(entry->init(argv[1]), "entry init");
    auto* f = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    CHECK(f && f->get_plugin_count(f) == 1, "factory");
    const clap_plugin_descriptor_t* d = f->get_plugin_descriptor(f, 0);
    std::printf("plugin: %s  (%s)  by %s  v%s\n", d->name, d->id, d->vendor, d->version);

    // --dump <preset>: load a preset, play a chord, print "index<TAB>value<TAB>text" for every
    // parameter (used to fill the screenshots in docs/ with real values).
    if (argc >= 4 && !std::strcmp(argv[2], "--dump"))
    {
        Inst a(f, d->id);
        { InEvents e; e.param(a.findParam("Preset"), std::atof(argv[3])); a.run(e, 4, nullptr); }
        {   // optional "Name=value" pairs after the preset number (host-side values, as a DAW would send)
            InEvents e;
            for (int k = 4; k < argc; ++k)
            {
                std::string kv = argv[k]; const size_t eq = kv.find('=');
                if (eq == std::string::npos) continue;
                const clap_id id = a.findParam(kv.substr(0, eq).c_str());
                if (id != CLAP_INVALID_ID) e.param(id, std::atof(kv.c_str() + eq + 1));
            }
            a.run(e, 1, nullptr);
        }
        // some plugins apply presets on a worker thread with a wall-clock debounce: give it real time
        for (int k = 0; k < 3; ++k) { usleep(250000); InEvents idle; a.run(idle, 8, nullptr); }
        { InEvents idle; a.run(idle, (int)(2.3 * SR / BLOCK), nullptr); }   // visuals hold for 2 s after a load
        const int chord[] = { 60, 64, 67, 71, 72, 76 };
        for (int k : chord) { InEvents on; on.note(CLAP_EVENT_NOTE_ON, k, 0.85); a.run(on, (int)(0.09 * SR / BLOCK), nullptr); }
        for (uint32_t i = 0; i < a.params->count(a.p); ++i)
        {
            clap_param_info_t info; a.params->get_info(a.p, i, &info);
            double v; a.params->get_value(a.p, info.id, &v);
            char txt[128]; a.params->value_to_text(a.p, info.id, v, txt, sizeof(txt));
            std::printf("P\t%u\t%g\t%s\t%s\t%g\t%g\n", info.id, v, txt, info.name, info.min_value, info.max_value);
        }
        return 0;
    }

    {
        Inst a(f, d->id);
        const uint32_t np = a.params->count(a.p);
        std::printf("params: %u\n", np);
        CHECK(np > 50, "param count");
        int hidden = 0;
        for (uint32_t i = 0; i < np; ++i)
        {
            clap_param_info_t info; CHECK(a.params->get_info(a.p, i, &info), "get_info %u", i);
            double v; CHECK(a.params->get_value(a.p, info.id, &v), "get_value");
            CHECK(v >= info.min_value - 1e-6 && v <= info.max_value + 1e-6, "value in range: %s", info.name);
            char txt[128]; CHECK(a.params->value_to_text(a.p, info.id, v, txt, sizeof(txt)), "value_to_text");
            double back; if (a.params->text_to_value(a.p, info.id, txt, &back) && (info.flags & CLAP_PARAM_IS_STEPPED))
                CHECK(std::fabs(back - v) < 1e-6, "text round trip %s '%s'", info.name, txt);
            if (info.flags & CLAP_PARAM_IS_HIDDEN) ++hidden;
            if (i < 6 || !std::strcmp(info.name, "Cutoff") || !std::strcmp(info.name, "S1 Category"))
                std::printf("  %-16s = %s\n", info.name, txt);
        }
        std::printf("  (%d display-only params hidden from the host)\n", hidden);

        // ---- notes: every built-in sound must land on the played note ----
        // One sound at a time (slot 1 only, no stacking, no random pitch, echoes and reverb off),
        // so each measurement is one sound through the whole bridge: note in, pitch out.
        {
            InEvents setup;
            for (int s = 2; s <= 8; ++s) { std::string n = "S" + std::to_string(s) + " On"; setup.param(a.findParam(n.c_str()), 0); }
            setup.param(a.findParam("S1 On"), 1);
            for (const char* n : { "Rnd Pitch", "Rnd Octave", "Delay Mix", "Reverb Mix", "Rnd Delay Throw", "Rnd Glide" })
            { clap_id id = a.findParam(n); CHECK(id != CLAP_INVALID_ID, "param %s", n); setup.param(id, 0.0); }
            setup.param(a.findParam("Stack"), 1);
            setup.param(a.findParam("Arp On"), 0);
            a.run(setup, 2, nullptr);
        }
        const clap_id idSound = a.findParam("S1 Sound");
        int tonal = 0, inTune = 0, sounds = 0;
        for (int snd = 1; snd <= 48; ++snd)          // every built-in (v1.2: 48)
        {
            char name[128]; a.params->value_to_text(a.p, idSound, snd, name, sizeof(name));
            { InEvents e; e.param(idSound, snd); a.run(e, 1, nullptr); }
            std::string line;
            for (int n : { 60, 67 })
            {
                InEvents on; on.note(CLAP_EVENT_NOTE_ON, n, 0.9);
                std::vector<float> rec;
                a.run(on, (int)(0.5 * SR / BLOCK), &rec);
                InEvents off; off.note(CLAP_EVENT_NOTE_OFF, n, 0.0);
                a.run(off, (int)(0.8 * SR / BLOCK), nullptr);
                double peak = 0; for (float s : rec) peak = std::max(peak, (double)std::fabs(s));
                CHECK(peak > 0.003, "sound %d note %d silent", snd, n);
                const int start = (int)(0.08 * SR);
                const double hz = yin(rec.data() + start, (int)rec.size() - start);
                char buf[64];
                if (hz <= 0) { std::snprintf(buf, sizeof(buf), "  %d:noise", n); }
                else
                {
                    const double midi = 69 + 12 * std::log2(hz / 440.0);
                    int pc = ((int)std::lround(midi) % 12 + 12) % 12, err = std::abs(pc - n % 12); err = std::min(err, 12 - err);
                    ++tonal; if (err == 0) ++inTune;
                    std::snprintf(buf, sizeof(buf), "  %d:%.2f%s", n, midi, err == 0 ? "" : " OFF");
                }
                line += buf;
            }
            ++sounds;
            std::printf("  %-26s%s\n", name, line.c_str());
        }
        std::printf("  -> %d of %d pitched notes in key (%d sounds)\n", inTune, tonal, sounds);
        CHECK(tonal >= 20 && inTune * 100 >= tonal * 80, "in key: %d of %d", inTune, tonal);

        // ---- host -> plugin parameter change, and plugin -> host (dice) ----
        const clap_id idCut = a.findParam("Cutoff");
        CHECK(idCut != CLAP_INVALID_ID, "Cutoff param");
        { InEvents ev; ev.param(idCut, 0.25); a.run(ev, 1, nullptr); double v; a.params->get_value(a.p, idCut, &v); CHECK(std::fabs(v - 0.25) < 1e-4, "param set via process (%.3f)", v); }
        const clap_id idDice = a.findParam("Dice All");
        CHECK(idDice != CLAP_INVALID_ID, "Dice All param");
        { InEvents ev; ev.param(idDice, 1.0); OutEvents oe; a.run(ev, 4, nullptr, &oe);
          std::printf("  dice: plugin reported %d parameter changes to the host\n", oe.paramEvents);
          CHECK(oe.paramEvents > 5, "dice should change parameters and tell the host"); }

        // ---- state round trip ----
        Streams s; CHECK(a.state->save(a.p, &s.os), "state save");
        std::printf("  state: %zu bytes\n", s.data.size());
        Inst b(f, d->id);
        int before = rescans;
        CHECK(b.state->load(b.p, &s.is), "state load");
        CHECK(rescans > before, "host told to rescan values after load");
        InEvents none; b.run(none, 2, nullptr);
        int diff = 0;
        for (uint32_t i = 0; i < np; ++i)
        {
            clap_param_info_t info; a.params->get_info(a.p, i, &info);
            if (info.flags & CLAP_PARAM_IS_HIDDEN) continue;
            double va, vb; a.params->get_value(a.p, info.id, &va); b.params->get_value(b.p, info.id, &vb);
            if (std::fabs(va - vb) > 1e-5) { if (diff < 5) std::printf("  state diff %s: %f vs %f\n", info.name, va, vb); ++diff; }
        }
        CHECK(diff == 0, "state round trip: %d params differ", diff);
    }

    entry->deinit();
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
}
