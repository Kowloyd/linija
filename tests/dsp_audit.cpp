// LINIJA DSP audit - measures the real audio behaviour of linija::Engine (no JUCE needed)
#define _USE_MATH_DEFINES
#include "LinijaDSP.h"
#include <cstdio>
#include <chrono>
#include <random>
#ifndef M_PI
 #define M_PI 3.14159265358979323846
#endif
#if defined (__SSE__) || defined (_M_X64) || defined (__x86_64__)
 #include <xmmintrin.h>
 static void enableFlushToZero() { _mm_setcsr (_mm_getcsr() | 0x8040); }   // FTZ + DAZ, like juce::ScopedNoDenormals
#elif defined (__aarch64__) && ! defined (_MSC_VER)
 static void enableFlushToZero() { uint64_t r; asm volatile ("mrs %0, fpcr" : "=r" (r)); asm volatile ("msr fpcr, %0" :: "r" (r | (1ull << 24))); }
#else
 static void enableFlushToZero() {}
#endif
using namespace linija;

static int fails = 0;
static void check (bool ok, const char* name, const char* fmt, double a, double b = 0)
{
    printf ("%-6s %-46s ", ok ? "PASS" : "FAIL", name);
    printf (fmt, a, b); printf ("\n");
    if (! ok) ++fails;
}

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, const Params& p, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
        e.process (&L[i], &R[i], (int) std::min<size_t> ((size_t) block, L.size() - i), p, -1.0f);
}

// frequency by interpolated zero crossings over the second half of the signal
static double freqOf (const std::vector<float>& y, double sr)
{
    double first = -1, last = -1; int n = 0;
    for (size_t i = y.size() / 2 + 1; i < y.size(); ++i)
        if (y[i - 1] < 0 && y[i] >= 0)
        {
            const double t = (double) (i - 1) + y[i - 1] / (double) (y[i - 1] - y[i]);
            if (first < 0) { first = t; }
            last = t; ++n;
        }
    return n > 1 ? (n - 1) * sr / (last - first) : 0;
}

