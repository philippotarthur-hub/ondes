// Ondes — moteur de son (Strangelove)
// Synthèse d'ondes musicales à ruban : oscillateur additif à timbres mélangeables,
// touche d'intensité, ruban (glissando / vibrato), et quatre diffuseurs :
// Principal, Résonance (ressorts), Métallique (gong), Palme (cordes sympathiques).
// Aucune dépendance à JUCE : utilisé tel quel par le plugin et par le rendu hors-ligne.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ondes
{

constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- briques DSP

struct Rng
{
    uint32_t s;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xFFFFFF) / 16777216.0f; }
    float bipolar() { return next() * 2.0f - 1.0f; }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (float B0, float B1, float B2, float A0, float A1, float A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    static float w (float sr, float f) { return kTwoPi * clampf (f, 5.0f, sr * 0.45f) / sr; }
    void lowpass (float sr, float f, float q)
    {
        const float c = std::cos (w (sr, f)), al = std::sin (w (sr, f)) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (float sr, float f, float q)
    {
        const float c = std::cos (w (sr, f)), al = std::sin (w (sr, f)) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass (float sr, float f, float q)   // gain 0 dB au centre
    {
        const float c = std::cos (w (sr, f)), al = std::sin (w (sr, f)) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (float sr, float f, float q, float db)
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float c = std::cos (w (sr, f)), al = std::sin (w (sr, f)) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
};

struct OnePole
{
    float a = 1, y = 0;
    void setCutoff (float sr, float f) { a = 1.0f - std::exp (-kTwoPi * clampf (f, 1.0f, sr * 0.49f) / sr); }
    void setTime (float sr, float seconds) { a = seconds <= 0 ? 1.0f : 1.0f - std::exp (-1.0f / (seconds * sr)); }
    inline float process (float x) { y += a * (x - y); return y; }
};

struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void init (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d = 0 : dernier échantillon écrit. Lire avant push : tap (N - 1) = retard de N.
    inline float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    inline float tapf (float d) const
    {
        const int i = (int) d;
        const float f = d - (float) i;
        const float a = tap (i), b = tap (i + 1);
        return a + (b - a) * f;
    }
};

struct SchroederAllpass
{
    DelayLine d; int n = 1; float g = 0.6f;
    void init (int len, float gain) { n = std::max (1, len); d.init (n + 1); g = gain; }
    inline float process (float x)
    {
        const float s = d.tap (n - 1);
        const float v = x + g * s;
        d.push (v);
        return s - g * v;
    }
};

// ---------------------------------------------------------------- paramètres

enum class Mode : int { Ruban = 0, Clavier = 1 };
enum class Molette : int { Vibrato = 0, Touche = 1 };
enum class Accord : int { Chromatique = 0, Majeur, Mineur, Pentatonique, Spectral, Unisson, Count };

struct Params
{
    // Timbres (tirettes mélangeables)
    float onde = 1.0f, creux = 0.0f, gambe = 0.0f, nasillard = 0.0f, octaviant = 0.0f, souffle = 0.0f;
    float feutre = 0.75f;          // 0 = sombre, 1 = ouvert

    // Jeu
    Mode mode = Mode::Ruban;
    Molette molette = Molette::Vibrato;
    float glissando = 0.22f;       // s (pour un intervalle d'une octave)
    float vibrato = 0.45f;         // profondeur du vibrato automatique 0..1
    float vitesse = 5.6f;          // Hz
    float attaque = 0.4f;          // 0 = attaques nettes, 1 = attaques très souples
    float relache = 0.18f;         // s
    float courbure = 2.0f;         // demi-tons du pitch bend
    float derive = 0.3f;           // instabilité analogique 0..1

    // Diffuseurs
    float principal = 1.0f, resonance = 0.0f, metallique = 0.0f, palme = 0.0f;

    // Détournement
    Accord palmeAccord = Accord::Chromatique;
    int racine = 0;                // 0 = do
    float palmeTenue = 0.55f;      // 0..1
    float metalTaille = 0.5f;      // 0 = petit gong aigu, 1 = grand gong grave

    // Sortie
    float salle = 0.25f, volume = 0.8f;
};

// ---------------------------------------------------------------- diffuseurs

// Haut-parleur à pavillon des années 30 : bande passante limitée, petite résonance de caisse.
class Speaker
{
public:
    void prepare (float sr)
    {
        hp.highpass (sr, 70.0f, 0.75f);
        body.peak (sr, 190.0f, 1.1f, 2.0f);
        presence.peak (sr, 2600.0f, 0.9f, 1.8f);
        lp.lowpass (sr, 8500.0f, 0.65f);
        hp.reset(); body.reset(); presence.reset(); lp.reset();
    }
    inline float process (float x)
    {
        x = hp.process (x);
        x = body.process (x);
        x = presence.process (x);
        // cône légèrement non linéaire : un peu d'harmonique paire quand ça pousse
        x = std::tanh (1.25f * (x + 0.06f * x * x)) * 0.8f;
        return lp.process (x);
    }
private:
    Biquad hp, body, presence, lp;
};

// Diffuseur « Résonance » : haut-parleur couplé à des ressorts. Chaque ressort est une
// boucle à retard avec une chaîne de passe-tout étirés (dispersion : les graves arrivent
// après les aigus, le « boing » caractéristique).
class Springs
{
public:
    static constexpr int kSprings = 3, kStages = 70, kMaxK = 8;

    void prepare (float sr)
    {
        fs = sr;
        K = std::max (1, std::min (kMaxK, (int) std::lround (3.0f * sr / 48000.0f)));
        const float lens[kSprings] = { 0.0331f, 0.0397f, 0.0459f };
        const float pans[kSprings] = { 0.25f, 0.75f, 0.5f };
        for (int s = 0; s < kSprings; ++s)
        {
            auto& sp = springs[(size_t) s];
            sp.n = (int) (lens[s] * sr);
            sp.d.init (sp.n + 2);
            sp.lp.lowpass (sr, 4300.0f, 0.6f);
            sp.hp.highpass (sr, 110.0f, 0.6f);
            sp.lp.reset(); sp.hp.reset();
            // délai de groupe moyen des passe-tout ≈ kStages * K
            const float loop = (float) sp.n + kStages * K * 1.0f;
            sp.g = std::pow (10.0f, -3.0f * loop / (3.2f * sr));
            sp.pl = std::cos (pans[s] * kPi * 0.5f);
            sp.pr = std::sin (pans[s] * kPi * 0.5f);
            for (auto& st : sp.xs) st.fill (0.0f);
            for (auto& st : sp.ys) st.fill (0.0f);
        }
        idx = 0;
        inLp.lowpass (sr, 5000.0f, 0.7f); inLp.reset();
    }

    inline void process (float x, float& outL, float& outR)
    {
        x = inLp.process (x);
        outL = outR = 0.0f;
        for (auto& sp : springs)
        {
            float u = sp.d.tap (sp.n - 1);
            for (int st = 0; st < kStages; ++st)
            {
                auto& xs = sp.xs[(size_t) st];
                auto& ys = sp.ys[(size_t) st];
                const float y = a * u + xs[(size_t) idx] - a * ys[(size_t) idx];
                xs[(size_t) idx] = u; ys[(size_t) idx] = y;
                u = y;
            }
            u = sp.hp.process (sp.lp.process (u));
            sp.d.push (x * 0.6f + sp.g * u);
            outL += u * sp.pl;
            outR += u * sp.pr;
        }
        idx = (idx + 1) % K;
        outL *= 0.5f; outR *= 0.5f;
    }

private:
    struct Spring
    {
        DelayLine d; int n = 1; float g = 0.8f, pl = 0.7f, pr = 0.7f;
        Biquad lp, hp;
        std::array<std::array<float, kMaxK>, kStages> xs {}, ys {};
    };
    std::array<Spring, kSprings> springs;
    Biquad inLp;
    float fs = 48000.0f, a = -0.62f;
    int K = 3, idx = 0;
};

// Diffuseur « Métallique » : la membrane du haut-parleur est un gong.
// Le son direct traverse la plaque (résonances larges et irrégulières) ; la plaque,
// secouée de façon non linéaire, nourrit aussi une banque de modes inharmoniques
// (par paires légèrement désaccordées) qui chatoient et sonnent après la note.
class Gong
{
public:
    static constexpr int kModes = 96, kPlate = 9;

    void prepare (float sr)
    {
        fs = sr;
        Rng gen (0xC0FFEEu);
        for (int i = 0; i < kModes; ++i)
        {
            auto& m = modes[(size_t) i];
            const float t = ((float) (i / 2) + gen.next() * 0.9f) / (kModes / 2);
            m.base = 120.0f * std::pow (80.0f, t);                     // 120 Hz → 9,6 kHz
            if (i & 1) m.base *= 1.0f + 0.002f + 0.005f * gen.next(); // jumeau qui bat
            m.g = (0.35f + 0.65f * gen.next()) * (gen.next() < 0.5f ? -1.0f : 1.0f)
                  * std::pow (m.base / 400.0f, -0.35f);
            const float p = gen.next();
            m.pl = std::cos (p * kPi * 0.5f);
            m.pr = std::sin (p * kPi * 0.5f);
            m.y1 = m.y2 = 0;
        }
        for (int i = 0; i < kPlate; ++i)
        {
            plateBase[i] = 260.0f * std::pow (1.52f, (float) i) * (0.92f + 0.16f * gen.next());
            plateGain[i] = 5.0f + 5.0f * gen.next();
            plate[i].reset();
        }
        hp.highpass (sr, 140.0f, 0.7f); hp.reset();
        noiseLp.lowpass (sr, 7000.0f, 0.6f); noiseLp.reset();
        envF.setTime (sr, 0.01f); envF.y = 0;
        lastTaille = -1.0f;
        fb = fbPrev = 0.0f;
    }

    void setTaille (float taille)
    {
        if (std::abs (taille - lastTaille) < 1e-3f) return;
        lastTaille = taille;
        const float ratio = std::pow (2.0f, (0.5f - taille) * 1.6f);
        const float decayScale = 0.5f + taille * 1.2f;
        for (auto& m : modes)
        {
            const float f = clampf (m.base * ratio, 40.0f, fs * 0.42f);
            const float pos = std::log (f / 120.0f) / std::log (80.0f);
            const float t60 = (0.35f + 2.4f * clampf (1.0f - pos, 0.0f, 1.0f)) * decayScale;
            const float r = std::exp (-6.9078f / (t60 * fs));
            const float w = kTwoPi * f / fs;
            m.a1 = -2.0f * r * std::cos (w);
            m.a2 = r * r;
            m.b0 = (1.0f - r) * 2.0f * std::max (0.05f, std::sin (w));  // gain ≈ 1 à la résonance
        }
        for (int i = 0; i < kPlate; ++i)
            plate[i].peak (fs, plateBase[i] * ratio, 7.0f + (float) i, plateGain[i]);
    }

    inline void process (float x, float& outL, float& outR)
    {
        x = hp.process (x);

        // son direct à travers la plaque
        float d = x;
        for (auto& b : plate) d = b.process (d);
        d *= 0.6f;

        // la plaque frise : bruit modulé par le signal (+ couplage non linéaire des modes)
        const float env = envF.process (std::abs (x));
        const float sizzle = noiseLp.process (rng.bipolar()) * env * env * 1.5f;
        const float e = x * 0.8f + sizzle + 0.3f * std::tanh (3.0f * fb);

        float sum = 0.0f, l = 0.0f, r = 0.0f;
        for (auto& m : modes)
        {
            const float y = m.b0 * e - m.a1 * m.y1 - m.a2 * m.y2;
            m.y2 = m.y1; m.y1 = y;
            const float v = y * m.g;
            sum += v; l += v * m.pl; r += v * m.pr;
        }
        fb = sum - fbPrev; fbPrev = sum;
        outL = d + l * 3.5f;
        outR = d + r * 3.5f;
    }

private:
    struct Mode { float base = 440, a1 = 0, a2 = 0, b0 = 0, y1 = 0, y2 = 0, g = 1, pl = 0.7f, pr = 0.7f; };
    std::array<Mode, kModes> modes;
    Biquad plate[kPlate];
    float plateBase[kPlate] {}, plateGain[kPlate] {};
    Biquad hp, noiseLp;
    OnePole envF;
    Rng rng { 0xBEEFu };
    float fs = 48000.0f, lastTaille = -1.0f, fb = 0.0f, fbPrev = 0.0f;
};

// Diffuseur « Palme » : douze cordes tendues sur une caisse, mises en vibration par
// sympathie. Chaque corde = guide d'onde (retard + passe-tout fractionnaire + filtre de perte).
class Palme
{
public:
    static constexpr int kStrings = 12;

    void prepare (float sr)
    {
        fs = sr;
        for (auto& s : strings) { s.d.init ((int) (sr / 25.0f) + 8); s.d.clear(); s.apX = s.apY = s.lp = 0; }
        bodyLo.peak (sr, 240.0f, 1.2f, 3.0f); bodyLo.reset();
        bodyHi.peak (sr, 1900.0f, 1.5f, 2.0f); bodyHi.reset();
        inHp.highpass (sr, 60.0f, 0.7f); inHp.reset();
        lastKey = -1;
    }

    void configure (Accord accord, int racine, float tenue)
    {
        const int key = (int) accord * 10000 + racine * 100 + (int) (tenue * 99.0f);
        if (key == lastKey) return;
        lastKey = key;

        // Notes MIDI des douze cordes
        std::array<float, kStrings> notes {};
        const float base = 36.0f + (float) racine;   // do1 = 36
        auto fromSet = [&] (const std::vector<int>& set)
        {
            for (int i = 0; i < kStrings; ++i)
                notes[(size_t) i] = base + (float) (set[(size_t) i % set.size()] + 12 * (int) ((size_t) i / set.size()));
        };
        switch (accord)
        {
            case Accord::Majeur:       fromSet ({ 0, 4, 7 }); break;
            case Accord::Mineur:       fromSet ({ 0, 3, 7 }); break;
            case Accord::Pentatonique: fromSet ({ 0, 2, 4, 7, 9 }); break;
            case Accord::Spectral:
                for (int i = 0; i < kStrings; ++i)
                    notes[(size_t) i] = base - 12.0f + 12.0f * std::log2 ((float) (i + 1));
                break;
            case Accord::Unisson:
            {
                const float cents[kStrings] = { 0, 7, -6, 12, -11, 3, -3, 18, -16, 9, -9, 0 };
                for (int i = 0; i < kStrings; ++i)
                    notes[(size_t) i] = base + 12.0f * (float) (i % 3) + cents[i] * 0.01f;
                break;
            }
            case Accord::Chromatique:
            case Accord::Count:
            default:
                for (int i = 0; i < kStrings; ++i) notes[(size_t) i] = base + (float) i;
                break;
        }

        const float t60 = 1.5f + tenue * tenue * 14.0f;
        for (int i = 0; i < kStrings; ++i)
        {
            auto& s = strings[(size_t) i];
            const float f = 440.0f * std::pow (2.0f, (notes[(size_t) i] - 69.0f) / 12.0f);
            // filtre de perte : cordes graves plus sombres, aiguës plus brillantes
            s.lpA = clampf (0.55f + 0.004f * (notes[(size_t) i] - 36.0f) * 4.0f, 0.5f, 0.92f);
            const float lpDelay = (1.0f - s.lpA) / s.lpA;
            const float L = fs / f;
            int M = (int) std::floor (L - lpDelay - 0.5f);
            M = std::max (2, M);
            const float frac = clampf (L - lpDelay - (float) M, 0.1f, 1.9f);
            s.M = M;
            s.apC = (1.0f - frac) / (1.0f + frac);
            s.fb = std::pow (10.0f, -3.0f * L / (t60 * fs));
            const float p = (i % 2 == 0) ? 0.15f + 0.3f * (float) i / kStrings : 0.85f - 0.3f * (float) i / kStrings;
            s.pl = std::cos (p * kPi * 0.5f);
            s.pr = std::sin (p * kPi * 0.5f);
            s.inG = (1.0f - s.fb) * 9.0f;
        }
    }

    inline void process (float x, float& outL, float& outR)
    {
        x = inHp.process (x);
        float l = 0, r = 0;
        for (auto& s : strings)
        {
            const float u = s.d.tap (s.M - 1);
            const float y = s.apC * u + s.apX - s.apC * s.apY;
            s.apX = u; s.apY = y;
            s.lp += s.lpA * (y - s.lp);
            const float v = s.lp;
            s.d.push (x * s.inG + s.fb * v);
            l += v * s.pl; r += v * s.pr;
        }
        outL = bodyHi.process (bodyLo.process (l)) * 0.27f;
        // la caisse colore surtout la gauche ; on garde un peu d'asymétrie stéréo naturelle
        outR = r * 0.27f;
    }

private:
    struct Str { DelayLine d; int M = 100; float apC = 0, apX = 0, apY = 0, lp = 0, lpA = 0.7f, fb = 0.99f, inG = 0.05f, pl = 0.7f, pr = 0.7f; };
    std::array<Str, kStrings> strings;
    Biquad bodyLo, bodyHi, inHp;
    float fs = 48000.0f;
    int lastKey = -1;
};

// Salle : réverbération FDN à 8 lignes, légèrement modulée.
class Salle
{
public:
    static constexpr int N = 8;
    void prepare (float sr)
    {
        fs = sr;
        const float ms[N] = { 29.3f, 37.9f, 43.1f, 51.7f, 59.3f, 67.1f, 73.9f, 83.3f };
        const float rates[N] = { 0.11f, 0.17f, 0.23f, 0.29f, 0.37f, 0.41f, 0.47f, 0.53f };
        for (int i = 0; i < N; ++i)
        {
            len[i] = ms[i] * 0.001f * sr;
            line[i].init ((int) (len[i] + 40));
            g[i] = std::pow (10.0f, -3.0f * len[i] / (2.6f * sr));
            damp[i].setCutoff (sr, 5200.0f); damp[i].y = 0;
            lfoInc[i] = kTwoPi * rates[i] / sr;
            lfo[i] = (float) i;
        }
        preN = (int) (0.018f * sr);
        pre.init (preN + 2);
        const float apMs[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
        for (int i = 0; i < 4; ++i) ap[i].init ((int) (apMs[i] * 0.001f * sr), 0.62f);
        modDepth = 0.00012f * sr;
    }

    inline void process (float in, float& L, float& R)
    {
        float x = pre.tap (preN - 1);
        pre.push (in);
        for (auto& a : ap) x = a.process (x);

        float v[N], o[N];
        for (int i = 0; i < N; ++i)
        {
            lfo[i] += lfoInc[i]; if (lfo[i] > kTwoPi) lfo[i] -= kTwoPi;
            o[i] = damp[i].process (line[i].tapf (len[i] + modDepth * std::sin (lfo[i]) - 1.0f));
            v[i] = o[i] * g[i];
        }
        // Hadamard 8 points
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[j], b = v[j + h];
                    v[j] = a + b; v[j + h] = a - b;
                }
        const float norm = 0.35355339f;
        for (int i = 0; i < N; ++i)
            line[i].push (v[i] * norm + x * ((i & 1) ? 0.4f : -0.4f));

        L = (o[0] + o[2] + o[4] + o[6]) * 0.4f;
        R = (o[1] + o[3] + o[5] + o[7]) * 0.4f;
    }

private:
    DelayLine line[N], pre;
    SchroederAllpass ap[4];
    OnePole damp[N];
    float len[N] {}, g[N] {}, lfo[N] {}, lfoInc[N] {};
    float fs = 48000.0f, modDepth = 5.0f;
    int preN = 800;
};

// ---------------------------------------------------------------- moteur

class Engine
{
public:
    static constexpr int kHarm = 64;
    static constexpr int kCtrl = 16;   // période de mise à jour du spectre (échantillons)

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        speaker.prepare (sr);
        springs.prepare (sr);
        gong.prepare (sr);
        palme.prepare (sr);
        salle.prepare (sr);
        for (auto& b : breath) b.reset();
        breathHp.highpass (sr, 2500.0f, 0.7f); breathHp.reset();
        driftLp.setCutoff (sr, 0.35f); wobbleLp.setCutoff (sr, 0.8f);
        for (auto* s : { &sPrincipal, &sResonance, &sMetal, &sPalme, &sSalle, &sVolume, &sExpr })
            s->setTime (sr, 0.03f);
        sPrincipal.y = params.principal; sResonance.y = params.resonance;
        sMetal.y = params.metallique; sPalme.y = params.palme;
        sSalle.y = params.salle; sVolume.y = params.volume; sExpr.y = 1.0f;
        levelSmooth.setTime (sr, 0.12f);
        reset();
    }

    void reset()
    {
        stackSize = 0; sustain = false; x = 0; xTarget = 0; releasing = false;
        phase = 0; ampCur.fill (0); ampTgt.fill (0); ampStep.fill (0);
        ctrlCount = 0; glideActive = false;
    }

    void setParams (const Params& p) { params = p; }
    const Params& getParams() const { return params; }

    // ------------------------------------------------ événements MIDI
    void noteOn (int note, float velocity)
    {
        velocity = clampf (velocity, 0.0f, 1.0f);
        removeFromStack (note);
        const bool held = stackSize > 0 || (sustain && x > 0.0f && ! releasing);
        if (stackSize < (int) stack.size()) stack[(size_t) stackSize++] = note;

        if (! held)
        {
            const bool ruban = params.mode == Mode::Ruban;
            if (releasing && x > 0.15f && ruban)
                startGlide ((float) note, 0.06f);      // on « rattrape » la note qui s'éteint
            else
            {
                pitch = (float) note; glideActive = false;
            }
            startAttack (velocity);
        }
        else
        {
            if (params.mode == Mode::Ruban) startGlide ((float) note, -1.0f);
            else { pitch = (float) note; glideActive = false; }
            // la main gauche suit un peu la nouvelle vélocité
            levelTarget = lerp (levelTarget, velToLevel (velocity), 0.5f);
        }
    }

    void noteOff (int note)
    {
        const bool wasTop = stackSize > 0 && stack[(size_t) stackSize - 1] == note;
        removeFromStack (note);
        if (stackSize > 0)
        {
            if (wasTop)
            {
                const float n = (float) stack[(size_t) stackSize - 1];
                if (params.mode == Mode::Ruban) startGlide (n, -1.0f);
                else { pitch = n; glideActive = false; }
            }
        }
        else if (! sustain && ! rubanHeld)
            startRelease();
    }

    void setSustain (bool on)
    {
        sustain = on;
        if (! on && stackSize == 0 && ! rubanHeld) startRelease();
    }

    // Ruban joué à la souris : position en demi-tons (MIDI), intensité 0..1
    void rubanDown (float p, float intensity)
    {
        rubanHeld = true; rubanTarget = p; rubanIntensity = clampf (intensity, 0.0f, 1.0f);
        const bool held = stackSize > 0 || (sustain && x > 0.0f && ! releasing);
        glideActive = false;
        if (! held) { pitch = p; startAttack (0.75f); }
    }
    void rubanMove (float p, float intensity) { rubanTarget = p; rubanIntensity = clampf (intensity, 0.0f, 1.0f); }
    void rubanUp()
    {
        if (! rubanHeld) return;
        rubanHeld = false;
        if (stackSize == 0 && ! sustain) startRelease();
    }

    void allNotesOff() { stackSize = 0; sustain = false; rubanHeld = false; startRelease(); }
    void setPitchBend (float v) { bend = clampf (v, -1.0f, 1.0f); }
    void setModWheel (float v) { wheel = clampf (v, 0.0f, 1.0f); wheelSeen = true; }
    void setExpression (float v) { expression = clampf (v, 0.0f, 1.0f); }
    void setPressure (float v) { pressure = clampf (v, 0.0f, 1.0f); }

    // ------------------------------------------------ rendu
    void process (float* outL, float* outR, int n)
    {
        palme.configure (params.palmeAccord, params.racine, params.palmeTenue);
        gong.setTaille (params.metalTaille);

        for (int i = 0; i < n; ++i)
        {
            if (ctrlCount == 0) updateControl();
            ctrlCount = (ctrlCount + 1) % kCtrl;

            // --- oscillateur additif (récurrence de Tchebychev)
            phase += phaseInc;
            if (phase >= 1.0) phase -= 1.0;
            const double ph = phase * 6.283185307179586;
            const double c2 = 2.0 * std::cos (ph);
            double sPrev = 0.0, sCur = std::sin (ph), acc = 0.0;
            for (int k = 0; k < numHarm; ++k)
            {
                ampCur[(size_t) k] += ampStep[(size_t) k];
                acc += ampCur[(size_t) k] * sCur;
                const double sNext = c2 * sCur - sPrev;
                sPrev = sCur; sCur = sNext;
            }
            float tone = (float) acc;

            // --- souffle : bruit accordé sur la fondamentale et l'octave
            if (breathAmt > 1e-4f)
            {
                const float wn = rng.bipolar();
                tone += breathAmt * (breath[0].process (wn) * 1.6f + breath[1].process (wn) * 0.9f
                                     + breathHp.process (wn) * 0.05f);
            }

            // --- touche d'intensité
            advanceEnvelope();
            const float amp = x * x * levelCur * (1.0f + accent) * flutter * sExpr.process (exprTarget());
            accent *= accentDecay;
            const float s = tone * amp * 0.42f;

            // --- diffuseurs
            const float spk = speaker.process (s);
            const float gP = sPrincipal.process (params.principal);
            const float gR = sResonance.process (params.resonance);
            const float gM = sMetal.process (params.metallique);
            const float gA = sPalme.process (params.palme);

            float L = spk * gP, R = spk * gP;
            if (gR > 1e-4f)
            {
                float a, b; springs.process (spk, a, b);
                L += gR * (0.45f * spk + a); R += gR * (0.45f * spk + b);
            }
            if (gM > 1e-4f)
            {
                float a, b; gong.process (s, a, b);
                L += gM * a; R += gM * b;
            }
            if (gA > 1e-4f)
            {
                float a, b; palme.process (s, a, b);
                L += gA * (0.65f * spk + a); R += gA * (0.65f * spk + b);
            }

            // --- salle
            const float gS = sSalle.process (params.salle);
            if (gS > 1e-4f)
            {
                float wl, wr; salle.process ((L + R) * 0.5f, wl, wr);
                const float dry = 1.0f - 0.35f * gS;
                L = L * dry + wl * gS * 0.9f;
                R = R * dry + wr * gS * 0.9f;
            }

            const float vol = sVolume.process (params.volume) * 1.25f;
            outL[i] = softClip (L * vol);
            outR[i] = softClip (R * vol);
        }
    }

    float currentPitch() const { return pitch; }
    float currentLevel() const { return x * x * levelCur; }

private:
    // ---------------------------------------------- contrôle (toutes les kCtrl éch.)
    void updateControl()
    {
        const float dt = (float) kCtrl / sr;

        // ruban à la souris : le doigt suit la bague, avec l'inertie de la main
        if (rubanHeld)
        {
            glideActive = false;
            pitch += (rubanTarget - pitch) * (1.0f - std::exp (-dt / 0.015f));
        }

        // glissando
        if (glideActive)
        {
            glideT += dt;
            const float t = clampf (glideT / glideDur, 0.0f, 1.0f);
            const float e = t * t * (3.0f - 2.0f * t);
            pitch = lerp (glideFrom, glideTo, e);
            if (t >= 1.0f) { glideActive = false; vibDelay = 0.06f; vibRiseRate = 1.0f / 0.35f; }
        }

        // vibrato : retard puis montée, plus faible pendant que le doigt glisse
        if (glideActive) vibRamp = std::max (0.35f, vibRamp - dt * 2.0f);
        else if (vibDelay > 0) vibDelay -= dt;
        else vibRamp = std::min (1.0f, vibRamp + dt * vibRiseRate);

        // aléas analogiques (bruit filtré, mis à jour au rythme de contrôle)
        for (int k = 0; k < kCtrl; ++k) { driftLp.process (rng.bipolar()); wobbleLp.process (rng.bipolar()); }
        // normalisation : écart-type ≈ 1 quelle que soit la fréquence d'échantillonnage
        const float drift = clampf (driftLp.y / std::sqrt (driftLp.a / 6.0f), -2.5f, 2.5f);
        const float wob = clampf (wobbleLp.y / std::sqrt (wobbleLp.a / 6.0f), -2.5f, 2.5f);

        const float rate = params.vitesse * (1.0f + 0.07f * wob);
        vibPhase += kTwoPi * rate * dt;
        if (vibPhase > kTwoPi) vibPhase -= kTwoPi;
        float depthCents = params.vibrato * 30.0f * vibRamp * (1.0f + 0.15f * drift);
        if (params.molette == Molette::Vibrato) depthCents += wheel * 55.0f;
        depthCents += pressure * 40.0f;
        const float vib = depthCents * 0.01f * std::sin (vibPhase);

        const float driftSemis = params.derive * 0.07f * drift;
        flutter = 1.0f + params.derive * 0.025f * wob;

        const float p = pitch + vib + driftSemis + bend * params.courbure;
        const float f0 = 440.0f * std::pow (2.0f, (p - 69.0f) / 12.0f);
        phaseInc = (double) f0 / (double) sr;

        computeSpectrum (f0);
        for (int k = 0; k < kHarm; ++k)
            ampStep[(size_t) k] = (ampTgt[(size_t) k] - ampCur[(size_t) k]) / (float) kCtrl;

        // souffle accordé
        breath[0].bandpass (sr, f0, 7.0f);
        breath[1].bandpass (sr, f0 * 2.0f, 6.0f);
        breathAmt = params.souffle * 0.55f / std::sqrt (std::max (1.0f, sumWeights()));

        // niveau (vélocité) lissé
        for (int k = 0; k < kCtrl; ++k) levelSmooth.process (levelTarget);
        levelCur = levelSmooth.y;
    }

    float sumWeights() const
    {
        return params.onde + params.creux + params.gambe + params.nasillard + params.octaviant + params.souffle;
    }

    void computeSpectrum (float f0)
    {
        const float nyqStart = sr * 0.38f, nyqEnd = sr * 0.46f;
        const float fc = 700.0f * std::pow (24.0f, params.feutre);   // 700 Hz → 16,8 kHz
        int count = 0;
        std::array<float, kHarm> onde {}, creux {}, gambe {}, nas {}, oct {};
        float nO = 0, nC = 0, nG = 0, nN = 0, nX = 0;
        for (int k = 1; k <= kHarm; ++k)
        {
            const float f = f0 * (float) k;
            if (f >= nyqEnd) break;
            count = k;
            const auto i = (size_t) (k - 1);
            const bool odd = (k & 1) != 0;
            onde[i] = k == 1 ? 1.0f : k == 2 ? 0.03f : k == 3 ? 0.012f : 0.0f;
            creux[i] = odd ? std::pow ((float) k, -1.45f) : 0.025f / (float) k;
            gambe[i] = std::pow ((float) k, -0.8f) * (k == 1 ? 0.8f : 1.0f);
            {
                const float lg = std::log2 (f / 1500.0f);
                const float formant = 0.22f + 1.7f * std::exp (-lg * lg / (2.0f * 0.42f * 0.42f));
                const float lowCut = f < 500.0f ? 0.45f + 0.55f * f / 500.0f : 1.0f;
                nas[i] = std::pow ((float) k, -0.75f) * formant * lowCut;
            }
            switch (k)
            {
                case 1: oct[i] = 0.55f; break;
                case 2: oct[i] = 1.0f; break;
                case 3: oct[i] = 0.16f; break;
                case 4: oct[i] = 0.42f; break;
                case 6: oct[i] = 0.14f; break;
                case 8: oct[i] = 0.08f; break;
                default: oct[i] = odd ? 0.03f / (float) k : 0.02f; break;
            }
            nO += onde[i] * onde[i]; nC += creux[i] * creux[i]; nG += gambe[i] * gambe[i];
            nN += nas[i] * nas[i]; nX += oct[i] * oct[i];
        }
        auto inv = [] (float e) { return e > 0 ? 1.0f / std::sqrt (e) : 0.0f; };
        const float wO = params.onde * inv (nO), wC = params.creux * inv (nC), wG = params.gambe * inv (nG),
                    wN = params.nasillard * inv (nN), wX = params.octaviant * inv (nX);
        const float norm = 1.0f / std::sqrt (std::max (1.0f, sumWeights()));
        numHarm = std::max (1, count);
        for (int k = 1; k <= kHarm; ++k)
        {
            const auto i = (size_t) (k - 1);
            if (k > count) { ampTgt[i] = 0; continue; }
            const float f = f0 * (float) k;
            const float r = f / fc;
            const float lp = 1.0f / std::sqrt (1.0f + r * r * r * r);
            const float band = f < nyqStart ? 1.0f : clampf ((nyqEnd - f) / (nyqEnd - nyqStart), 0.0f, 1.0f);
            ampTgt[i] = (onde[i] * wO + creux[i] * wC + gambe[i] * wG + nas[i] * wN + oct[i] * wX) * norm * lp * band;
        }
        // garder les amplitudes au-delà de numHarm en extinction propre
        for (int k = numHarm; k < kHarm; ++k) if (std::abs (ampCur[(size_t) k]) > 1e-9f) numHarm = k + 1;
    }

    // ---------------------------------------------- touche d'intensité
    static float velToLevel (float v) { return dbToGain (-26.0f * std::pow (1.0f - v, 1.3f)); }

    void startAttack (float v)
    {
        releasing = false;
        xTarget = 1.0f;
        levelTarget = velToLevel (v);
        if (x < 0.02f) { levelSmooth.y = levelTarget; levelCur = levelTarget; }
        // vélocité forte → attaque nette ; douce → crescendo à la main gauche
        const float base = std::exp (lerp (std::log (0.9f), std::log (0.005f), std::pow (v, 0.75f)));
        const float t = base * (0.25f + 2.0f * params.attaque);
        xRate = 1.0f / (std::max (0.002f, t) * sr);
        const float acc = clampf ((v - 0.65f) / 0.35f, 0.0f, 1.0f);
        accent = 0.3f * acc;
        accentDecay = std::exp (-1.0f / (0.06f * sr));
        vibRamp = 0.0f; vibDelay = 0.2f; vibRiseRate = 1.0f / 0.55f;
    }

    void startRelease()
    {
        if (x <= 0.0f) return;
        releasing = true;
        xTarget = 0.0f;
        xRate = 1.0f / (std::max (0.005f, params.relache) * sr);
    }

    inline void advanceEnvelope()
    {
        if (x < xTarget) x = std::min (xTarget, x + xRate);
        else if (x > xTarget) { x = std::max (xTarget, x - xRate); if (x <= 0.0f) releasing = false; }
    }

    float exprTarget() const
    {
        float e = expression;
        if (params.molette == Molette::Touche && wheelSeen) e *= 0.04f + 0.96f * wheel;
        if (rubanHeld) e *= 0.04f + 0.96f * rubanIntensity;
        return e;
    }

    void startGlide (float to, float forcedDur)
    {
        const float dist = std::abs (to - pitch);
        float dur = forcedDur > 0 ? forcedDur
                                  : params.glissando * (0.4f + 0.6f * std::sqrt (std::min (dist, 24.0f) / 12.0f));
        if (dur < 0.004f || dist < 1e-3f) { pitch = to; glideActive = false; return; }
        glideFrom = pitch; glideTo = to; glideT = 0; glideDur = dur; glideActive = true;
    }

    void removeFromStack (int note)
    {
        int j = 0;
        for (int i = 0; i < stackSize; ++i)
            if (stack[(size_t) i] != note) stack[(size_t) j++] = stack[(size_t) i];
        stackSize = j;
    }

    static inline float softClip (float v)
    {
        const float a = std::abs (v);
        if (a <= 0.7f) return v;
        const float s = 0.7f + 0.3f * std::tanh ((a - 0.7f) / 0.3f);
        return v < 0 ? -s : s;
    }

    // ---------------------------------------------- état
    Params params;
    float sr = 48000.0f;

    Speaker speaker; Springs springs; Gong gong; Palme palme; Salle salle;
    OnePole sPrincipal, sResonance, sMetal, sPalme, sSalle, sVolume, sExpr, levelSmooth;

    std::array<int, 16> stack {};
    int stackSize = 0;
    bool sustain = false;

    float pitch = 60.0f, glideFrom = 60, glideTo = 60, glideT = 0, glideDur = 0.1f;
    bool glideActive = false;
    float bend = 0, wheel = 0, expression = 1.0f, pressure = 0.0f;
    bool wheelSeen = false;
    bool rubanHeld = false;
    float rubanTarget = 60.0f, rubanIntensity = 0.75f;

    float x = 0, xTarget = 0, xRate = 0.001f, levelTarget = 1, levelCur = 1;
    float accent = 0, accentDecay = 0.999f, flutter = 1.0f;
    bool releasing = false;

    float vibPhase = 0, vibRamp = 0, vibDelay = 0, vibRiseRate = 2.0f;
    OnePole driftLp, wobbleLp;
    Rng rng { 0x51A7u };

    double phase = 0, phaseInc = 0;
    std::array<float, kHarm> ampCur {}, ampTgt {}, ampStep {};
    int numHarm = 1, ctrlCount = 0;

    Biquad breath[2], breathHp;
    float breathAmt = 0;
};

} // namespace ondes
