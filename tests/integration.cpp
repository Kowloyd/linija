// LINIJA integration tests: the real LinijaProcessor + LinijaEditor (JUCE), headless.
// Build with -DLINIJA_BUILD_TESTS=ON, run: linija_integration_tests (env ONLY=1..9 runs selected sections).
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <atomic>
#include <new>
#include <cstdlib>

// ---------------------------------------------------------------- allocation counter
static std::atomic<bool> countAllocs { false };
static std::atomic<long> allocCount { 0 };
void* operator new (std::size_t n) { if (countAllocs) ++allocCount; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { if (countAllocs) ++allocCount; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using namespace juce;
static void setenv_portable (const char* k, const String& v)
{
   #if JUCE_WINDOWS
    _putenv_s (k, v.toRawUTF8());
   #else
    setenv (k, v.toRawUTF8(), 1);
   #endif
}
static int fails = 0, passes = 0;
static void check (bool ok, const String& name, const String& detail = {})
{
    printf ("%-6s %-62s %s\n", ok ? "PASS" : "FAIL", name.toRawUTF8(), detail.toRawUTF8());
    ok ? ++passes : ++fails;
}
static bool runSection (int n) { auto* o = std::getenv ("ONLY"); return o == nullptr || String (o).contains (String (n)); }
static void pump (int ms = 80) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
// waits (max 2 s) until the message thread has applied something - robust on slow CI machines
static bool waitFor (std::function<bool()> cond, int maxMs = 2000)
{
    for (int t = 0; t < maxMs; t += 20) { if (cond()) return true; pump (20); }
    return cond();
}

struct FakePlayHead : AudioPlayHead
{
    double bpm = 120, ppq = 0; bool playing = true;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); return p;
    }
};

static RangedAudioParameter* P (LinijaProcessor& p, const char* id) { return p.apvts.getParameter (id); }
static void setP (LinijaProcessor& p, const char* id, float v) { auto* r = P (p, id); r->setValueNotifyingHost (r->convertTo0to1 (v)); }

// renders a fixed test signal (noise burst + tone) and returns the stereo output
static AudioBuffer<float> render (LinijaProcessor& p, double sr, int block, double seconds, MidiBuffer* firstMidi = nullptr)
{
    const int N = (int) (sr * seconds);
    AudioBuffer<float> out (2, N);
    Random rng (7);
    for (int i = 0; i < N; ++i)
    {
        const float burst = i < (int) (sr * 0.15) ? (rng.nextFloat() - 0.5f) * 0.6f : 0.0f;
        const float tone  = 0.25f * std::sin (2.0f * MathConstants<float>::pi * 330.0f * (float) i / (float) sr) * (i < (int) (sr * 0.5) ? 1.0f : 0.0f);
        out.setSample (0, i, burst + tone);
        out.setSample (1, i, burst * 0.7f + tone);
    }
    AudioBuffer<float> blockBuf (2, block);
    for (int pos = 0; pos < N; pos += block)
    {
        const int n = jmin (block, N - pos);
        AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        MidiBuffer mb; if (pos == 0 && firstMidi != nullptr) mb = *firstMidi;
        p.processBlock (view, mb);
    }
    return out;
}

