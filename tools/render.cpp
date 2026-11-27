// Rendu hors-ligne de phrases de démonstration pour écouter le moteur sans DAW.
// g++ -O2 -std=c++17 -I../Source render.cpp -o render && ./render out/
#include "OndesEngine.h"
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include <xmmintrin.h>

using namespace ondes;

struct Ev
{
    double t;
    std::function<void (Engine&, Params&)> fn;
};

struct Score
{
    std::vector<Ev> ev;
    double len = 0;
    void at (double t, std::function<void (Engine&, Params&)> f) { ev.push_back ({ t, std::move (f) }); len = std::max (len, t); }
    void on (double t, int n, float v) { at (t, [=] (Engine& e, Params&) { e.noteOn (n, v); }); }
    void off (double t, int n) { at (t, [=] (Engine& e, Params&) { e.noteOff (n); }); }
    void note (double t, double d, int n, float v) { on (t, n, v); off (t + d, n); }
    void ped (double t, bool b) { at (t, [=] (Engine& e, Params&) { e.setSustain (b); }); }
    void wheel (double t, float v) { at (t, [=] (Engine& e, Params&) { e.setModWheel (v); }); }
    void set (double t, std::function<void (Params&)> f) { at (t, [=] (Engine&, Params& p) { f (p); }); }
};

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { std::perror (path.c_str()); return; }
    const uint32_t n = (uint32_t) L.size(), data = n * 2 * 3;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 6); u16 (6); u16 (24);
    std::fwrite ("data", 1, 4, f); u32 (data);
    for (uint32_t i = 0; i < n; ++i)
        for (float s : { L[i], R[i] })
        {
            const int v = (int) std::lround (clampf (s, -1.0f, 1.0f) * 8388607.0f);
            const unsigned char b[3] = { (unsigned char) (v & 255), (unsigned char) ((v >> 8) & 255), (unsigned char) ((v >> 16) & 255) };
            std::fwrite (b, 1, 3, f);
        }
    std::fclose (f);
}

static void render (const std::string& path, Score s, Params p, double tail = 3.0, int sr = 48000)
{
    std::stable_sort (s.ev.begin(), s.ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    Engine e;
    e.setParams (p);
    e.prepare (sr);
    const size_t total = (size_t) ((s.len + tail) * sr);
    std::vector<float> L (total), R (total);
    size_t pos = 0, k = 0;
    while (pos < total)
    {
        while (k < s.ev.size() && (size_t) (s.ev[k].t * sr) <= pos) { s.ev[k].fn (e, p); e.setParams (p); ++k; }
        size_t next = total;
        if (k < s.ev.size()) next = std::min (next, (size_t) (s.ev[k].t * sr));
        next = std::min (next, pos + 256);
        if (next <= pos) next = pos + 1;
        e.process (L.data() + pos, R.data() + pos, (int) (next - pos));
        pos = next;
    }
    float peak = 0; double rms = 0; bool bad = false;
    for (size_t i = 0; i < total; ++i)
    {
        if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) bad = true;
        peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
        rms += (double) L[i] * L[i];
    }
    std::printf ("%-34s %5.1fs  crête %6.2f dBFS  rms %6.1f dBFS %s\n", path.c_str(), total / (double) sr,
                 20 * std::log10 (peak + 1e-9), 10 * std::log10 (rms / total + 1e-12), bad ? "NaN !" : "");
    writeWav (path, L, R, sr);
}

// Phrase de référence : montée tenue, glissando, retombée avec vibrato (pédale = touche tenue)
static double phrase (Score& s, double t, int tr = 0, float vel = 0.55f)
{
    s.ped (t, true);
    s.note (t + 0.0, 0.9, 76 + tr, vel);
    s.note (t + 0.9, 0.6, 81 + tr, vel);
    s.note (t + 1.5, 0.5, 79 + tr, vel);
    s.note (t + 2.0, 1.6, 78 + tr, vel);
    s.ped (t + 3.6, false);
    return t + 4.6;
}

