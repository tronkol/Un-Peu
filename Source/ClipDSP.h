#pragma once
// UN PEU - clipping core. Header-only so the editor can draw the exact same transfer curve.
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>

namespace unpeu
{
constexpr float kPi = 3.14159265358979f;

enum Algo
{
    // SMOOTH
    HARD, CUBIC, QUINTIC, TANH, ATAN, ERF, SINE, ALGEBRAIC, SHARP, EXP, RATIONAL, GUDERMANN, CIRCLE, LOG,
    // ANALOG
    TUBE, TRIODE, PENTODE, DIODE, SILICON, GERMANIUM, LED, TRANSISTOR, OPAMP, TAPE, CONSOLE,
    // DYNAMIC (stateful)
    ELASTIC, IRON, HYSTERESIS,
    // CREATIVE
    FOLD, TRIFOLD, BOUNCE, CHEBY, STEPS, RECTIFY, WRAP,
    NUM_ALGOS
};

inline const char* const* algoNames()
{
    static const char* n[] = { "HARD", "CUBIC", "QUINTIC", "TANH", "ATAN", "ERF", "SINE", "ALGEBRAIC", "SHARP", "EXP",
                               "RATIONAL", "GUDERMANN", "CIRCLE", "LOG",
                               "TUBE", "TRIODE", "PENTODE", "DIODE", "SILICON", "GERMANIUM", "LED", "TRANSISTOR", "OPAMP", "TAPE", "CONSOLE",
                               "ELASTIC", "IRON", "HYSTERESIS",
                               "FOLD", "TRIFOLD", "BOUNCE", "CHEBY", "STEPS", "RECTIFY", "WRAP" };
    return n;
}

// first algorithm of each family (for menu headings)
struct Family { int first; const char* name; };
inline const Family* families (int& count)
{
    static const Family f[] = { { HARD, "SMOOTH" }, { TUBE, "ANALOG" }, { ELASTIC, "DYNAMIC" }, { FOLD, "CREATIVE" } };
    count = 4; return f;
}

// Saturating curves f(t): f(0)=0, f'(0)=1, f -> 1. Used inside the knee region.
enum Curve { C_QUAD, C_CUBIC, C_QUINTIC, C_TANH, C_ATAN, C_ERF, C_SINE, C_ALG, C_SHARP, C_EXP, C_RAT, C_GUD, C_CIRCLE, C_LOG };

inline float curveF (int c, float t)
{
    switch (c)
    {
        case C_QUAD:    return t < 2.0f ? t - 0.25f * t * t : 1.0f;               // rounded corner
        case C_CUBIC:   return t < 1.5f ? t - (4.0f / 27.0f) * t * t * t : 1.0f;
        case C_QUINTIC: return t < 1.25f ? t - 0.08192f * t * t * t * t * t : 1.0f;
        case C_TANH:    return std::tanh (t);
        case C_ATAN:    return 0.63661977f * std::atan (1.5707963f * t);
        case C_ERF:     return std::erf (0.88622693f * t);
        case C_SINE:    return t < 1.5707963f ? std::sin (t) : 1.0f;
        case C_ALG:     return t / std::sqrt (1.0f + t * t);
        case C_SHARP:   { const float t2 = t * t; return t / std::sqrt (std::sqrt (1.0f + t2 * t2)); }
        case C_EXP:     return 1.0f - std::exp (-t);
        case C_RAT:     return t / (1.0f + t);
        case C_GUD:     return 1.27323954f * std::atan (std::tanh (0.78539816f * t));
        case C_CIRCLE:  { if (t >= 2.4142136f) return 1.0f; const float d = t - 2.4142136f; return -2.4142136f + std::sqrt (11.656854f - d * d); }
        case C_LOG:     return std::min (1.0f, std::log1p (t));
        default:        return std::min (t, 1.0f);
    }
}

// |x| -> shaped |y|, linear up to T, curve between T and 1 (ceiling normalised to 1)
inline float shapeAbs (int c, float a, float T)
{
    T = std::clamp (T, 0.0f, 1.0f);
    if (a <= T) return a;
    const float w = 1.0f - T;
    if (w < 1.0e-5f) return 1.0f;
    return T + w * curveF (c, (a - T) / w);
}

// Normalised shaper: ceiling = 1. knee 0..1 (0 = hard wall).
// slew 0..1 = how fast the signal moves (ELASTIC, IRON), dir -1..1 = moving away from / towards zero (HYSTERESIS).
inline float shape (int algo, float n, float knee, float slew = 0.5f, float dir = 0.0f)
{
    knee = std::clamp (knee, 0.0f, 1.0f);
    const float T = 1.0f - knee;
    const float a = std::abs (n);
    const float s = n < 0.0f ? -1.0f : 1.0f;
    const bool pos = n >= 0.0f;
    slew = std::clamp (slew, 0.0f, 1.0f);

    // asymmetric helper: negative side has its own ceiling c and curve
    auto asym = [&] (int cp, float Tp, int cn, float Tn, float cNeg)
    { return pos ? shapeAbs (cp, a, Tp) : -cNeg * shapeAbs (cn, a / cNeg, Tn); };

    switch (algo)
    {
        case HARD:       return s * shapeAbs (C_QUAD, a, T);
        case CUBIC:      return s * shapeAbs (C_CUBIC, a, T);
        case QUINTIC:    return s * shapeAbs (C_QUINTIC, a, T);
        case TANH:       return s * shapeAbs (C_TANH, a, T);
        case ATAN:       return s * shapeAbs (C_ATAN, a, T);
        case ERF:        return s * shapeAbs (C_ERF, a, T);
        case SINE:       return s * shapeAbs (C_SINE, a, T);
        case ALGEBRAIC:  return s * shapeAbs (C_ALG, a, T);
        case SHARP:      return s * shapeAbs (C_SHARP, a, T);
        case EXP:        return s * shapeAbs (C_EXP, a, T);
        case RATIONAL:   return s * shapeAbs (C_RAT, a, T);
        case GUDERMANN:  return s * shapeAbs (C_GUD, a, T);
        case CIRCLE:     return s * shapeAbs (C_CIRCLE, a, T);
        case LOG:        return s * shapeAbs (C_LOG, a, T);

        case TUBE:       return asym (C_TANH, T, C_EXP, T, 0.9f);                       // soft top, earlier lower side
        case TRIODE:     return asym (C_ALG, T, C_TANH, T * 0.9f, 0.85f);
        case PENTODE:    return asym (C_SHARP, T, C_SHARP, T, 0.95f);                     // flatter, more square
        case DIODE:      return asym (C_EXP, std::min (T, 0.85f), C_QUAD, T, 0.75f);
        case SILICON:    return s * shapeAbs (C_EXP, a, 1.0f - knee * 0.5f);              // tight symmetric knee
        case GERMANIUM:  return asym (C_RAT, T * 0.6f, C_RAT, T * 0.6f, 0.8f);            // early, mushy
        case LED:        return asym (C_QUAD, std::max (T, 0.9f), C_QUAD, std::max (T, 0.9f), 0.7f);
        case TRANSISTOR: return asym (C_EXP, T * 0.9f, C_CUBIC, T, 1.0f);
        case OPAMP:      return asym (C_QUAD, std::max (T, 0.94f), C_QUAD, std::max (T, 0.94f), 0.97f); // rails
        case TAPE:       return asym (C_TANH, 1.0f - std::max (knee, 0.35f), C_TANH, 1.0f - std::max (knee, 0.4f), 0.97f);
        case CONSOLE:    return s * shapeAbs (C_CUBIC, a, 1.0f - std::max (knee, 0.5f));

        case ELASTIC:    // fast detail -> soft knee, slow peaks -> wall
            return s * shapeAbs (C_TANH, a, 1.0f - knee * (0.12f + 0.88f * slew));
        case IRON:       // transformer-ish: lows saturate softly, transients hit hard
            return s * shapeAbs (C_TANH, a, 1.0f - std::min (1.0f, 0.1f + knee * (0.15f + 0.85f * (1.0f - slew))));
        case HYSTERESIS: // attack clips later than release: tape-like memory
            return s * shapeAbs (C_TANH, a, T + 0.25f * std::max (knee, 0.2f) * std::clamp (dir, -1.0f, 1.0f));

        case FOLD:
        {
            const float Tf = std::min (T, 0.7f);
            if (a <= Tf) return n;
            return s * (Tf + (1.0f - Tf) * std::sin ((a - Tf) / (1.0f - Tf)));
        }
        case TRIFOLD:
        {
            const float Tf = std::min (T, 0.7f);
            if (a <= Tf) return n;
            const float u = std::fmod ((a - Tf) / (1.0f - Tf), 4.0f);
            const float tri = u < 1.0f ? u : (u < 3.0f ? 2.0f - u : u - 4.0f);
            return s * (Tf + (1.0f - Tf) * tri);
        }
        case BOUNCE:     // fold that settles back to the ceiling
        {
            const float Tf = std::min (T, 0.75f);
            if (a <= Tf) return n;
            const float t = (a - Tf) / (1.0f - Tf);
            return s * (Tf + (1.0f - Tf) * (t < 1.5707963f ? std::sin (t) : 1.0f - 0.35f * std::abs (std::sin (2.0f * (t - 1.5707963f))) * std::exp (-0.4f * (t - 1.5707963f))));
        }
        case CHEBY:      // tanh pushed through a 3rd-order Chebyshev blend: loud odd harmonics, still bounded
        {
            const float b = s * shapeAbs (C_TANH, a, T);
            return 0.7f * b + 0.3f * (4.0f * b * b * b - 3.0f * b);
        }
        case STEPS:      // quantised knee: a staircase towards the ceiling
        {
            const float Ts = std::min (T, 0.8f);
            float b = shapeAbs (C_TANH, a, Ts);
            if (b > Ts) { const float q = (1.0f - Ts) / 5.0f; b = Ts + std::floor ((b - Ts) / q + 0.5f) * q; }
            return s * std::min (b, 1.0f);
        }
        case RECTIFY:    // negative peaks flip upwards past the knee
        {
            if (pos) return shapeAbs (C_TANH, a, T);
            const float Tr = std::min (T, 0.8f);
            if (a <= Tr) return n;
            return std::clamp (a - 2.0f * Tr, -1.0f, 1.0f);   // from -Tr it turns back up
        }
        case WRAP:       // digital wrap-around past the ceiling
            return a <= 1.0f ? n : s * (std::fmod (a + 1.0f, 2.0f) - 1.0f);
    }
    return std::clamp (n, -1.0f, 1.0f);
}

// ---------------------------------------------------------------------------------------------
struct SVF   // TPT state variable filter, Butterworth
{
    float g = 0, k = 1.41421356f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (float fc, float fs)
    {
        fc = std::clamp (fc, 10.0f, 0.45f * fs);
        g = std::tan (kPi * fc / fs);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    inline void tick (float v0, float& lp, float& hp)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        lp = v2; hp = v0 - k * v1 - v2;
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline float tick (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setAllpass (float fc, float fs, float q)
    {
        const float w = 2 * kPi * std::clamp (fc, 20.0f, 0.45f * fs) / fs;
        const float c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
        b0 = (1 - al) / a0; b1 = -2 * c / a0; b2 = 1.0f; a1 = b1; a2 = b0;
    }
    // RBJ high shelf (S = 1). invert = exact inverse filter (num/den swapped).
    void setHighShelf (float fc, float fs, float dB, bool invert)
    {
        const float A = std::pow (10.0f, dB / 40.0f);
        const float w = 2 * kPi * std::clamp (fc, 20.0f, 0.45f * fs) / fs;
        const float c = std::cos (w), sn = std::sin (w);
        const float alpha = sn * 0.5f * 1.41421356f, sA = 2 * std::sqrt (A) * alpha;
        float B0 = A * ((A + 1) + (A - 1) * c + sA), B1 = -2 * A * ((A - 1) + (A + 1) * c), B2 = A * ((A + 1) + (A - 1) * c - sA);
        float A0 = (A + 1) - (A - 1) * c + sA,      A1 = 2 * ((A - 1) - (A + 1) * c),       A2 = (A + 1) - (A - 1) * c - sA;
        if (invert) { std::swap (B0, A0); std::swap (B1, A1); std::swap (B2, A2); }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};

struct Ring
{
    std::vector<float> v; int mask = 0, w = 0;
    void init (int minSize) { int s = 1; while (s < minSize) s <<= 1; v.assign ((size_t) s, 0.0f); mask = s - 1; w = 0; }
    void reset() { std::fill (v.begin(), v.end(), 0.0f); w = 0; }
    inline void push (float x) { v[(size_t) w] = x; w = (w + 1) & mask; }
    inline float ago (int d) const { return v[(size_t) ((w - 1 - d) & mask)]; }   // d = 0 -> last pushed
};

struct RunningMax   // monotonic deque, O(1) amortised
{
    std::vector<float> v; std::vector<int64_t> id; int mask = 0; int64_t head = 0, tail = 0, n = 0; int win = 1;
    void init (int cap) { int s = 1; while (s < cap + 2) s <<= 1; v.assign ((size_t) s, 0); id.assign ((size_t) s, 0); mask = s - 1; reset(); }
    void reset() { head = tail = n = 0; }
    void setWindow (int w) { win = std::max (1, w); }
    inline float push (float x)
    {
        while (tail > head && v[(size_t) ((tail - 1) & mask)] <= x) --tail;
        v[(size_t) (tail & mask)] = x; id[(size_t) (tail & mask)] = n; ++tail;
        while (id[(size_t) (head & mask)] <= n - win) ++head;
        ++n;
        return v[(size_t) (head & mask)];
    }
};
} // namespace unpeu
