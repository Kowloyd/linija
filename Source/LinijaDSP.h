#pragma once
// _LINIJA_  -  DSP engine
// Stereo delay with pitch shifter + frequency/phase shifter inside the feedback loop,
// tone filter, LO CUT / HI CUT, reverse mode, routing (stereo / ping-pong / series),
// mono / stereo processing and modulation.
// All memory is allocated in prepare(); the audio callback never allocates.

#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace linija
{
constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

// Transparent below 0.8, smooth saturation up to 1.2 -> lets the loop self-oscillate musically
inline float loopSat (float x)
{
    const float ax = std::fabs (x);
    if (ax < 0.8f) return x;
    const float t = (ax - 0.8f) * 2.5f;               // /0.4
    const float t2 = t * t;
    const float th = t < 3.0f ? t * (27.0f + t2) / (27.0f + 9.0f * t2) : 1.0f;
    return std::copysign (0.8f + 0.4f * th, x);
}

struct OnePole   // parameter smoother
{
    float y = 0.0f, a = 0.0f;
    void setTime (float seconds, double sr) { a = std::exp (-1.0f / (float) (seconds * sr)); }
    void reset (float v) { y = v; }
    inline float next (float target) { y = target + a * (y - target); return y; }
};

//==============================================================================
struct Ring
{
    std::vector<float> d;
    int mask = 0, w = 0;

    void prepare (int minSize)
    {
        int n = 1; while (n < minSize) n <<= 1;
        d.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
    }
    void clear() { std::fill (d.begin(), d.end(), 0.0f); }
    inline void push (float x) { d[(size_t) w] = x; w = (w + 1) & mask; }

    // 4-point Hermite interpolated read; delay in samples, must be >= 3
    inline float tap (float delay) const
    {
        const int   di = (int) delay;
        const float t  = 1.0f - (delay - (float) di);
        const int   b  = w - di - 1;
        const float xm1 = d[(size_t) ((b - 1) & mask)];
        const float x0  = d[(size_t) ( b      & mask)];
        const float x1  = d[(size_t) ((b + 1) & mask)];
        const float x2  = d[(size_t) ((b + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
};

//==============================================================================
// Dual-grain pitch shifter (Hann crossfaded taps). Cheap and clean in a feedback loop.
struct PitchShifter
{
    Ring  r;
    float W = 2000.0f, phase = 0.0f;
    OnePole amt;

    void prepare (double sr)
    {
        W = (float) (0.050 * sr);
        r.prepare ((int) (W + 64));
        phase = 0.0f;
        amt.setTime (0.02f, sr); amt.reset (0.0f);
    }
    void clear() { r.clear(); }

    inline float process (float x, float ratio)
    {
        r.push (x);
        const bool active = std::fabs (ratio - 1.0f) > 1.0e-5f;
        const float a = amt.next (active ? 1.0f : 0.0f);
        if (a < 1.0e-4f) { phase = 0.0f; return x; }

        phase += (1.0f - ratio) / W;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;

        const float g1 = 0.5f - 0.5f * std::cos (kTwoPi * phase);
        const float y = r.tap (3.0f + phase * W) * g1 + r.tap (3.0f + p2 * W) * (1.0f - g1);
        return x + a * (y - x);
    }
};

//==============================================================================
// Frequency shifter: IIR Hilbert pair (Niemitalo) + quadrature oscillator.
// Small shifts = barber-pole phasing, large shifts = ring-mod / inharmonic repeats.
struct FreqShifter
{
    struct AP { float a = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        inline float process (float x) { const float y = a * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };

    AP A[4], B[4];
    float aDelay = 0.0f;   // the one-sample delay belongs to the A (in-phase) chain -> 90 deg +-0.7 deg, 20 Hz..20 kHz
    double c = 1.0, s = 0.0, rc = 1.0, rs = 0.0;
    double sr = 48000.0;
    OnePole amt;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        static const float ka[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static const float kb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        for (int i = 0; i < 4; ++i) { A[i] = {}; B[i] = {}; A[i].a = ka[i] * ka[i]; B[i].a = kb[i] * kb[i]; }
        aDelay = 0.0f; c = 1.0; s = 0.0;
        amt.setTime (0.02f, sr); amt.reset (0.0f);
        setFreq (0.0f);
    }
    void clear() { for (auto& f : A) { f.x1 = f.x2 = f.y1 = f.y2 = 0; } for (auto& f : B) { f.x1 = f.x2 = f.y1 = f.y2 = 0; } aDelay = 0; }

    float hz = 0.0f;
    void setFreq (float newHz)   // call once per block
    {
        hz = newHz;
        const double w = 2.0 * 3.141592653589793 * (double) newHz / sr;
        rc = std::cos (w); rs = std::sin (w);
        const double m = 1.0 / std::sqrt (c * c + s * s);   // renormalise oscillator
        c *= m; s *= m;
    }

    inline float process (float x)
    {
        const float a = amt.next (hz != 0.0f ? 1.0f : 0.0f);
        if (a < 1.0e-4f) return x;

        float re = x, im = x;
        for (auto& f : A) re = f.process (re);
        for (auto& f : B) im = f.process (im);
        const float red = aDelay; aDelay = re;

        const double nc = c * rc - s * rs;
        s = c * rs + s * rc; c = nc;
        const float y = red * (float) c + im * (float) s;
        return x + a * (y - x);
    }
};

//==============================================================================
// TPT state-variable low-pass (tone) with a little top-end "attack" lift at bright settings
struct Tone
{
    float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, lift = 0;
    void set (float fc, float liftAmt, double sr)
    {
        const float g = std::tan (kPi * clampf (fc, 20.0f, 0.45f * (float) sr) / (float) sr);
        const float k = 1.0f / 0.6f;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; lift = liftAmt;
    }
    void clear() { ic1 = ic2 = 0; }
    inline float process (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        return v2 + lift * (x - v2);
    }
};

// 2nd-order Butterworth (Q = 0.7071, no resonance peak), TDF-II. Used for LO CUT / HI CUT.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setLowPass (float fc, double sr)
    {
        const float w = kTwoPi * clampf (fc, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float cw = std::cos (w), al = std::sin (w) * 0.70710678f;
        const float n = 1.0f / (1.0f + al);
        b0 = (1.0f - cw) * 0.5f * n; b1 = (1.0f - cw) * n; b2 = b0;
        a1 = -2.0f * cw * n; a2 = (1.0f - al) * n;
    }
    void setHighPass (float fc, double sr)
    {
        const float w = kTwoPi * clampf (fc, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float cw = std::cos (w), al = std::sin (w) * 0.70710678f;
        const float n = 1.0f / (1.0f + al);
        b0 = (1.0f + cw) * 0.5f * n; b1 = -(1.0f + cw) * n; b2 = b0;
        a1 = -2.0f * cw * n; a2 = (1.0f - al) * n;
    }
    void clear() { z1 = z2 = 0; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// LO CUT + HI CUT pair with log-domain smoothing and coefficient update every 16 samples (no zipper noise)
struct CutFilters
{
    Biquad hp, lp;
    bool hpOn = false, lpOn = false;
    void clear() { hp.clear(); lp.clear(); }
    void set (float loHz, float hiHz, double sr)
    {
        hpOn = loHz > 20.5f;
        lpOn = hiHz < 19900.0f && hiHz < 0.45f * (float) sr;
        if (hpOn) hp.setHighPass (loHz, sr);
        if (lpOn) lp.setLowPass (hiHz, sr);
    }
    inline float process (float x)
    {
        if (hpOn) x = hp.process (x);
        if (lpOn) x = lp.process (x);
        return x;
    }
};

struct DCBlock
{
    float x1 = 0, y1 = 0, R = 0.999f;
    void prepare (double sr) { R = std::exp (-kTwoPi * 25.0f / (float) sr); x1 = y1 = 0; }
    inline float process (float x) { const float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
};

//==============================================================================
struct Params
{
    float timeMs = 400, feedback = 0.4f, tone = 0.6f, mix = 0.4f;
    float semis = 0, cents = 0, shift = 0, offsetMs = 0;
    float modRateHz = 1, modDepth = 0, modPhase = 0, outGain = 1;
    float loCutHz = 20.0f, hiCutHz = 20000.0f;   // 20 Hz / 20 kHz = off
    bool  reverse = false, continuous = true, bypass = false;
    bool  mono = false;    // true = mono processing (L = R), false = stereo
    int   routing = 0;     // 0 stereo, 1 ping-pong, 2 series
    int   pitchStereo = 0; // 0 same, 1 opposite, 2 half
    int   wave = 0;        // 0 sine 1 tri 2 saw up 3 saw down 4 square 5 random 6 smooth random 7 env 8 inv env
    int   target = 0;      // 0 time, 1 pitch, 2 level
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        maxDelay = (float) (3.25 * sr);
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = chans[c];
            ch.ring.prepare ((int) (maxDelay + 0.2 * sr));
            ch.pitch.prepare (sr);
            ch.fshift.prepare (sr);
            ch.toneA.clear(); ch.toneB.clear();
            ch.dc.prepare (sr);
            ch.time.setTime (0.12f, sr);
            ch.modSmooth.setTime (0.002f, sr); ch.modSmooth.reset (0);
            ch.revPhase = 0; ch.fb = 0;
            ch.rndPrev = ch.rndNext = 0; ch.lastPh = 0;
        }
        fbS.setTime (0.03f, sr); mixS.setTime (0.03f, sr); outS.setTime (0.03f, sr);
        bypS.setTime (0.015f, sr); dirS.setTime (0.03f, sr); monoS.setTime (0.02f, sr);
        loS.setTime (0.03f, sr); hiS.setTime (0.03f, sr);
        for (auto& ch : chans) { ch.cutA.clear(); ch.cutB.clear(); }
        lastLo = lastHi = -1.0f;
        firstBlock = true;
        envAtt = std::exp (-1.0f / (0.004f * (float) sr));
        envRel = std::exp (-1.0f / (0.180f * (float) sr));
    }

    void reset()
    {
        for (auto& ch : chans) { ch.ring.clear(); ch.pitch.clear(); ch.fshift.clear(); ch.toneA.clear(); ch.toneB.clear(); ch.cutA.clear(); ch.cutB.clear(); ch.fb = 0; }
    }

    // lfoPhaseSync >= 0 forces the LFO phase (host-tempo sync)
    void process (float* L, float* R, int n, const Params& p, float lfoPhaseSync)
    {
        if (firstBlock)
        {
            for (int c = 0; c < 2; ++c) chans[c].time.reset (timeSamples (p, c));
            fbS.reset (p.feedback); mixS.reset (p.mix); outS.reset (p.outGain);
            bypS.reset (p.bypass ? 1.0f : 0.0f); dirS.reset (p.reverse ? 1.0f : 0.0f);
            monoS.reset (p.mono ? 1.0f : 0.0f);
            loS.reset (std::log (p.loCutHz)); hiS.reset (std::log (p.hiCutHz));
            firstBlock = false;
        }

        // ---- per-block coefficients
        const float fc   = 500.0f * std::pow (36.0f, p.tone);           // 500 Hz .. 18 kHz
        const float lift = p.tone > 0.7f ? (p.tone - 0.7f) * 1.2f : 0.0f;
        for (auto& ch : chans) { ch.toneA.set (fc, lift, sr); ch.toneB.set (fc, lift, sr); }

        float hz = 0.0f;
        const float as = std::fabs (p.shift);
        if (as > 0.02f) hz = std::copysign (0.1f * std::pow (10000.0f, (as - 0.02f) / 0.98f), p.shift); // 0.1 .. 1000 Hz
        const int   pst = p.mono ? 0 : p.pitchStereo;               // mono: both channels identical
        const float hzR = pst == 1 ? -hz : (pst == 2 ? hz * 0.5f : hz);
        chans[0].fshift.setFreq (hz);
        chans[1].fshift.setFreq (hzR);

        const float baseSemi  = p.semis + p.cents * 0.01f;
        const float semiR     = pst == 1 ? -baseSemi : (pst == 2 ? baseSemi * 0.5f : baseSemi);
        const float modPhase  = p.mono ? 0.0f : p.modPhase;
        const int   routing   = p.mono ? 0 : p.routing;
        const float tgt[2]    = { timeSamples (p, 0), timeSamples (p, 1) };
        const float lfoInc    = p.modRateHz / (float) sr;
        if (lfoPhaseSync >= 0.0f) lfoPhase = lfoPhaseSync;
        const bool  usesLfo   = p.modDepth > 0.0005f;
        const float timeModSamples = 0.020f * (float) sr;
        const float pitchLatency   = pitchLatencySamples();
        const float loTarget = std::log (clampf (p.loCutHz, 20.0f, 20000.0f));
        const float hiTarget = std::log (clampf (p.hiCutHz, 20.0f, 20000.0f));

        for (int i = 0; i < n; ++i)
        {
            float mono = monoS.next (p.mono ? 1.0f : 0.0f);
            if (mono > 0.9999f) mono = 1.0f; else if (mono < 1.0e-4f) mono = 0.0f;   // settle exactly -> true mono
            const float inM = 0.5f * (L[i] + R[i]);
            const float inL = L[i] + mono * (inM - L[i]);      // mono: both inputs = (L+R)/2
            const float inR = R[i] + mono * (inM - R[i]);

            // LO CUT / HI CUT coefficients: smoothed, refreshed every 16 samples
            const float lo = loS.next (loTarget), hi = hiS.next (hiTarget);
            if ((i & 15) == 0 && (std::fabs (lo - lastLo) > 1.0e-5f || std::fabs (hi - lastHi) > 1.0e-5f))
            {
                lastLo = lo; lastHi = hi;
                const float loHz = std::exp (lo), hiHz = std::exp (hi);
                for (auto& ch : chans) { ch.cutA.set (loHz, hiHz, sr); ch.cutB.set (loHz, hiHz, sr); }
            }

            // envelope follower
            const float ax = std::fabs (inM);
            env = ax > env ? ax + envAtt * (env - ax) : ax + envRel * (env - ax);

            const float fb   = fbS.next (p.feedback);
            const float mix  = mixS.next (p.mix);
            const float og   = outS.next (p.outGain);
            const float byp  = bypS.next (p.bypass ? 1.0f : 0.0f);
            const float dir  = dirS.next (p.reverse ? 1.0f : 0.0f);
            const float gate = 1.0f - byp;

            lfoPhase += lfoInc; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

            float wet[2], fbOut[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& ch = chans[c];
                const float m = usesLfo ? ch.modSmooth.next (modValue (ch, c, p, modPhase)) * p.modDepth : 0.0f;

                float d = ch.time.next (tgt[c]);
                // continuous mode: the pitch shifter sits inside the loop and adds ~W/2 latency -> compensate
                if (p.continuous && ! p.reverse) d -= ch.pitch.amt.y * pitchLatency;
                if (p.target == 0) d += m * timeModSamples;

                // ---- read (forward / reverse with crossfade on switch)
                float y;
                if (dir < 0.001f)       y = ch.ring.tap (clampf (d, 3.0f, maxDelay));
                else if (dir > 0.999f)  y = readReverse (ch, d);
                else                    y = (1.0f - dir) * ch.ring.tap (clampf (d, 3.0f, maxDelay)) + dir * readReverse (ch, d);

                // ---- pitch + frequency shift + tone
                float semi = (c == 0 ? baseSemi : semiR);
                if (p.target == 1) semi += (p.wave == 5 ? std::round (m * 12.0f) : m * 12.0f);
                const float ratio = semi == 0.0f ? 1.0f : std::exp2 (semi * (1.0f / 12.0f));

                float s = ch.pitch.process (y, ratio);
                s = ch.fshift.process (s);
                const float processed = ch.cutA.process (ch.toneA.process (s));   // TONE -> LO CUT -> HI CUT (wet only)

                // continuous = shifter inside the loop, once = repeats shifted only once
                const float loopSrc = p.continuous ? processed : ch.cutB.process (ch.toneB.process (y));
                fbOut[c] = ch.dc.process (loopSrc * fb);

                float lvl = 1.0f;
                if (p.target == 2 && usesLfo)
                {
                    const float u = (p.wave >= 7) ? m / std::max (p.modDepth, 1.0e-4f) : 0.5f + 0.5f * m / std::max (p.modDepth, 1.0e-4f);
                    lvl = 1.0f - p.modDepth * (1.0f - clampf (u, 0.0f, 1.0f));
                }
                wet[c] = loopSat (processed * lvl);   // transparent below 0.8 FS, soft ceiling 1.2 (chaos settings)
            }

            // ---- routing / write
            float wL, wR;
            switch (routing)
            {
                case 1:  wL = inM * gate + fbOut[1]; wR = fbOut[0];                 break; // ping-pong
                case 2:  wL = inM * gate + fbOut[0]; wR = wet[0] + fbOut[1];        break; // series
                default: wL = inL * gate + fbOut[0]; wR = inR * gate + fbOut[1];   break; // stereo
            }
            chans[0].ring.push (loopSat (wL));
            chans[1].ring.push (loopSat (wR));

            // ---- output (mix law: 50% = full dry + full wet; bypass keeps trails)
            const float dryG = std::min (1.0f, 2.0f * (1.0f - mix)) * gate + byp;
            const float wetG = std::min (1.0f, 2.0f * mix);
            float oL = (inL * dryG + wet[0] * wetG) * og;
            float oR = (inR * dryG + wet[1] * wetG) * og;
            if (mono > 0.0f) { const float om = 0.5f * (oL + oR); oL += mono * (om - oL); oR += mono * (om - oR); }
            L[i] = oL;
            R[i] = oR;
        }
    }

    float getMaxDelayMs() const { return 3200.0f; }
    float pitchLatencySamples() const { return chans[0].pitch.W * 0.5f; }   // mean grain delay of the pitch shifter

private:
    struct Chan
    {
        Ring ring; PitchShifter pitch; FreqShifter fshift; Tone toneA, toneB; CutFilters cutA, cutB; DCBlock dc;
        OnePole time, modSmooth;
        float revPhase = 0, fb = 0;
        float rndPrev = 0, rndNext = 0, lastPh = 0;
    };

    float timeSamples (const Params& p, int c) const
    {
        float ms = p.timeMs + (c == 1 && ! p.mono ? p.offsetMs : 0.0f);
        if (p.routing == 1 && c == 1) ms = p.timeMs;  // ping-pong: equal times
        return clampf (ms * 0.001f * (float) sr, 3.0f, maxDelay - 0.05f * (float) sr);
    }

    // Reverse: two Hann-windowed grains reading backwards (max 1600 ms)
    inline float readReverse (Chan& ch, float d)
    {
        const float Ls = clampf (d, 64.0f, 0.5f * maxDelay - 8.0f);
        ch.revPhase += 1.0f / Ls; if (ch.revPhase >= 1.0f) ch.revPhase -= 1.0f;
        float p2 = ch.revPhase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        const float g1 = 0.5f - 0.5f * std::cos (kTwoPi * ch.revPhase);
        return ch.ring.tap (3.0f + 2.0f * ch.revPhase * Ls) * g1 + ch.ring.tap (3.0f + 2.0f * p2 * Ls) * (1.0f - g1);
    }

    inline float rnd() { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) * (2.0f / 16777216.0f) - 1.0f; }

    inline float modValue (Chan& ch, int c, const Params& p, float modPhase)
    {
        if (p.wave == 7) return clampf (env * 4.0f, 0.0f, 1.0f);
        if (p.wave == 8) return 1.0f - clampf (env * 4.0f, 0.0f, 1.0f);

        float ph = lfoPhase + (c == 1 ? modPhase * 0.5f : 0.0f);
        if (ph >= 1.0f) ph -= 1.0f;
        const bool wrapped = ph < ch.lastPh; ch.lastPh = ph;

        switch (p.wave)
        {
            case 0: return std::sin (kTwoPi * ph);
            case 1: return 4.0f * std::fabs (ph - 0.5f) - 1.0f;
            case 2: return 2.0f * ph - 1.0f;
            case 3: return 1.0f - 2.0f * ph;
            case 4: return ph < 0.5f ? 1.0f : -1.0f;
            case 5: if (wrapped) ch.rndNext = rnd(); return ch.rndNext;
            default:
                if (wrapped) { ch.rndPrev = ch.rndNext; ch.rndNext = rnd(); }
                { const float t = 0.5f - 0.5f * std::cos (kPi * ph); return ch.rndPrev + t * (ch.rndNext - ch.rndPrev); }
        }
    }

    double sr = 48000.0;
    float maxDelay = 1.0f;
    Chan chans[2];
    OnePole fbS, mixS, outS, bypS, dirS, monoS, loS, hiS;
    float lfoPhase = 0, env = 0, envAtt = 0, envRel = 0;
    float lastLo = -1.0f, lastHi = -1.0f;
    uint32_t seed = 22222u;
    bool firstBlock = true;
};
} // namespace linija