int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);   // FTZ/DAZ
    const std::string dir = argc > 1 ? argv[1] : "./";

    // 1. Timbres
    {
        Score s; Params p; p.salle = 0.25f;
        struct T { const char* name; float o, c, g, n, x, b; };
        const T timbres[] = {
            { "Onde", 1, 0, 0, 0, 0, 0 }, { "Creux", 0, 1, 0, 0, 0, 0 }, { "Gambe", 0, 0, 1, 0, 0, 0 },
            { "Nasillard", 0, 0, 0, 1, 0, 0 }, { "Octaviant", 0, 0, 0, 0, 1, 0 },
            { "Onde+Souffle", 1, 0, 0, 0, 0, 0.6f }, { "Onde+Octaviant+Creux", 1, 0.4f, 0, 0, 0.5f, 0 },
        };
        double t = 0.2;
        for (const auto& tb : timbres)
        {
            s.set (t - 0.1, [tb] (Params& q) { q.onde = tb.o; q.creux = tb.c; q.gambe = tb.g; q.nasillard = tb.n; q.octaviant = tb.x; q.souffle = tb.b; });
            t = phrase (s, t);
        }
        render (dir + "01_timbres.wav", s, p);
    }

    // 2. Ruban : mélodie liée, grands glissandi, crescendos à la main gauche
    {
        Score s; Params p;
        p.onde = 1; p.octaviant = 0.15f; p.palme = 0.45f; p.salle = 0.35f; p.glissando = 0.3f;
        double t = 0.3;
        s.ped (t, true);
        s.note (t, 1.4, 67, 0.25f);            // sol, crescendo lent
        s.note (t + 1.4, 0.7, 72, 0.5f);
        s.note (t + 2.1, 0.5, 71, 0.5f);
        s.note (t + 2.6, 0.5, 69, 0.5f);
        s.note (t + 3.1, 1.8, 79, 0.6f);       // saut de neuvième en glissando
        s.note (t + 4.9, 0.4, 77, 0.55f);
        s.note (t + 5.3, 0.4, 76, 0.5f);
        s.note (t + 5.7, 2.2, 74, 0.45f);
        s.ped (t + 7.9, false);
        t += 8.6;
        s.ped (t, true);
        s.note (t, 0.8, 62, 0.3f);
        s.note (t + 0.8, 2.6, 86, 0.75f);      // envolée de deux octaves
        s.wheel (t + 1.8, 0.6f);
        s.note (t + 3.4, 0.6, 84, 0.6f);
        s.wheel (t + 3.4, 0.0f);
        s.note (t + 4.0, 0.6, 81, 0.5f);
        s.note (t + 4.6, 3.0, 74, 0.35f);
        s.ped (t + 7.6, false);
        render (dir + "02_ruban.wav", s, p, 4.0);
    }

    // 3. Diffuseurs : même phrase, puis quelques notes détachées pour entendre les queues
    {
        Score s; Params p; p.onde = 1; p.creux = 0.35f; p.salle = 0.15f;
        struct D { float pr, re, me, pa; };
        const D ds[] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } };
        double t = 0.2;
        for (const auto& d : ds)
        {
            s.set (t - 0.1, [d] (Params& q) { q.principal = d.pr; q.resonance = d.re; q.metallique = d.me; q.palme = d.pa; });
            t = phrase (s, t, -5, 0.6f);
            s.note (t, 0.12, 72, 0.9f);
            s.note (t + 0.5, 0.12, 79, 0.9f);
            s.note (t + 1.0, 0.12, 64, 0.95f);
            t += 3.6;
        }
        render (dir + "03_diffuseurs.wav", s, p);
    }

    // 4. Détournements
    {
        Score s; Params p; p.salle = 0.3f;
        double t = 0.2;
        // Palme spectrale sur un bourdon de Gambe
        s.set (t - 0.1, [] (Params& q) { q.onde = 0.3f; q.gambe = 1; q.principal = 0.5f; q.palme = 1; q.palmeAccord = Accord::Spectral; q.racine = 2; q.palmeTenue = 0.85f; q.feutre = 0.6f; });
        s.ped (t, true);
        s.note (t, 1.5, 50, 0.35f); s.note (t + 1.5, 1.0, 57, 0.5f); s.note (t + 2.5, 1.0, 62, 0.5f); s.note (t + 3.5, 2.0, 66, 0.55f);
        s.ped (t + 5.5, false);
        t += 8.0;
        // Palme à l'unisson : halo de chorus
        s.set (t - 0.1, [] (Params& q) { q.gambe = 0; q.onde = 1; q.palmeAccord = Accord::Unisson; q.racine = 9; q.principal = 0.6f; });
        t = phrase (s, t, -7, 0.6f);
        t += 2.0;
        // Grand gong, Nasillard fort, attaques nettes
        s.set (t - 0.1, [] (Params& q) { q.onde = 0.3f; q.nasillard = 1; q.palme = 0; q.metallique = 1; q.metalTaille = 0.95f; q.principal = 0.2f; });
        s.note (t, 0.25, 60, 1.0f); s.note (t + 0.8, 0.25, 67, 1.0f); s.note (t + 1.6, 1.4, 63, 0.95f);
        t += 5.0;
        // Fantôme : Onde + Souffle dans les ressorts
        s.set (t - 0.1, [] (Params& q) { q.nasillard = 0; q.onde = 1; q.souffle = 0.8f; q.metallique = 0; q.resonance = 1; q.principal = 0.3f; q.feutre = 0.5f; q.attaque = 0.9f; });
        t = phrase (s, t, -12, 0.3f);
        render (dir + "04_detournements.wav", s, p, 5.0);
    }

    // 5. Jeu au clavier : notes nettes, sans glissando
    {
        Score s; Params p; p.mode = Mode::Clavier; p.gambe = 0.6f; p.nasillard = 0.5f; p.onde = 0.4f;
        p.attaque = 0.15f; p.relache = 0.08f; p.salle = 0.25f; p.vibrato = 0.3f;
        const int m[] = { 72, 74, 76, 79, 77, 76, 74, 72, 71, 72, 74, 67 };
        double t = 0.2;
        for (int i = 0; i < 12; ++i) { s.note (t, i == 11 ? 1.6 : 0.18, m[i], 0.8f); t += 0.22; }
        t += 1.8;
        p.mode = Mode::Clavier;
        for (int i = 0; i < 12; ++i) { s.note (t, i == 11 ? 1.6 : 0.2, m[i] - 12, 0.95f); t += 0.22; }
        render (dir + "05_clavier.wav", s, p);
    }
    // 6. Ruban à la souris (test du chemin rubanDown / rubanMove / rubanUp)
    {
        Score s; Params p; p.palme = 0.4f; p.salle = 0.3f;
        s.at (0.2, [] (Engine& e, Params&) { e.rubanDown (60.0f, 0.5f); });
        for (int i = 0; i < 120; ++i)
        {
            const double t = 0.25 + i * 0.025;
            const float pitch = 60.0f + 12.0f * std::sin ((float) i * 0.05f);
            const float inten = 0.4f + 0.5f * (float) i / 120.0f;
            s.at (t, [=] (Engine& e, Params&) { e.rubanMove (pitch, inten); });
        }
        s.at (3.4, [] (Engine& e, Params&) { e.rubanUp(); });
        render (dir + "06_ruban_souris.wav", s, p);
    }
    return 0;
}