static double goertzelDb (const std::vector<float>& y, double f, double sr, size_t from)
{
    const double w = 2 * M_PI * f / sr, c = 2 * std::cos (w);
    double s1 = 0, s2 = 0; size_t N = y.size() - from;
    for (size_t i = from; i < y.size(); ++i) { const double s0 = y[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    const double mag = std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) * 2.0 / (double) N;
    return 20 * std::log10 (mag + 1e-12);
}

int main()
{
    enableFlushToZero();
    const double rates[] = { 44100, 48000, 88200, 96000, 192000 };

    printf ("=== 1. Delay time accuracy (impulse, wet only) ===\n");
    for (double sr : rates)
    {
        double worst = 0;
        for (float ms : { 10.0f, 100.0f, 500.0f, 1000.0f, 3200.0f })
        {
            Engine e; e.prepare (sr);
            Params p; p.timeMs = ms; p.feedback = 0; p.mix = 1; p.tone = 1;
            const size_t N = (size_t) (sr * (ms / 1000.0 + 0.2));
            std::vector<float> L (N, 0.f), R (N, 0.f); L[0] = R[0] = 1.0f;
            run (e, L, R, p);
            size_t pk = 0; for (size_t i = 0; i < N; ++i) if (std::fabs (L[i]) > std::fabs (L[pk])) pk = i;
            worst = std::max (worst, std::fabs ((double) pk - ms * sr / 1000.0));
        }
        char nm[64]; snprintf (nm, 64, "delay accuracy @ %.1f kHz (10ms..3.2s)", sr / 1000);
        check (worst <= 3, nm, "max error %.0f samples", worst);
    }

    printf ("=== 2. Repeat spacing with pitch shifter in loop (CONT) ===\n");
    for (float semi : { 7.0f, -12.0f })
    {
        const double sr = 48000; Engine e; e.prepare (sr);
        Params p; p.timeMs = 400; p.feedback = 0.7f; p.mix = 1; p.tone = 1; p.semis = semi;
        const size_t N = (size_t) (sr * 1.5);
        std::vector<float> L (N, 0.f), R (N, 0.f);
        for (int i = 0; i < 480; ++i) L[(size_t) i] = R[(size_t) i] = std::sin (2 * M_PI * 1000 * i / sr) * std::sin (M_PI * i / 480.0);
        run (e, L, R, p);
        // energy centroid of repeat 1 and 2
        auto centroid = [&] (double a, double b) { double s = 0, w = 0; for (size_t i = (size_t) (a * sr); i < (size_t) (b * sr); ++i) { s += i * (double) L[i] * L[i]; w += (double) L[i] * L[i]; } return s / w / sr * 1000; };
        const double c1 = centroid (0.2, 0.6), c2 = centroid (0.6, 1.0);
        char nm[64]; snprintf (nm, 64, "repeat spacing, pitch %+.0f st (target 400 ms)", semi);
        check (std::fabs ((c2 - c1) - 400) < 8, nm, "spacing %.1f ms", c2 - c1);
    }

    printf ("=== 3. Dry / wet balance ===\n");
    {
        const double sr = 48000; Engine e; e.prepare (sr);
        Params p; p.mix = 0; p.loCutHz = 1000; p.hiCutHz = 1000;   // filters must NOT touch the dry path
        std::vector<float> L (48000), R (48000); std::mt19937 rng (1); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
        for (auto& x : L) x = u (rng);
        R = L; auto in = L;
        run (e, L, R, p);
        double err = 0; for (size_t i = 0; i < L.size(); ++i) err = std::max (err, (double) std::fabs (L[i] - in[i]));
        check (err < 1e-6, "MIX 0% = bit-transparent dry (filters set extreme)", "max deviation %.2e", err);

        Engine e2; e2.prepare (sr); Params q; q.mix = 1; q.feedback = 0; q.timeMs = 500;
        std::vector<float> A (24000, 0.f), B (24000, 0.f); for (int i = 0; i < 1000; ++i) A[(size_t) i] = B[(size_t) i] = 0.5f;
        run (e2, A, B, q);
        double early = 0; for (int i = 0; i < 20000; ++i) early = std::max (early, (double) std::fabs (A[(size_t) i]));
        check (early < 1e-6, "MIX 100% = no dry signal", "dry leak %.2e", early);
    }

    printf ("=== 4. Feedback stability (115%%, pitch + shift, 30 s) ===\n");
    for (double sr : { 44100.0, 192000.0 })
    {
        Engine e; e.prepare (sr);
        Params p; p.timeMs = 150; p.feedback = 1.15f; p.semis = 7; p.shift = -0.5f; p.tone = 1; p.mix = 1;
        const size_t N = (size_t) (sr * 30);
        std::vector<float> L (N, 0.f), R (N, 0.f);
        for (size_t i = 0; i < (size_t) (sr * 0.2); ++i) L[i] = R[i] = 0.8f * std::sin (2 * M_PI * 220 * i / sr);
        run (e, L, R, p);
        float pk = 0; bool bad = false;
        for (size_t i = 0; i < N; ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) bad = true; pk = std::max (pk, std::max (std::fabs (L[i]), std::fabs (R[i]))); }
        char nm[64]; snprintf (nm, 64, "self-oscillation bounded @ %.1f kHz", sr / 1000);
        check (! bad && pk <= 1.21f, nm, "wet peak %.3f (soft ceiling 1.2), NaN=%.0f", pk, bad);
    }

    printf ("=== 5. Pitch shifter accuracy (440 Hz) ===\n");
    for (double sr : { 44100.0, 96000.0 })
    {
        double worstCents = 0;
        for (int st = -12; st <= 12; ++st)
        {
            PitchShifter ps; ps.prepare (sr);
            const size_t N = (size_t) (sr * 2); std::vector<float> y (N);
            const float r = std::exp2 (st / 12.0f);
            for (size_t i = 0; i < N; ++i) y[i] = ps.process ((float) std::sin (2 * M_PI * 440 * i / sr), r);
            const double f = freqOf (y, sr), expect = 440 * std::pow (2.0, st / 12.0);
            worstCents = std::max (worstCents, std::fabs (1200 * std::log2 (f / expect)));
        }
        char nm[64]; snprintf (nm, 64, "pitch -12..+12 st @ %.1f kHz", sr / 1000);
        check (worstCents < 5, nm, "worst error %.2f cents", worstCents);
    }

    printf ("=== 6. Frequency shifter accuracy + sideband rejection (1 kHz) ===\n");
    for (float hz : { -500.0f, -100.0f, -5.0f, 5.0f, 100.0f, 500.0f, 1000.0f })
    {
        const double sr = 48000; FreqShifter fs; fs.prepare (sr); fs.setFreq (hz);
        const size_t N = (size_t) sr * 2; std::vector<float> y (N);
        for (size_t i = 0; i < N; ++i) y[i] = fs.process ((float) std::sin (2 * M_PI * 1000 * i / sr));
        const double want = 1000 + hz, image = 1000 - hz;
        const double rej = goertzelDb (y, want, sr, N / 2) - goertzelDb (y, image, sr, N / 2);
        const double f = freqOf (y, sr);
        char nm[64]; snprintf (nm, 64, "shift %+6.0f Hz -> %.0f Hz", hz, want);
        check (std::fabs (f - want) < 1.0 && rej > 30, nm, "measured %.1f Hz, image rejection %.1f dB", f, rej);
    }

    printf ("=== 7. LO CUT / HI CUT response (wet path) ===\n");
    {
        const double sr = 48000;
        auto gainAt = [&] (float f, float lo, float hi)
        {
            Engine e; e.prepare (sr); Params p; p.mix = 1; p.feedback = 0; p.timeMs = 10; p.tone = 1; p.loCutHz = lo; p.hiCutHz = hi;
            const size_t N = (size_t) sr; std::vector<float> L (N), R (N);
            for (size_t i = 0; i < N; ++i) L[i] = R[i] = 0.5f * std::sin (2 * M_PI * f * i / sr);
            run (e, L, R, p);
            return goertzelDb (L, f, sr, N / 2) - 20 * std::log10 (0.5);
        };
        const double ref = gainAt (1000, 20, 20000);
        const double lo200 = gainAt (200, 200, 20000) - gainAt (200, 20, 20000), lo50 = gainAt (50, 200, 20000) - gainAt (50, 20, 20000);
        const double hi4k = gainAt (4000, 20, 4000) - gainAt (4000, 20, 20000), hi16k = gainAt (16000, 20, 4000) - gainAt (16000, 20, 20000);
        check (std::fabs (ref) < 1.0, "filters OFF: flat at 1 kHz", "%.2f dB", ref);
        check (std::fabs (lo200 + 3.01) < 0.3, "LO CUT 200 Hz: -3 dB at cutoff", "%.2f dB", lo200);
        check (lo50 < -22, "LO CUT 200 Hz: 12 dB/oct below (50 Hz)", "%.1f dB", lo50);
        check (std::fabs (hi4k + 3.01) < 0.3, "HI CUT 4 kHz: -3 dB at cutoff (no resonance)", "%.2f dB", hi4k);
        check (hi16k < -22, "HI CUT 4 kHz: 12 dB/oct above (16 kHz)", "%.1f dB", hi16k);
    }

    printf ("=== 8. Zipper noise while sweeping LO/HI CUT ===\n");
    {
        const double sr = 48000; Engine e; e.prepare (sr); Params p; p.mix = 1; p.feedback = 0; p.timeMs = 10; p.tone = 1;
        const int B = 64; const size_t N = (size_t) sr * 2; std::vector<float> L (N), R (N);
        for (size_t i = 0; i < N; ++i) L[i] = R[i] = 0.5f * std::sin (2 * M_PI * 300 * i / sr);
        double hfMax = 0;
        for (size_t i = 0; i < N; i += B)
        {
            const double t = (double) i / N;                    // jump the knobs every block (worst case automation)
            p.loCutHz = (i / B) % 2 ? 20.0f : 250.0f; p.hiCutHz = (float) (2000 + 15000 * t);
            e.process (&L[i], &R[i], B, p, -1);
        }
        for (size_t i = 4800 + 2; i < N; ++i) hfMax = std::max (hfMax, (double) std::fabs (L[i] - 2 * L[i - 1] + L[i - 2]));
        // a clean 300 Hz sine at 0.5 has a 2nd difference of ~0.0019; clicks show up as values >> 0.01
        check (hfMax < 0.01, "no clicks when cutoffs jump every 64 samples", "max 2nd difference %.4f", hfMax);
    }

    printf ("=== 9. Mono / stereo ===\n");
    {
        const double sr = 48000; Engine e; e.prepare (sr);
        Params p; p.mix = 0.5f; p.feedback = 0.5f; p.offsetMs = 20; p.pitchStereo = 1; p.semis = 5; p.routing = 1; p.modPhase = 1; p.modDepth = 0.3f;
        const size_t N = (size_t) sr * 4; std::vector<float> L (N), R (N);
        std::mt19937 rng (2); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
        for (size_t i = 0; i < N; ++i) { L[i] = u (rng); R[i] = u (rng); }
        auto L0 = L, R0 = R;
        // stereo for 1 s, mono for 2 s, stereo for 1 s
        const int B = 256; double maxStep = 0, monoDiff = 0, stereoDiff = 0;
        for (size_t i = 0; i < N; i += B)
        {
            p.mono = (i >= (size_t) sr && i < (size_t) sr * 3);
            e.process (&L[i], &R[i], B, p, -1);
        }
        for (size_t i = (size_t) (sr * 1.5); i < (size_t) (sr * 3); ++i) monoDiff = std::max (monoDiff, (double) std::fabs (L[i] - R[i]));
        for (size_t i = (size_t) (sr * 0.5); i < (size_t) sr; ++i) stereoDiff = std::max (stereoDiff, (double) std::fabs (L[i] - R[i]));
        for (size_t i = 1; i < N; ++i) maxStep = std::max (maxStep, (double) std::fabs (L[i] - L[i - 1]));
        check (monoDiff < 1e-6, "MONO: L and R identical", "max |L-R| %.2e", monoDiff);
        check (stereoDiff > 0.05, "STEREO: L and R independent", "max |L-R| %.3f", stereoDiff);
        check (maxStep < 1.3, "mono<->stereo switching: no jumps beyond signal range", "max sample step %.3f", maxStep);
    }

    printf ("=== 10. CPU / stability at all sample rates and buffer sizes ===\n");
    for (double sr : rates)
        for (int B : { 16, 64, 256, 1024, 4096 })
        {
            Engine e; e.prepare (sr);
            Params p; p.semis = 7; p.cents = 10; p.shift = 0.4f; p.modDepth = 0.3f; p.wave = 6; p.loCutHz = 120; p.hiCutHz = 8000; p.feedback = 0.7f; p.mix = 0.5f;
            const size_t N = (size_t) (sr * 5);
            std::vector<float> L (N), R (N); std::mt19937 rng (3); std::uniform_real_distribution<float> u (-0.4f, 0.4f);
            for (size_t i = 0; i < N; ++i) { L[i] = (i % (size_t) sr) < (size_t) (sr / 4) ? u (rng) : 0.0f; R[i] = L[i]; }
            const auto t0 = std::chrono::steady_clock::now();
            run (e, L, R, p, B);
            const double cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5.0;
            bool bad = false; for (size_t i = 0; i < N; ++i) if (! std::isfinite (L[i])) bad = true;
            char nm[64]; snprintf (nm, 64, "%6.1f kHz  buffer %4d (all stages active)", sr / 1000, B);
            check (! bad && cpu < 25, nm, "%.2f%% of one core", cpu);
        }

    printf ("=== 11. Long session (10 min @ 48 kHz, modulation + feedback) ===\n");
    {
        const double sr = 48000; Engine e; e.prepare (sr);
        Params p; p.semis = 12; p.shift = 0.2f; p.modDepth = 0.4f; p.wave = 5; p.target = 1; p.feedback = 0.8f; p.mix = 0.5f;
        std::vector<float> L (256), R (256); double firstMin = 0, lastMin = 0; float pk = 0; bool bad = false;
        const int blocksPerMin = (int) (sr * 60 / 256);
        for (int m = 0; m < 10; ++m)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocksPerMin; ++b)
            {
                for (int i = 0; i < 256; ++i) L[(size_t) i] = R[(size_t) i] = (b % 400 < 20) ? 0.5f * std::sin (0.05f * (float) i) : 0.0f;   // bursts + long silences (denormal risk)
                e.process (L.data(), R.data(), 256, p, -1);
                for (int i = 0; i < 256; ++i) { if (! std::isfinite (L[(size_t) i])) bad = true; pk = std::max (pk, std::fabs (L[(size_t) i])); }
            }
            const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            if (m == 0) { firstMin = dt; }
            lastMin = dt;
        }
        check (! bad && pk < 2, "10 min run: finite and bounded", "peak %.2f", pk);
        check (lastMin < firstMin * 1.5 + 0.05, "no CPU growth over time (denormals/leaks)", "first min %.3fs, last min %.3fs", firstMin, lastMin);
    }

    printf ("\n%s: %d failure(s)\n", fails ? "RESULT FAIL" : "RESULT PASS", fails);
    return fails ? 1 : 0;
}