static double diffRms (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
{
    double s = 0; const int n = jmin (a.getNumSamples(), b.getNumSamples());
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { const double d = a.getSample (c, i) - b.getSample (c, i); s += d * d; }
    return std::sqrt (s / (2.0 * n));
}

static std::unique_ptr<LinijaProcessor> fresh (double sr = 48000, int block = 256)
{
    auto p = std::make_unique<LinijaProcessor>();
    p->setPlayConfigDetails (2, 2, sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

int main()
{
    ScopedJuceInitialiser_GUI init;
    // never touch the user's real presets: run in a scratch folder
    const auto presetDir = File::getSpecialLocation (File::tempDirectory).getChildFile ("linija_test_presets_" + String (Time::currentTimeMillis()));
    presetDir.deleteRecursively();
    setenv_portable ("LINIJA_PRESET_DIR", presetDir.getFullPathName());
    check (LinijaProcessor().getUserPresetFolder() == presetDir, "tests use a scratch preset folder", presetDir.getFullPathName());

    // ================================================================ 1. real-time safety
    if (runSection (1)) printf ("=== 1. Real-time safety of processBlock ===\n");
    if (runSection (1))
    {
        auto p = fresh();
        setP (*p, "pitch", 7); setP (*p, "shift", 0.4f); setP (*p, "depth", 0.4f); setP (*p, "locut", 150); setP (*p, "hicut", 6000); setP (*p, "sync", 1);
        p->startLearn (0);
        FakePlayHead ph; p->setPlayHead (&ph);
        AudioBuffer<float> buf (2, 256); buf.clear(); MidiBuffer warm; warm.addEvent (MidiMessage::controllerEvent (1, 20, 10), 0);
        p->processBlock (buf, warm); pump (60);
        long worst = 0;
        for (int b = 0; b < 2000; ++b)
        {
            MidiBuffer mb;   // host-owned buffer, filled before the callback
            mb.addEvent (MidiMessage::controllerEvent (1, 20, b % 128), 3);
            mb.addEvent (MidiMessage::noteOn (1, 60 + b % 12, 0.8f), 10);
            for (int i = 0; i < 256; ++i) buf.setSample (0, i, std::sin (0.01f * (float) (b * 256 + i))), buf.setSample (1, i, buf.getSample (0, i));
            ph.ppq += 256.0 / 48000.0 * 2.0; ph.bpm = b < 1000 ? 120 : 97;
            allocCount = 0; countAllocs = true;
            p->processBlock (buf, mb);
            countAllocs = false;
            worst = jmax (worst, allocCount.load());
            if (b % 100 == 0) pump (1);   // let the GUI-side timer apply MIDI values meanwhile
        }
        check (worst == 0, "no heap allocation in processBlock (2000 blocks, MIDI in+out, sync)", "max allocations per block: " + String (worst));
        p->setPlayHead (nullptr);
    }

    // ================================================================ 2. every parameter reaches the DSP
    if (runSection (2)) printf ("=== 2. Every engine parameter changes the audio ===\n");
    if (runSection (2))
    {
        struct Case { const char* id; float value; std::vector<std::pair<const char*, float>> base; };
        const std::vector<std::pair<const char*, float>> rich { { "feedback", 0.5f }, { "mix", 0.5f }, { "pitch", 5 }, { "time", 300 } };
        const std::vector<Case> cases {
            { "time", 700, {} }, { "feedback", 0.9f, {} }, { "tone", 0.1f, {} }, { "mix", 0.9f, {} },
            { "pitch", -7, {} }, { "detune", 25, {} }, { "shift", 0.5f, {} }, { "offset", 30, {} },
            { "rate", 6, { { "depth", 0.5f } } }, { "depth", 0.6f, {} }, { "phase", 180, { { "depth", 0.5f } } },
            { "level", -12, {} }, { "direction", 1, {} }, { "shiftmode", 0, {} }, { "routing", 1, {} },
            { "pstereo", 1, {} }, { "wave", 5, { { "depth", 0.5f } } }, { "target", 2, { { "depth", 0.5f } } },
            { "sync", 1, {} }, { "division", 2, { { "sync", 1 } } }, { "bypass", 1, {} },
            { "locut", 600, {} }, { "hicut", 1500, {} }, { "stereomode", 0, {} } };
        for (auto& c : cases)
        {
            auto a = fresh(), b = fresh();
            for (auto* p : { a.get(), b.get() }) { for (auto& [id, v] : rich) setP (*p, id, v); for (auto& [id, v] : c.base) setP (*p, id, v); }
            setP (*b, c.id, c.value);
            const auto ra = render (*a, 48000, 256, 1.5), rb = render (*b, 48000, 256, 1.5);
            const double d = diffRms (ra, rb);
            check (d > 1e-3, String ("parameter '") + c.id + "' affects the output", "rms difference " + String (d, 4));
        }
        // MIDI PITCH: note-on must change the pitch only when the switch is ON
        auto a = fresh(), b = fresh();
        for (auto* p : { a.get(), b.get() }) for (auto& [id, v] : rich) setP (*p, id, v);
        setP (*b, "midipitch", 1);
        MidiBuffer note; note.addEvent (MidiMessage::noteOn (1, 67, 0.9f), 0);
        const auto ra = render (*a, 48000, 256, 1.5, &note), rb = render (*b, 48000, 256, 1.5, &note);
        check (diffRms (ra, rb) > 1e-3, "parameter 'midipitch' + note-on changes the pitch", "rms difference " + String (diffRms (ra, rb), 4));
        waitFor ([&] { return std::abs (P (*b, "pitch")->convertFrom0to1 (P (*b, "pitch")->getValue()) - 7.0f) < 0.01f; });
        check (std::abs (P (*b, "pitch")->convertFrom0to1 (P (*b, "pitch")->getValue()) - 7.0f) < 0.01f, "note G4 (67) sets PITCH to +7 st (host-visible)");
    }

    // ================================================================ 3. dry path untouched by LO/HI CUT, mono/stereo
    if (runSection (3)) printf ("=== 3. Filters only on the delay signal / mono-stereo ===\n");
    if (runSection (3))
    {
        auto a = fresh(), b = fresh();
        for (auto* p : { a.get(), b.get() }) setP (*p, "mix", 0);
        setP (*b, "locut", 1000); setP (*b, "hicut", 1000);
        check (diffRms (render (*a, 48000, 256, 1.0), render (*b, 48000, 256, 1.0)) < 1e-7, "LO/HI CUT do not touch the dry signal (MIX 0%)");

        auto m = fresh(); setP (*m, "stereomode", 0); setP (*m, "offset", 25); setP (*m, "pstereo", 1); setP (*m, "pitch", 4);
        const auto r = render (*m, 48000, 256, 1.5);
        double lr = 0; for (int i = 4800; i < r.getNumSamples(); ++i) lr = jmax (lr, (double) std::abs (r.getSample (0, i) - r.getSample (1, i)));
        check (lr < 1e-6, "MONO mode: identical L/R output (stereo-only controls collapse)", "max |L-R| " + String (lr, 9));
    }

    // ================================================================ 4. channel layouts
    if (runSection (4)) printf ("=== 4. Bus layouts (mono / stereo DAW tracks) ===\n");
    if (runSection (4))
    {
        LinijaProcessor p;
        auto layout = [] (AudioChannelSet in, AudioChannelSet out) { AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); return l; };
        check (p.checkBusesLayoutSupported (layout (AudioChannelSet::stereo(), AudioChannelSet::stereo())), "stereo in -> stereo out supported");
        check (p.checkBusesLayoutSupported (layout (AudioChannelSet::mono(),   AudioChannelSet::stereo())), "mono in -> stereo out supported");
        check (p.checkBusesLayoutSupported (layout (AudioChannelSet::mono(),   AudioChannelSet::mono())),   "mono in -> mono out supported");
        check (! p.checkBusesLayoutSupported (layout (AudioChannelSet::stereo(), AudioChannelSet::mono())), "stereo in -> mono out rejected");

        for (auto [ins, outs] : { std::pair<int,int> { 1, 1 }, std::pair<int,int> { 1, 2 } })
        {
            LinijaProcessor q;
            q.setBusesLayout (layout (ins == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo(), outs == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo()));
            q.setPlayConfigDetails (ins, outs, 44100, 512); q.prepareToPlay (44100, 512);
            setP (q, "feedback", 0.6f); setP (q, "mix", 0.5f);
            AudioBuffer<float> buf (outs, 512); buf.clear(); bool finite = true; double energy = 0;
            for (int b = 0; b < 300; ++b)
            {
                for (int i = 0; i < 512; ++i) buf.setSample (0, i, b < 20 ? 0.3f * std::sin (0.05f * (float) i) : 0.0f);
                MidiBuffer mb; q.processBlock (buf, mb);
                for (int c = 0; c < outs; ++c) for (int i = 0; i < 512; ++i) { const float v = buf.getSample (c, i); finite &= std::isfinite (v); if (b > 40) energy += v * v; }
            }
            check (finite && energy > 1e-3, String (ins) + " in / " + String (outs) + " out: audio passes, echoes present, no NaN", "tail energy " + String (energy, 3));
        }
    }

    // ================================================================ 5. sample rates and buffer sizes through the processor
    if (runSection (5)) printf ("=== 5. Sample rates x buffer sizes (processor level) ===\n");
    if (runSection (5))
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        bool ok = true; String worst;
        for (int block : { 1, 32, 64, 333, 512, 1024, 4096 })
        {
            auto p = fresh (sr, block);
            setP (*p, "pitch", 7); setP (*p, "shift", 0.3f); setP (*p, "feedback", 0.8f); setP (*p, "locut", 100); setP (*p, "hicut", 9000);
            const auto r = render (*p, sr, block, 0.6);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < r.getNumSamples(); ++i) if (! std::isfinite (r.getSample (c, i)) || std::abs (r.getSample (c, i)) > 4.0f) { ok = false; worst = String (block); }
        }
        check (ok, String (sr / 1000.0, 1) + " kHz, buffers 1/32/64/333/512/1024/4096", ok ? "finite, bounded" : "problem at buffer " + worst);
    }

    // ================================================================ 6. tempo sync
    if (runSection (6)) printf ("=== 6. DAW tempo sync ===\n");
    if (runSection (6))
    {
        auto measure = [] (LinijaProcessor& p, FakePlayHead& ph)
        {
            p.setPlayHead (&ph);
            const int N = 168192;   // multiple of the 256-sample block
            AudioBuffer<float> buf (2, N); buf.clear(); buf.setSample (0, 0, 1.0f); buf.setSample (1, 0, 1.0f);
            for (int pos = 0; pos < N; pos += 256) { AudioBuffer<float> v (buf.getArrayOfWritePointers(), 2, pos, 256); MidiBuffer mb; p.processBlock (v, mb); }
            int pk = 1; for (int i = 1; i < N; ++i) if (std::abs (buf.getSample (0, i)) > std::abs (buf.getSample (0, pk))) pk = i;
            if (std::getenv ("SYNCDBG")) { printf ("   eff %.2f peak %d val %.4f | ", p.effectiveTimeMs.load(), pk, buf.getSample (0, pk));
                for (int i = 0; i < N; ++i) if (std::abs (buf.getSample (0, i)) > 0.05f) { printf ("first>0.05 at %d\n", i); break; }
                int cnt = 0; for (int i = 100000; i < N && cnt < 8; ++i) if (std::abs (buf.getSample (0, i)) > 0.05f) { printf ("   late %d %.3f fb=%.3f mix=%.3f tone=%.3f\n", i, buf.getSample (0, i), p.apvts.getRawParameterValue ("feedback")->load(), p.apvts.getRawParameterValue ("mix")->load(), p.apvts.getRawParameterValue ("tone")->load()); ++cnt; } }
            p.setPlayHead (nullptr);
            return pk / 48.0;
        };
        struct D { int index; const char* name; double beats; };
        for (auto d : { D { 13, "1/1", 4.0 }, D { 11, "1/2", 2.0 }, D { 8, "1/4", 1.0 }, D { 5, "1/8", 0.5 }, D { 6, "1/8D", 0.75 },
                        D { 4, "1/8T", 1.0 / 3.0 }, D { 2, "1/16", 0.25 }, D { 3, "1/16D", 0.375 }, D { 1, "1/16T", 1.0 / 6.0 } })
        {
            for (double bpm : { 120.0, 97.0 })
            {
                auto p = fresh(); setP (*p, "sync", 1); setP (*p, "division", (float) d.index); setP (*p, "mix", 1); setP (*p, "feedback", 0);
                FakePlayHead ph; ph.bpm = bpm;
                const double expect = jmin (3200.0, d.beats * 60000.0 / bpm), got = measure (*p, ph);
                check (std::abs (got - expect) < 0.1, String ("SYNC ") + d.name + " @ " + String (bpm, 0) + " BPM", String (got, 2) + " ms (expected " + String (expect, 2) + ")");
            }
        }
        // tempo change while playing + stop/start: no discontinuity, delay follows
        auto p = fresh(); setP (*p, "sync", 1); setP (*p, "division", 8); setP (*p, "mix", 0.5f); setP (*p, "feedback", 0.5f);
        FakePlayHead ph; p->setPlayHead (&ph);
        AudioBuffer<float> buf (2, 256); buf.clear(); double maxStep = 0; float last = 0; bool finite = true;
        for (int b = 0; b < 1500; ++b)
        {
            for (int i = 0; i < 256; ++i) { const float v = 0.3f * std::sin (2.0f * MathConstants<float>::pi * 220.0f * (float) (b * 256 + i) / 48000.0f); buf.setSample (0, i, v); buf.setSample (1, i, v); }
            ph.bpm = b < 500 ? 120 : (b < 1000 ? 140 : 140); ph.playing = ! (b >= 800 && b < 900);
            MidiBuffer mb; p->processBlock (buf, mb);
            for (int i = 0; i < 256; ++i) { const float v = buf.getSample (0, i); finite &= std::isfinite (v); maxStep = jmax (maxStep, (double) std::abs (v - last)); last = v; }
        }
        check (finite && maxStep < 0.2, "tempo change 120->140 BPM + transport stop/start: no clicks", "max sample step " + String (maxStep, 4) + " (signal step ~0.009, click would be >0.2)");
        check (std::abs (p->effectiveTimeMs.load() - 60000.0f / 140.0f) < 0.01f, "delay follows the new tempo (1/4 @ 140 BPM)", String (p->effectiveTimeMs.load(), 2) + " ms");
        setP (*p, "sync", 0); setP (*p, "time", 333);
        { MidiBuffer mb; p->processBlock (buf, mb); }
        check (std::abs (p->effectiveTimeMs.load() - 333.0f) < 0.01f, "SYNC OFF: manual TIME is used", String (p->effectiveTimeMs.load(), 2) + " ms");
        p->setPlayHead (nullptr);
    }

    // ================================================================ 7. MIDI learn / MIDI out / persistence
    if (runSection (7)) printf ("=== 7. MIDI learn, MIDI out, persistence ===\n");
    if (runSection (7))
    {
        auto p = fresh();
        AudioBuffer<float> buf (2, 256); buf.clear();
        auto send = [&] (MidiBuffer mb) { buf.clear(); p->processBlock (buf, mb); return mb; };
        auto cc = [] (int n, int v) { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, n, v), 0); return m; };
        const int locut = ids::all.indexOf ("locut"), stereo = ids::all.indexOf ("stereomode");

        p->startLearn (locut); send (cc (21, 127));
        waitFor ([&] { return P (*p, "locut")->getValue() > 0.99f; });
        check (p->getCCFor (locut) == 21, "learn: next CC (21) assigned to LO CUT");
        check (std::abs (P (*p, "locut")->getValue() - 1.0f) < 1e-4, "CC 21 = 127 moves LO CUT to max", P (*p, "locut")->getCurrentValueAsText());
        p->startLearn (locut); send (cc (22, 0));
        waitFor ([&] { return P (*p, "locut")->getValue() < 0.01f; });
        check (p->getCCFor (locut) == 22, "replace: LO CUT re-learned to CC 22 (CC 21 released)", "CC21 target " + String (p->getCCFor (locut) == 21 ? "still set" : "free"));
        p->startLearn (stereo); send (cc (23, 0));
        waitFor ([&] { return P (*p, "stereomode")->getValue() < 0.5f; });
        check (P (*p, "stereomode")->getValue() < 0.5f, "switch via CC: MONO/STEREO -> MONO with CC 23 = 0");
        p->startLearn (LinijaProcessor::kTapTarget); send (cc (64, 127));
        check (p->getCCFor (LinijaProcessor::kTapTarget) == 64, "TAP can be learned (CC 64)");

        // MIDI out: GUI change of a mapped parameter -> CC out, preset change -> Program Change out
        setP (*p, "locut", 500); auto out = send ({});
        bool sawCC = false; for (auto m : out) sawCC |= m.getMessage().isControllerOfType (22);
        check (sawCC, "MIDI OUT: changing LO CUT sends CC 22 (controller feedback)");
        p->loadPreset (3); out = send ({});
        bool sawPC = false; for (auto m : out) sawPC |= m.getMessage().isProgramChange() && m.getMessage().getProgramChangeNumber() == 3;
        check (sawPC, "MIDI OUT: preset change sends Program Change 3");
        MidiBuffer note; note.addEvent (MidiMessage::noteOn (1, 40, 0.5f), 5); out = send (note);
        check (out.getNumEvents() >= 1, "MIDI THRU: incoming note is passed to MIDI out");
        setP (*p, "midithru", 0); out = send (note);
        check (out.getNumEvents() == 0, "MIDI THRU OFF: nothing passed");

        MidiBuffer pc; pc.addEvent (MidiMessage::programChange (1, 9), 0); send (pc);
        waitFor ([&] { return p->getPresetIndex() == 9; });
        check (p->getPresetIndex() == 9 && p->getPresetName() == "10 Haos", "Program Change 9 in -> preset '10 Haos'", p->getPresetName());

        p->clearMapping (stereo);
        check (p->getCCFor (stereo) < 0, "remove assignment");

        // pluginval "Plugin state restoration": random normalised values (also between bool steps) must come back exactly
        {
            Random rng (99);
            auto params = p->getParameters();
            for (auto* prm : params) prm->setValueNotifyingHost (rng.nextFloat());
            std::vector<float> saved; for (auto* prm : params) saved.push_back (prm->getValue());
            MemoryBlock st; p->getStateInformation (st);
            for (auto* prm : params) prm->setValueNotifyingHost (rng.nextFloat());
            p->setStateInformation (st.getData(), (int) st.getSize());
            int wrong = 0; String which;
            for (size_t i = 0; i < (size_t) params.size(); ++i) if (std::abs (params[(int) i]->getValue() - saved[i]) > 0.1f) { ++wrong; which << params[(int) i]->getName (20) << " "; }
            check (wrong == 0, "state restore is exact for all parameters (pluginval check)", which);
        }

        MemoryBlock state; p->getStateInformation (state);
        auto q = fresh(); q->setStateInformation (state.getData(), (int) state.getSize());
        check (q->getCCFor (locut) == 22 && q->getCCFor (LinijaProcessor::kTapTarget) == 64, "MIDI map survives save/restore of the DAW session");
    }

    // ================================================================ 8. presets
    if (runSection (8)) printf ("=== 8. Presets ===\n");
    if (runSection (8))
    {
        auto p = fresh();
        bool allOk = true; String bad;
        for (int i = 0; i < p->getNumFactoryPresets(); ++i)
        {
            setP (*p, "locut", 777); setP (*p, "stereomode", 0); setP (*p, "sync", 1);   // dirty values that must be reset
            p->loadPreset (i);
            if (p->getPresetIndex() != i || p->isPresetModified()) { allOk = false; bad << i << " "; }
        }
        check (p->getNumFactoryPresets() == 20 && allOk, "20 factory presets load, state complete and clean", bad);
        p->loadPreset (11);   // 12 Tape Eho
        check (P (*p, "hicut")->getCurrentValueAsText() == "3.50 kHz" && P (*p, "locut")->getCurrentValueAsText() == "180 Hz" && P (*p, "sync")->getValue() < 0.5f,
               "preset recalls filters / sync state ('12 Tape Eho')", P (*p, "locut")->getCurrentValueAsText() + " / " + P (*p, "hicut")->getCurrentValueAsText());
        p->loadPreset (14);   // 15 Sub Oktava
        check (P (*p, "stereomode")->getValue() < 0.5f && P (*p, "shiftmode")->getValue() < 0.5f, "preset recalls MONO mode and SHIFT MODE ('15 Sub Oktava')");

        check (! p->saveCurrentUserPreset(), "factory preset is write-protected (Save refused)");
        setP (*p, "time", 777); setP (*p, "locut", 250); setP (*p, "stereomode", 0); setP (*p, "sync", 1); setP (*p, "division", 6);
        check (p->isPresetModified(), "modified marker after editing");
        check (p->saveUserPreset ("Moj Zvuk"), "Save As 'Moj Zvuk'");
        check (p->isUserPreset (p->getPresetIndex()) && ! p->isPresetModified(), "saved preset selected, marked USER, clean");
        setP (*p, "time", 500);
        check (p->saveCurrentUserPreset(), "Save (overwrite user preset)");
        check (p->renameUserPreset (p->getPresetIndex(), "Moj Zvuk 2") && p->getPresetName() == "Moj Zvuk 2", "Rename -> 'Moj Zvuk 2'");
        check (p->saveUserPreset ("Drugi"), "Save As second preset 'Drugi'");
        check (! p->renameUserPreset (p->getPresetIndex(), "Moj Zvuk 2"), "Rename refuses to overwrite an existing preset");

        // simulated DAW restart: new instance, presets from disk + session state
        MemoryBlock state; p->getStateInformation (state);
        auto q = fresh(); q->setStateInformation (state.getData(), (int) state.getSize());
        check (q->getAllPresetNames().size() == 22 && q->getPresetName() == "Drugi" && q->isUserPreset (q->getPresetIndex()), "after restart: 2 user presets found, session preset restored by name");
        const int idx = q->getAllPresetNames().indexOf ("Moj Zvuk 2");
        q->loadPreset (idx);
        check (std::abs (P (*q, "time")->convertFrom0to1 (P (*q, "time")->getValue()) - 500.0f) < 0.5f
               && std::abs (P (*q, "locut")->convertFrom0to1 (P (*q, "locut")->getValue()) - 250.0f) < 0.5f
               && P (*q, "stereomode")->getValue() < 0.5f && P (*q, "sync")->getValue() > 0.5f && P (*q, "division")->getCurrentValueAsText() == "1/8D",
               "user preset recalls TIME, LO CUT, MONO, SYNC, DIVISION after restart");

        const auto exported = File::getSpecialLocation (File::tempDirectory).getChildFile ("Shared Sound.linija");
        presetDir.getChildFile ("Drugi.linija").copyFileTo (exported);
        check (q->importPresetFile (exported) && q->getPresetName() == "Shared Sound", "Load preset file (import) copies + loads it");
        check (q->deleteUserPreset (q->getPresetIndex()) && q->getAllPresetNames().size() == 22, "Delete user preset");
        exported.deleteFile();
        const auto garbage = File::getSpecialLocation (File::tempDirectory).getChildFile ("bad.linija");
        garbage.replaceWithText ("not xml");
        check (! q->importPresetFile (garbage), "invalid preset file rejected");
        garbage.deleteFile();
    }

    // ================================================================ 9. GUI <-> parameters
    if (runSection (9)) printf ("=== 9. GUI controls <-> parameters ===\n");
    if (runSection (9))
    {
        auto p = fresh();
        std::unique_ptr<AudioProcessorEditor> edBase (p->createEditor());
        auto& ed = *static_cast<LinijaEditor*> (edBase.get());
        ed.setVisible (true);
        auto& v = ed.view;
        check (ed.getWidth() == 1100 && ed.getHeight() == 760, "default editor size 1100 x 760", String (ed.getWidth()) + " x " + String (ed.getHeight()));
        for (float z : { 0.5f, 0.75f, 1.25f, 1.5f })
        {
            ed.setZoom (z);
            check (ed.getWidth() == roundToInt (1100 * z) && ed.getHeight() == roundToInt (760 * z), "zoom " + String (roundToInt (z * 100)) + "% -> " + String (ed.getWidth()) + " x " + String (ed.getHeight()));
        }
        ed.setZoom (0.3f); check (ed.getWidth() == 550, "zoom clamped at 50%");
        ed.setZoom (2.0f); check (ed.getWidth() == 1650, "zoom clamped at 150%");
        ed.setZoom (1.0f);

        // every knob: real mouse drag -> parameter moves, no extra components/overlays appear
        auto src = Desktop::getInstance().getMainMouseSource();
        auto countComps = [] (Component& c) { std::function<int (Component&)> f = [&] (Component& x) { int n = 1; for (auto* ch : x.getChildren()) n += f (*ch); return n; }; return f (c); };
        const int compsBefore = countComps (ed), desktopBefore = Desktop::getInstance().getNumComponents();
        int moved = 0;
        for (auto* k : v.knobs)
        {
            auto* prm = p->apvts.getParameter (ids::all[k->target]);
            const float before = prm->getValue();
            auto& s = k->slider;
            const auto c = s.getLocalBounds().getCentre().toFloat();
            const auto t0 = Time::getCurrentTime();
            auto ev = [&] (Point<float> pos, bool dragged) { return MouseEvent (src, pos, ModifierKeys (ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, &s, &s, t0, c, t0, 1, dragged); };
            s.mouseDown (ev (c, false));
            for (int i = 1; i <= 10; ++i) s.mouseDrag (ev (c + Point<float> (0, (float) (before > 0.5f ? 8 * i : -8 * i)), true));
            s.mouseUp (ev (c + Point<float> (0, before > 0.5f ? 80.0f : -80.0f), true));
            pump (20);
            if (std::abs (prm->getValue() - before) > 0.01f) ++moved;
            else printf ("       knob %s did not move\n", ids::all[k->target].toRawUTF8());
        }
        check (moved == v.knobs.size(), "mouse drag moves every knob's parameter", String (moved) + " / " + String (v.knobs.size()));
        check (countComps (ed) == compsBefore && Desktop::getInstance().getNumComponents() == desktopBefore,
               "dragging knobs creates no popups / tooltips / overlay components", String (countComps (ed)) + " components, " + String (Desktop::getInstance().getNumComponents()) + " windows");

        // pixel test: dragging one knob only changes pixels inside that knob component
        ed.view.setTransform ({});
        auto* k = v.knobs[1];
        auto snapBefore = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
        {
            auto& s = k->slider; const auto c = s.getLocalBounds().getCentre().toFloat(); const auto t0 = Time::getCurrentTime();
            auto ev = [&] (Point<float> pos, bool dragged) { return MouseEvent (src, pos, ModifierKeys (ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, &s, &s, t0, c, t0, 1, dragged); };
            s.mouseDown (ev (c, false)); s.mouseDrag (ev (c + Point<float> (0, -40), true));
            auto snapDuring = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
            s.mouseUp (ev (c + Point<float> (0, -40), true));
            int outside = 0, inside = 0;
            const auto kb = k->getBounds();
            for (int y = 0; y < snapBefore.getHeight(); ++y)
                for (int x = 0; x < snapBefore.getWidth(); ++x)
                    if (snapBefore.getPixelAt (x, y) != snapDuring.getPixelAt (x, y)) (kb.contains (x, y) ? inside : outside)++;
            check (inside > 50 && outside == 0, "while dragging: pixels change only inside the knob (no text above knobs)", String (inside) + " px inside, " + String (outside) + " px outside");
        }
        ed.resized();

        // switches & selectors: real clicks
        int toggled = 0;
        for (auto* t : v.toggles)
        {
            auto* prm = p->apvts.getParameter (ids::all[t->target]); const float before = prm->getValue();
            const auto t0 = Time::getCurrentTime(); const auto c = t->getLocalBounds().getCentre().toFloat();
            t->mouseDown (MouseEvent (src, c, ModifierKeys (ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, t, t, t0, c, t0, 1, false));
            pump (20);
            if (std::abs (prm->getValue() - before) > 0.5f) ++toggled; else printf ("       switch %s did not toggle\n", ids::all[t->target].toRawUTF8());
        }
        check (toggled == v.toggles.size(), "click toggles every metal switch", String (toggled) + " / " + String (v.toggles.size()));
        int stepped = 0;
        for (auto* s : v.selectors)
        {
            auto* prm = p->apvts.getParameter (ids::all[s->target]); const float before = prm->getValue();
            const auto t0 = Time::getCurrentTime(); const auto c = Point<float> ((float) s->getWidth() * 0.5f, 72.0f);
            s->mouseDown (MouseEvent (src, c, ModifierKeys (ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, s, s, t0, c, t0, 1, false));
            s->mouseUp (MouseEvent (src, c, ModifierKeys(), 1.0f, 0, 0, 0, 0, s, s, t0, c, t0, 1, false));
            pump (20);
            if (prm->getValue() != before) ++stepped; else printf ("       selector %s did not step\n", ids::all[s->target].toRawUTF8());
        }
        check (stepped == v.selectors.size(), "click steps every selector", String (stepped) + " / " + String (v.selectors.size()));
        {
            auto* bp = p->apvts.getParameter ("bypass"); const float b0 = bp->getValue();
            v.bypass.onPress(); pump (20);
            check (bp->getValue() != b0, "BYPASS footswitch toggles bypass");
        }

        // automation / preset load -> GUI follows (host thread writes, GUI updates asynchronously)
        Thread::launch ([&] { setP (*p, "feedback", 1.0f); setP (*p, "locut", 400); });
        waitFor ([&] { return std::abs (v.knobs[1]->slider.getValue() - 1.0) < 0.002; });
        auto* fbKnob = v.knobs[1];
        check (std::abs (fbKnob->slider.getValue() - 1.0) < 0.002, "automation from another thread updates the FEEDBACK knob", String (fbKnob->slider.getValue(), 3));
        p->loadPreset (5);
        waitFor ([&] { auto* prm = p->apvts.getParameter ("time"); return std::abs (v.knobs[0]->slider.getValue() - prm->convertFrom0to1 (prm->getValue())) < 1e-3; });
        pump (100);
        bool guiMatches = true;
        for (auto* kk : v.knobs) { auto* prm = p->apvts.getParameter (ids::all[kk->target]); guiMatches &= std::abs (kk->slider.getValue() - prm->convertFrom0to1 (prm->getValue())) < 1e-3; }
        for (auto* t : v.toggles) guiMatches &= t->isOn() == (p->apvts.getParameter (ids::all[t->target])->getValue() > 0.5f);
        check (guiMatches, "after preset load every knob and switch shows the parameter value");

        // MIDI learn through the GUI: learn mode + click a knob + CC arrives
        ed.toggleLearnMode();
        auto* lc = v.knobs[4];   // LO CUT
        { const auto t0 = Time::getCurrentTime(); const auto c = lc->slider.getLocalBounds().getCentre().toFloat();
          const float before = p->apvts.getParameter ("locut")->getValue();
          lc->slider.mouseDown (MouseEvent (src, c, ModifierKeys (ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, &lc->slider, &lc->slider, t0, c, t0, 1, false));
          check (p->getLearnTarget() == ids::all.indexOf ("locut") && p->apvts.getParameter ("locut")->getValue() == before, "learn mode: click selects LO CUT without moving it"); }
        { AudioBuffer<float> buf (2, 128); buf.clear(); MidiBuffer mb; mb.addEvent (MidiMessage::controllerEvent (1, 74, 100), 0); p->processBlock (buf, mb); }
        waitFor ([&] { return lc->cc == "CC 74"; });
        check (p->getCCFor (ids::all.indexOf ("locut")) == 74 && lc->cc == "CC 74", "CC 74 assigned, knob shows 'CC 74'", lc->cc);
        ed.toggleLearnMode();
        check (! ed.isLearnMode(), "MIDI LEARN button toggles learn mode off");
        edBase.reset();
    }

    presetDir.deleteRecursively();
    printf ("\n%s: %d passed, %d failed\n", fails ? "RESULT FAIL" : "RESULT PASS", passes, fails);
    return fails ? 1 : 0;
}
