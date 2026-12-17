// Constellation sample library helpers: categories, key-from-name parsing, the organiser's index file,
// and the rule that combines a detected pitch with a name's key (same rules as tools/organize_one_shots.py).
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace cs {

enum Category { catAny, catBass, catLead, catPluck, catPad, catKeys, catBell, catChord, catArp, catBrass, catStrings, catGuitar,
                catVocal, catSynth, catFX, catOther, kCats };

inline const std::vector<std::string>& categoryNames()
{
    static const std::vector<std::string> v = { "Any", "Bass", "Lead", "Pluck", "Pad", "Keys", "Bell", "Chord", "Arp", "Brass", "Strings",
                                                "Guitar", "Vocal", "Synth", "FX", "Other" };
    return v;
}

inline std::string lowerStr (std::string s) { for (char& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

// words of a name: letters/digits/# runs, lower case
inline std::vector<std::string> nameWords (const std::string& s)
{
    std::vector<std::string> w; std::string cur;
    for (char c : s)
    {
        const unsigned char u = (unsigned char) c;
        if (std::isalnum (u) || c == '#') cur += (char) std::tolower (u);
        else { if (! cur.empty()) w.push_back (cur); cur.clear(); }
    }
    if (! cur.empty()) w.push_back (cur);
    return w;
}

inline bool hasKeyword (const std::vector<std::string>& words, const std::vector<const char*>& kws)
{
    for (const std::string& w : words)
        for (const char* k : kws)
        {
            const size_t kl = std::strlen (k);
            if (w == k) return true;
            // run-together names: "leadsynth", "pads3"
            if (kl >= 4 && w.compare (0, kl, k) == 0 && w.size() <= kl + 3) return true;
        }
    return false;
}

inline int categoryFromText (const std::string& text)
{
    struct Rule { int cat; std::vector<const char*> kws; };
    static const std::vector<Rule> rules = {
        { catVocal, { "vocal", "vox", "voice", "voces", "choir", "chant", "sing", "adlib", "ahh", "ooh" } },
        { catBass, { "bass", "808", "sub", "reese" } },
        { catChord, { "chord", "chords", "stab", "stabs" } },
        { catArp, { "arp", "arpeggio", "sequence", "seq" } },
        { catPluck, { "pluck", "plucks", "pizz", "pizzicato", "kalimba", "koto", "harp", "zither", "dulcimer", "mbira" } },
        { catBell, { "bell", "bells", "chime", "glock", "glockenspiel", "celesta", "musicbox", "mallet", "marimba", "vibraphone", "vibes", "xylo", "xylophone", "tine" } },
        { catKeys, { "key", "keys", "keyz", "keyboard", "piano", "rhodes", "ep", "epiano", "wurli", "wurlitzer", "organ", "clav", "clavinet", "harpsichord" } },
        { catPad, { "pad", "pads", "atmos", "atmosphere", "ambient", "ambience", "drone", "texture", "swell", "evolving", "space" } },
        { catBrass, { "brass", "horn", "horns", "trumpet", "sax", "saxophone", "trombone", "tuba", "brassy" } },
        { catStrings, { "string", "strings", "violin", "cello", "viola", "orchestra", "orch", "orchestral", "ensemble" } },
        { catGuitar, { "guitar", "gtr", "nylon", "strum", "acoustic", "banjo", "sitar", "ukulele", "uke" } },
        { catLead, { "lead", "leads", "solo", "whistle", "flute", "ocarina", "recorder" } },
        { catFX, { "fx", "sfx", "riser", "impact", "sweep", "noise", "laser", "zap", "downlifter", "uplifter", "transition", "whoosh", "foley", "alarm", "siren", "glitch" } },
        { catSynth, { "synth", "synths", "saw", "square", "fm", "analog", "analogue", "poly", "juno", "moog", "moogy", "prophet", "ob", "oberheim", "jupiter", "dx7", "reso", "instr", "tone", "tonal" } } };
    const auto w = nameWords (text);
    for (const Rule& r : rules) if (hasKeyword (w, r.kws)) return r.cat;
    return -1;
}

// folder named exactly like a category ("Bass", "pads" ...) wins, then keywords
inline int categoryFromFolder (const std::string& folder)
{
    const std::string l = lowerStr (folder);
    const auto& n = categoryNames();
    for (int c = 1; c < kCats; ++c)
    {
        const std::string cn = lowerStr (n[(size_t) c]);
        if (l == cn || l == cn + "s" || l == cn + "es") return c;
    }
    return categoryFromText (folder);
}

// "Pluck Bright (C).wav" -> pitch class 0. Returns -1 when the name holds no key.
inline int keyFromName (const std::string& stem, int* octaveOut = nullptr)
{
    int pc = -1, oct = -1000;
    const size_t n = stem.size();
    size_t tail = n; while (tail > 0 && (stem[tail - 1] == ' ' || stem[tail - 1] == ')' || stem[tail - 1] == ']')) --tail;
    for (size_t i = 0; i < n; ++i)
    {
        const char c = stem[i];
        if (c < 'A' || c > 'G') continue;
        if (i > 0 && std::isalnum ((unsigned char) stem[i - 1])) continue;
        size_t j = i + 1;
        int acc = 0;
        if (j < n && (stem[j] == '#' || stem[j] == 'b')) { acc = stem[j] == '#' ? 1 : -1; ++j; }
        int o = -1000;
        if (j < n && (std::isdigit ((unsigned char) stem[j]) || (stem[j] == '-' && j + 1 < n && std::isdigit ((unsigned char) stem[j + 1]))))
        { const bool neg = stem[j] == '-'; if (neg) ++j; o = stem[j] - '0'; if (neg) o = -o; ++j; }
        bool qual = false;
        for (const char* q : { "minor", "major", "min", "maj", "m" })
        {
            const size_t ql = std::strlen (q);
            if (stem.compare (j, ql, q) == 0 && (j + ql >= n || ! std::isalnum ((unsigned char) stem[j + ql]))) { qual = true; j += ql; break; }
        }
        if (j < n && (std::isalnum ((unsigned char) stem[j]) || stem[j] == '#')) continue;   // part of a word
        const bool parenth = i > 0 && (stem[i - 1] == '(' || stem[i - 1] == '[');
        const bool dash = i >= 2 && stem[i - 1] == ' ' && stem[i - 2] == '-';
        const bool strong = acc != 0 || o != -1000 || qual || j >= tail || parenth || dash;
        if (! strong) continue;
        static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        pc = ((base[c - 'A'] + acc) % 12 + 12) % 12;
        oct = o;
    }
    if (octaveOut) *octaveOut = oct;
    return pc;
}

// combine the detected pitch (midi, confidence 0..1, < 0 = none) with a name key
inline float decideRoot (float midi, float conf, int namePc, int nameOct, int category, bool& known)
{
    known = true;
    if (midi >= 0 && category != catBass) while (midi < 36.0f) midi += 12.0f;
    const bool sure = midi >= 0 && conf >= 0.85f;
    if (midi >= 0 && ! sure) midi = std::round (midi);
    if (namePc < 0)
    {
        if (midi >= 0) return midi;
        known = false; return 60.0f;
    }
    if (midi < 0) return nameOct > -1000 ? (float) std::clamp ((nameOct + 1) * 12 + namePc, 24, 96) : 60.0f + namePc;
    if ((int) std::lround (midi) % 12 == namePc) return midi;
    if (sure) return midi;
    float best = midi; int bestD = 99;
    for (int k = -6; k <= 6; ++k) { const int m = (int) std::lround (midi) + k; if (((m % 12) + 12) % 12 == namePc && std::abs (k) < bestD) { bestD = std::abs (k); best = (float) m; } }
    return best;
}

// constellation_index.txt written by the organiser: relative path -> (category, root)
struct IndexEntry { int category = -1; float root = -1; };
inline std::map<std::string, IndexEntry> readIndex (const std::string& rootDir)
{
    std::map<std::string, IndexEntry> out;
    FILE* f = std::fopen ((rootDir + "/constellation_index.txt").c_str(), "rb");
    if (! f) return out;
    char line[2048];
    while (std::fgets (line, sizeof line, f))
    {
        if (line[0] == '#') continue;
        std::string s (line);
        while (! s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        std::vector<std::string> col; size_t a = 0;
        for (size_t b; (b = s.find ('\t', a)) != std::string::npos; a = b + 1) col.push_back (s.substr (a, b - a));
        col.push_back (s.substr (a));
        if (col.size() < 3) continue;
        IndexEntry e;
        const auto& names = categoryNames();
        for (int c = 1; c < kCats; ++c) if (lowerStr (col[1]) == lowerStr (names[(size_t) c])) e.category = c;
        if (col[2] != "-") { char* end = nullptr; const double v = std::strtod (col[2].c_str(), &end); if (end != col[2].c_str() && v > 0 && v < 128) e.root = (float) v; }
        out[lowerStr (col[0])] = e;
    }
    std::fclose (f);
    return out;
}

// categories of the 32 built-in one-shots
inline int builtInCategory (int i)
{
    static const int c[48] = { catPluck, catBell, catLead, catLead, catLead, catLead, catPluck, catBell, catBell, catKeys, catKeys, catChord,
                               catPluck, catPluck, catGuitar, catVocal, catBass, catBass, catBell, catBell, catBell, catKeys, catBrass, catFX,
                               catLead, catBell, catLead, catArp, catPluck, catChord, catKeys, catFX,
                               // v1.2: 808 Boom/Punch/Dirty, Sub, Reese, Acid, Chip Bass, Grand Piano, Lo-fi Piano, Toy Piano,
                               // Tubular Bell, Crystal Bell, Bright Pluck, Chip Lead, Chip Arp Major, Chip Bell
                               catBass, catBass, catBass, catBass, catBass, catBass, catBass, catKeys, catKeys, catKeys,
                               catBell, catBell, catPluck, catLead, catArp, catBell };
    return (i >= 0 && i < 48) ? c[i] : catOther;
}

} // namespace cs
