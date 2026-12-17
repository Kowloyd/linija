#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::StringArray divisionNames { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                            "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1/1" };
    const float divisionBeats[] = { 0.125f, 1.0f / 6.0f, 0.25f, 0.375f, 1.0f / 3.0f, 0.5f, 0.75f,
                                    2.0f / 3.0f, 1.0f, 1.5f, 4.0f / 3.0f, 2.0f, 3.0f, 4.0f };

    float shiftToHz (float s)
    {
        const float as = std::abs (s);
        if (as <= 0.02f) return 0.0f;
        return std::copysign (0.1f * std::pow (10000.0f, (as - 0.02f) / 0.98f), s);
    }

    enum Idx { pTime, pFeedback, pTone, pMix, pPitch, pDetune, pShift, pOffset, pRate, pDepth, pPhase, pLevel,
               pDirection, pShiftMode, pRouting, pPStereo, pWave, pTarget, pSync, pDivision, pMidiPitch, pBypass,
               pMidiThru, pCCOut, pLoCut, pHiCut, pStereoMode };

    // global settings that presets never touch (BYPASS, MIDI routing)
    bool isSettingParam (const juce::String& id) { return id == "bypass" || id == "midithru" || id == "ccout"; }

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

    const std::vector<Preset>& factory()
    {
        static const std::vector<Preset> p {
            { "01 Cista Linija",     { { "time", 420 }, { "feedback", 0.40f }, { "tone", 0.62f }, { "mix", 0.35f } } },
            { "02 Oktava Gore",      { { "time", 380 }, { "feedback", 0.55f }, { "pitch", 12 }, { "mix", 0.40f }, { "tone", 0.55f } } },
            { "03 Spirala Dolje",    { { "time", 300 }, { "feedback", 0.62f }, { "pitch", -5 }, { "mix", 0.42f }, { "tone", 0.45f } } },
            { "04 Barber Pole",      { { "time", 90 },  { "feedback", 0.85f }, { "shift", 0.22f }, { "mix", 0.50f }, { "tone", 0.7f }, { "locut", 150 } } },
            { "05 Ring Mod Lom",     { { "time", 250 }, { "feedback", 0.50f }, { "shift", 0.80f }, { "mix", 0.45f } } },
            { "06 Unazad",           { { "time", 800 }, { "feedback", 0.45f }, { "direction", 1 }, { "mix", 0.50f }, { "tone", 0.5f }, { "hicut", 9000 } } },
            { "07 Wow i Flutter",    { { "time", 330 }, { "feedback", 0.45f }, { "wave", 6 }, { "target", 0 }, { "rate", 1.6f }, { "depth", 0.18f }, { "tone", 0.35f }, { "mix", 0.4f } } },
            { "08 Random Arpeggio",  { { "sync", 1 }, { "division", 6 }, { "feedback", 0.6f }, { "wave", 5 }, { "target", 1 }, { "rate", 2.0f }, { "depth", 0.6f }, { "mix", 0.45f } } },
            { "09 Ping Pong Detune", { { "time", 360 }, { "routing", 1 }, { "detune", 12 }, { "pstereo", 1 }, { "feedback", 0.55f }, { "mix", 0.4f } } },
            { "10 Haos",             { { "time", 140 }, { "feedback", 1.08f }, { "shift", -0.45f }, { "pitch", 7 }, { "tone", 0.8f }, { "mix", 0.5f } } },
            { "11 Slapback",         { { "time", 95 },  { "feedback", 0.10f }, { "tone", 0.70f }, { "mix", 0.35f }, { "locut", 120 }, { "stereomode", 0 } } },
            { "12 Tape Eho",         { { "time", 520 }, { "feedback", 0.50f }, { "tone", 0.45f }, { "wave", 6 }, { "target", 0 }, { "rate", 0.7f }, { "depth", 0.08f }, { "mix", 0.38f }, { "locut", 180 }, { "hicut", 3500 } } },
            { "13 Kvinta Kaskada",   { { "time", 340 }, { "feedback", 0.62f }, { "pitch", 7 }, { "tone", 0.6f }, { "mix", 0.42f } } },
            { "14 Reverse Oktava",   { { "time", 700 }, { "feedback", 0.45f }, { "direction", 1 }, { "pitch", 12 }, { "mix", 0.45f } } },
            { "15 Sub Oktava",       { { "time", 400 }, { "feedback", 0.50f }, { "pitch", -12 }, { "shiftmode", 0 }, { "tone", 0.4f }, { "mix", 0.4f }, { "stereomode", 0 } } },
            { "16 Siroki Chorus",    { { "time", 25 },  { "feedback", 0.15f }, { "detune", 15 }, { "pstereo", 1 }, { "wave", 0 }, { "target", 0 }, { "rate", 0.5f }, { "depth", 0.25f }, { "offset", 12 }, { "mix", 0.5f } } },
            { "17 Tremolo Eho",      { { "time", 300 }, { "feedback", 0.40f }, { "wave", 4 }, { "target", 2 }, { "rate", 4.0f }, { "depth", 0.8f }, { "mix", 0.45f } } },
            { "18 Envelope Pitch",   { { "time", 280 }, { "feedback", 0.50f }, { "wave", 7 }, { "target", 1 }, { "depth", 0.25f }, { "mix", 0.4f } } },
            { "19 Serijski Prostor", { { "time", 600 }, { "routing", 2 }, { "feedback", 0.55f }, { "offset", 30 }, { "tone", 0.5f }, { "mix", 0.45f } } },
            { "20 Beskonacno",       { { "time", 1200 },{ "feedback", 1.00f }, { "shift", 0.10f }, { "tone", 0.55f }, { "mix", 0.5f }, { "locut", 180 }, { "hicut", 6000 } } },
        };
        return p;
    }
}

//==============================================================================
// A switch parameter that always reports a canonical 0 or 1 to the host. (juce::AudioParameterBool keeps the raw
// value it was given, e.g. 0.42, but saves only 0/1 in the state - hosts/pluginval then see a value that cannot be restored.)
struct SwitchParameter : juce::AudioParameterBool
{
    using juce::AudioParameterBool::AudioParameterBool;
    float getValue() const override { return get() ? 1.0f : 0.0f; }
};

juce::AudioProcessorValueTreeState::ParameterLayout LinijaProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto fl = [&] (const char* id, const char* name, NormalisableRange<float> r, float def,
                   std::function<String (float, int)> txt)
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                       AudioParameterFloatAttributes().withStringFromValueFunction (std::move (txt))));
    };
    auto ch = [&] (const char* id, const char* name, StringArray items, int def)
    { ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto bl = [&] (const char* id, const char* name, bool def)
    {
        ps.push_back (std::make_unique<SwitchParameter> (ParameterID { id, 1 }, name, def,
                       AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("ON") : String ("OFF"); })));
    };

    NormalisableRange<float> timeR (10.0f, 3200.0f, 0.1f); timeR.setSkewForCentre (400.0f);
    NormalisableRange<float> rateR (0.05f, 20.0f, 0.001f); rateR.setSkewForCentre (1.5f);

    fl ("time", "Time", timeR, 420.0f, [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String ((int) std::round (v)) + " ms"; });
    fl ("feedback", "Feedback", { 0.0f, 1.15f, 0.001f }, 0.40f, [] (float v, int) { return String ((int) std::round (v * 100.0f)) + "%"; });
    fl ("tone", "Tone", { 0.0f, 1.0f, 0.001f }, 0.60f, [] (float v, int) { return String ((int) std::round (v * 100.0f)); });
    fl ("mix", "Mix", { 0.0f, 1.0f, 0.001f }, 0.40f, [] (float v, int) { return String ((int) std::round (v * 100.0f)) + "%"; });
    ps.push_back (std::make_unique<AudioParameterInt> (ParameterID { "pitch", 1 }, "Pitch", -12, 12, 0,
                   AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + String (v) + " st"; })));
    fl ("detune", "Detune", { -50.0f, 50.0f, 0.1f }, 0.0f, [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " ct"; });
    fl ("shift", "Shift", { -1.0f, 1.0f, 0.001f }, 0.0f, [] (float v, int)
        {
            const float hz = shiftToHz (v);
            if (hz == 0.0f) return String ("OFF");
            return (hz > 0 ? "+" : "-") + (std::abs (hz) < 10.0f ? String (std::abs (hz), 2) : String ((int) std::round (std::abs (hz)))) + " Hz";
        });
    fl ("offset", "Stereo Offset", { -50.0f, 50.0f, 0.1f }, 0.0f, [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " ms"; });
    fl ("rate", "Mod Rate", rateR, 1.0f, [] (float v, int) { return String (v, v < 10.0f ? 2 : 1) + " Hz"; });
    fl ("depth", "Mod Depth", { 0.0f, 1.0f, 0.001f }, 0.0f, [] (float v, int) { return String ((int) std::round (v * 100.0f)) + "%"; });
    fl ("phase", "Mod Stereo Phase", { 0.0f, 180.0f, 1.0f }, 0.0f, [] (float v, int) { return String ((int) v) + " deg"; });
    fl ("level", "Output", { -24.0f, 6.0f, 0.1f }, 0.0f, [] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; });

    ch ("direction", "Direction", { "FWD", "REV" }, 0);
    ch ("shiftmode", "Shift Mode", { "ONCE", "CONT" }, 1);
    ch ("routing", "Routing", { "STEREO", "PING", "SERIES" }, 0);
    ch ("pstereo", "Pitch Stereo", { "SAME", "OPPOSITE", "HALF" }, 0);
    ch ("wave", "Mod Wave", { "SINE", "TRI", "SAW UP", "SAW DN", "SQUARE", "RANDOM", "SMOOTH", "ENV", "INV ENV" }, 0);
    ch ("target", "Mod Target", { "TIME", "PITCH", "LEVEL" }, 0);
    bl ("sync", "Tempo Sync", false);
    ch ("division", "Division", divisionNames, 8);
    bl ("midipitch", "MIDI Pitch", false);
    bl ("bypass", "Bypass", false);
    bl ("midithru", "MIDI Thru", true);
    bl ("ccout", "MIDI CC Out", true);

    NormalisableRange<float> loR (20.0f, 1000.0f, 0.1f); loR.setSkewForCentre (150.0f);
    NormalisableRange<float> hiR (1000.0f, 20000.0f, 1.0f); hiR.setSkewForCentre (5000.0f);
    auto hzText = [] (float v, bool offLow)
    {
        if (offLow ? v <= 20.5f : v >= 19900.0f) return String ("OFF");
        return v >= 1000.0f ? String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz" : String ((int) std::round (v)) + " Hz";
    };
    fl ("locut", "Lo Cut", loR, 20.0f,    [hzText] (float v, int) { return hzText (v, true); });
    fl ("hicut", "Hi Cut", hiR, 20000.0f, [hzText] (float v, int) { return hzText (v, false); });
    ch ("stereomode", "Mono / Stereo", { "MONO", "STEREO" }, 1);

    return { ps.begin(), ps.end() };
}

//==============================================================================
LinijaProcessor::LinijaProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LINIJA", createLayout())
{
    jassert (ids::all.size() == ids::numParams);
    for (int i = 0; i < ids::numParams; ++i)
    {
        raw[(size_t) i]    = apvts.getRawParameterValue (ids::all[i]);
        params[(size_t) i] = apvts.getParameter (ids::all[i]);
        jassert (raw[(size_t) i] != nullptr && params[(size_t) i] != nullptr);
    }
    midiScratch.ensureSize (8192);
    bypassParam = apvts.getParameter ("bypass");
    for (auto& c : ccMap)   c.store (-1);
    for (auto& p : pending) p.store (-1.0f);
    lastCCValue.fill (0);
    lastSentCC.fill (-1);
    presetName = factory()[0].name;
    rescanUserPresets();
    takeSnapshot();
    startTimerHz (50);
}

LinijaProcessor::~LinijaProcessor() { stopTimer(); }

bool LinijaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in  != juce::AudioChannelSet::mono() && in  != juce::AudioChannelSet::stereo()) return false;
    return in.size() <= out.size();
}

void LinijaProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.prepare (sampleRate);
    midiScratch.ensureSize (8192);
}

//==============================================================================
void LinijaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();

    // ---------------- MIDI IN
    const bool midiPitchOn = raw[pMidiPitch]->load() > 0.5f;
    const bool thru  = raw[pMidiThru]->load() > 0.5f;
    const bool ccOut = raw[pCCOut]->load() > 0.5f;
    auto& out = midiScratch;   // pre-allocated, cleared each block (no heap allocation in normal use)
    out.clear();
    if (! midi.isEmpty()) midiInActivity.fetch_add (1);

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (thru) out.addEvent (m, meta.samplePosition);

        if (m.isController())
        {
            const int cc = m.getControllerNumber(), val = m.getControllerValue();
            const int lt = learnTarget.load();
            if (lt >= 0)
            {
                for (auto& c : ccMap) if (c.load() == lt) c.store (-1);
                ccMap[(size_t) cc].store (lt);
                learnTarget.store (-1);
            }
            const int target = ccMap[(size_t) cc].load();
            if (target == kTapTarget)
            {
                if (val >= 64 && lastCCValue[(size_t) cc] < 64)
                {
                    const double ms = midiTap.tap ((sampleCounter + meta.samplePosition) / sr * 1000.0);
                    if (ms > 0) pendingTapMs.store ((float) ms);
                }
            }
            else if (target == kPresetTarget)
            {
                const int np = getNumFactoryPresets();
                pendingProgram.store (juce::jlimit (0, np - 1, juce::roundToInt ((float) val / 127.0f * (float) (np - 1))));
            }
            else if (target >= 0 && target < ids::numParams)
            {
                auto* prm = params[(size_t) target];
                float norm = (float) val / 127.0f;
                if (prm->isBoolean()) norm = val >= 64 ? 1.0f : 0.0f;
                pending[(size_t) target].store (norm);
                lastSentCC[(size_t) target] = val;   // don't echo it back out
                ccOutHold[(size_t) target] = juce::jmax (2, (int) (0.15 * sr / juce::jmax (1, n)));
            }
            lastCCValue[(size_t) cc] = val;
        }
        else if (m.isProgramChange())
        {
            pendingProgram.store (m.getProgramChangeNumber());
        }
        else if (m.isNoteOn() && midiPitchOn)
        {
            const int semi = juce::jlimit (-12, 12, m.getNoteNumber() - 60);
            midiPitchHold = (float) semi;
            midiPitchHoldSamples = (int) (sr * 0.5);
            pending[pPitch].store ((float) (semi + 12) / 24.0f);
        }
    }

    // ---------------- MIDI OUT: mapped parameters -> CC, preset -> Program Change
    if (ccOut)
    {
        for (int cc = 0; cc < 128; ++cc)
        {
            const int t = ccMap[(size_t) cc].load();
            if (t < 0 || t >= ids::numParams) continue;
            const int v = juce::jlimit (0, 127, juce::roundToInt (params[(size_t) t]->getValue() * 127.0f));
            if (ccOutHold[(size_t) t] > 0)   // value came in via CC: wait until the parameter has caught up, never echo
            {
                if (v == lastSentCC[(size_t) t]) ccOutHold[(size_t) t] = 0;
                else { if (--ccOutHold[(size_t) t] == 0) lastSentCC[(size_t) t] = v; continue; }
            }
            if (v != lastSentCC[(size_t) t])
            {
                if (lastSentCC[(size_t) t] >= 0) out.addEvent (juce::MidiMessage::controllerEvent (1, cc, v), 0);
                lastSentCC[(size_t) t] = v;
            }
        }
        const int prog = presetIndex.load();
        if (prog != lastSentProgram)
        {
            if (lastSentProgram >= 0 && prog < 128) out.addEvent (juce::MidiMessage::programChange (1, prog), 0);
            lastSentProgram = prog;
        }
    }
    if (! out.isEmpty()) midiOutActivity.fetch_add (1);
    midi.clear();                                   // keeps the host buffer's capacity
    if (! out.isEmpty()) midi.addEvents (out, 0, -1, 0);

    if (n == 0 || numOut == 0) return;

    // ---------------- parameters
    linija::Params p;
    p.timeMs     = raw[pTime]->load();
    p.feedback   = raw[pFeedback]->load();
    p.tone       = raw[pTone]->load();
    p.mix        = raw[pMix]->load();
    p.semis      = raw[pPitch]->load();
    p.cents      = raw[pDetune]->load();
    p.shift      = raw[pShift]->load();
    p.offsetMs   = raw[pOffset]->load();
    p.modRateHz  = raw[pRate]->load();
    p.modDepth   = raw[pDepth]->load();
    p.modPhase   = raw[pPhase]->load() / 180.0f;
    p.outGain    = juce::Decibels::decibelsToGain (raw[pLevel]->load());
    p.reverse    = raw[pDirection]->load() > 0.5f;
    p.continuous = raw[pShiftMode]->load() > 0.5f;
    p.routing    = (int) raw[pRouting]->load();
    p.pitchStereo= (int) raw[pPStereo]->load();
    p.wave       = (int) raw[pWave]->load();
    p.target     = (int) raw[pTarget]->load();
    p.bypass     = raw[pBypass]->load() > 0.5f;
    p.loCutHz    = raw[pLoCut]->load();
    p.hiCutHz    = raw[pHiCut]->load();
    p.mono       = raw[pStereoMode]->load() < 0.5f;

    if (midiPitchHoldSamples > 0)   // play pitch from keyboard without waiting for host param update
    {
        if (std::abs (p.semis - midiPitchHold) < 0.5f) midiPitchHoldSamples = 0;
        else { p.semis = midiPitchHold; midiPitchHoldSamples -= n; }
    }

    // ---------------- host tempo sync
    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jmax (20.0, *b);
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }

    float lfoSyncPhase = -1.0f;
    if (raw[pSync]->load() > 0.5f)
    {
        const int div = juce::jlimit (0, 13, (int) raw[pDivision]->load());
        p.timeMs = juce::jlimit (10.0f, 3200.0f, (float) (divisionBeats[div] * 60000.0 / bpm));
        const double cyclesPerBeat = std::pow (2.0, juce::jlimit (-4.0, 3.0, std::round (std::log2 (p.modRateHz * 60.0 / bpm))));
        p.modRateHz = (float) (cyclesPerBeat * bpm / 60.0);
        if (playing) { const double ph = ppq * cyclesPerBeat; lfoSyncPhase = (float) (ph - std::floor (ph)); }
    }

    effectiveTimeMs.store (p.timeMs);

    // ---------------- audio
    for (int c = numIn; c < numOut; ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);   // mono in -> stereo
    float* L = buffer.getWritePointer (0);
    if (numOut >= 2)
    {
        engine.process (L, buffer.getWritePointer (1), n, p, lfoSyncPhase);
    }
    else
    {
        float scratch[256];
        for (int start = 0; start < n; start += 256)
        {
            const int len = juce::jmin (256, n - start);
            std::copy (L + start, L + start + len, scratch);
            engine.process (L + start, scratch, len, p, start == 0 ? lfoSyncPhase : -1.0f);
            for (int i = 0; i < len; ++i) L[start + i] = 0.5f * (L[start + i] + scratch[i]);
        }
    }
    sampleCounter += n;
}

//==============================================================================
void LinijaProcessor::timerCallback()
{
    for (size_t i = 0; i < pending.size(); ++i)
    {
        const float v = pending[i].exchange (-1.0f);
        if (v >= 0.0f)
            if (auto* prm = apvts.getParameter (ids::all[(int) i]))
            {
                prm->beginChangeGesture(); prm->setValueNotifyingHost (v); prm->endChangeGesture();
            }
    }

    const int prog = pendingProgram.exchange (-1);
    if (prog >= 0 && prog < getAllPresetNames().size()) loadPreset (prog);

    const float tapMs = pendingTapMs.exchange (-1.0f);
    if (tapMs > 0.0f)
    {
        auto* t = apvts.getParameter ("time");
        auto* s = apvts.getParameter ("sync");
        s->beginChangeGesture(); s->setValueNotifyingHost (0.0f); s->endChangeGesture();
        t->beginChangeGesture(); t->setValueNotifyingHost (t->convertTo0to1 (juce::jlimit (10.0f, 3200.0f, tapMs))); t->endChangeGesture();
    }
}

void LinijaProcessor::tapFromGui()
{
    const double ms = guiTap.tap (juce::Time::getMillisecondCounterHiRes());
    if (ms > 0) pendingTapMs.store ((float) ms);
}

void LinijaProcessor::clearMapping (int target)
{
    for (auto& c : ccMap) if (c.load() == target) c.store (-1);
}

int LinijaProcessor::getCCFor (int target) const
{
    for (int i = 0; i < 128; ++i) if (ccMap[(size_t) i].load() == target) return i;
    return -1;
}

//==============================================================================
// Presets
int LinijaProcessor::getNumFactoryPresets() const { return (int) factory().size(); }

juce::File LinijaProcessor::getUserPresetFolder() const
{
    // LINIJA_PRESET_DIR lets the automated tests use a scratch folder instead of the user's real presets
    const auto overrideDir = juce::SystemStats::getEnvironmentVariable ("LINIJA_PRESET_DIR", {});
    if (overrideDir.isNotEmpty() && juce::File::isAbsolutePath (overrideDir)) return juce::File (overrideDir);
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
              .getChildFile ("fiftyONE3").getChildFile ("LINIJA Presets");
}

void LinijaProcessor::rescanUserPresets()
{
    userPresetFiles.clear();
    auto dir = getUserPresetFolder();
    if (dir.isDirectory())
    {
        userPresetFiles = dir.findChildFiles (juce::File::findFiles, false, "*.linija");
        std::sort (userPresetFiles.begin(), userPresetFiles.end(),
                   [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    }
    presetListVersion.fetch_add (1);
}

juce::StringArray LinijaProcessor::getAllPresetNames() const
{
    juce::StringArray names;
    for (auto& p : factory()) names.add (p.name);
    for (auto& f : userPresetFiles) names.add (f.getFileNameWithoutExtension());
    return names;
}

void LinijaProcessor::applyValues (const juce::ValueTree& paramsTree)
{
    // every engine parameter is set: missing entries fall back to their defaults, so a preset is always complete
    for (auto* rp : params)
    {
        if (isSettingParam (rp->getParameterID())) continue;
        float norm = rp->getDefaultValue();
        for (const auto& child : paramsTree)
            if (child.getProperty ("id").toString() == rp->getParameterID())
                norm = rp->convertTo0to1 ((float) child.getProperty ("value"));
        rp->beginChangeGesture(); rp->setValueNotifyingHost (norm); rp->endChangeGesture();
    }
}

void LinijaProcessor::takeSnapshot()
{
    for (size_t i = 0; i < params.size(); ++i) presetSnapshot[i] = params[i]->getValue();
}

bool LinijaProcessor::isPresetModified() const
{
    for (size_t i = 0; i < params.size(); ++i)
        if (! isSettingParam (params[i]->getParameterID()) && std::abs (params[i]->getValue() - presetSnapshot[i]) > 1.0e-4f)
            return true;
    return false;
}

void LinijaProcessor::loadPreset (int index)
{
    const int nf = getNumFactoryPresets();
    if (index < 0) return;
    if (index < nf)
    {
        juce::ValueTree t ("PRESET");
        for (auto& [id, v] : factory()[(size_t) index].values)
        {
            juce::ValueTree c ("PARAM"); c.setProperty ("id", id, nullptr); c.setProperty ("value", v, nullptr);
            t.appendChild (c, nullptr);
        }
        applyValues (t);
        setPresetName (factory()[(size_t) index].name);
    }
    else if (index - nf < userPresetFiles.size())
    {
        const auto file = userPresetFiles[index - nf];
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr || ! xml->hasTagName ("PRESET")) return;
        applyValues (juce::ValueTree::fromXml (*xml));
        setPresetName (file.getFileNameWithoutExtension());
    }
    else return;
    presetIndex.store (index);
    takeSnapshot();
}

static int indexOfUser (const juce::StringArray& names, int nf, const juce::String& name)
{
    for (int i = nf; i < names.size(); ++i) if (names[i] == name) return i;
    return -1;
}

bool LinijaProcessor::userPresetExists (const juce::String& rawName) const
{
    return getUserPresetFolder().getChildFile (juce::File::createLegalFileName (rawName.trim()) + ".linija").existsAsFile();
}

bool LinijaProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserPresetFolder();
    if (! dir.createDirectory()) return false;

    juce::ValueTree t ("PRESET");
    t.setProperty ("plugin", "_LINIJA_", nullptr);
    t.setProperty ("version", 1, nullptr);
    for (auto* rp : params)
        if (! isSettingParam (rp->getParameterID()))
        {
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", rp->getParameterID(), nullptr);
            c.setProperty ("value", rp->convertFrom0to1 (rp->getValue()), nullptr);
            t.appendChild (c, nullptr);
        }

    auto xml = t.createXml();
    if (xml == nullptr || ! xml->writeTo (dir.getChildFile (name + ".linija"))) return false;

    rescanUserPresets();
    const int idx = indexOfUser (getAllPresetNames(), getNumFactoryPresets(), name);
    presetIndex.store (idx);
    setPresetName (name);
    takeSnapshot();
    return idx >= 0;
}

bool LinijaProcessor::saveCurrentUserPreset()
{
    const int idx = presetIndex.load();
    if (! isUserPreset (idx)) return false;          // factory presets are protected
    return saveUserPreset (getPresetName());
}

bool LinijaProcessor::renameUserPreset (int index, const juce::String& rawName)
{
    const int u = index - getNumFactoryPresets();
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (u < 0 || u >= userPresetFiles.size() || name.isEmpty()) return false;
    const auto target = getUserPresetFolder().getChildFile (name + ".linija");
    if (target.existsAsFile() && target != userPresetFiles[u]) return false;   // never overwrite on rename
    if (! userPresetFiles[u].moveFileTo (target)) return false;
    rescanUserPresets();
    if (presetIndex.load() == index)
    {
        presetIndex.store (indexOfUser (getAllPresetNames(), getNumFactoryPresets(), name));
        setPresetName (name);
    }
    return true;
}

bool LinijaProcessor::deleteUserPreset (int index)
{
    const int u = index - getNumFactoryPresets();
    if (u < 0 || u >= userPresetFiles.size()) return false;
    const auto deletedName = userPresetFiles[u].getFileNameWithoutExtension();
    const bool ok = userPresetFiles[u].deleteFile();
    rescanUserPresets();
    if (ok && getPresetName() == deletedName) { presetIndex.store (-1); setPresetName (deletedName + " (deleted)"); }
    else if (ok) presetIndex.store (getAllPresetNames().indexOf (getPresetName()));
    return ok;
}

bool LinijaProcessor::importPresetFile (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("PRESET")) return false;
    auto dir = getUserPresetFolder();
    if (! dir.createDirectory()) return false;
    auto target = dir.getChildFile (file.getFileName());
    if (target != file)
    {
        target = target.getNonexistentSibling (false);
        if (! file.copyFileTo (target)) return false;
    }
    rescanUserPresets();
    const int idx = indexOfUser (getAllPresetNames(), getNumFactoryPresets(), target.getFileNameWithoutExtension());
    if (idx >= 0) loadPreset (idx);
    return idx >= 0;
}

int LinijaProcessor::getNumPrograms() { return getNumFactoryPresets(); }
int LinijaProcessor::getCurrentProgram() { return juce::jlimit (0, getNumFactoryPresets() - 1, presetIndex.load()); }
void LinijaProcessor::setCurrentProgram (int i) { if (juce::isPositiveAndBelow (i, getNumFactoryPresets())) loadPreset (i); }
const juce::String LinijaProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, getNumFactoryPresets()) ? juce::String (factory()[(size_t) i].name) : juce::String();
}

//==============================================================================
void LinijaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    auto map = juce::ValueTree ("MIDIMAP");
    for (int i = 0; i < 128; ++i)
        if (const int t = ccMap[(size_t) i].load(); t >= 0)
            map.setProperty ("cc" + juce::String (i), t, nullptr);
    state.removeChild (state.getChildWithName ("MIDIMAP"), nullptr);
    state.appendChild (map, nullptr);
    state.setProperty ("presetName", getPresetName(), nullptr);
    state.setProperty ("presetIsUser", isUserPreset (presetIndex.load()), nullptr);
    state.setProperty ("uiScale", uiScale.load(), nullptr);
    juce::StringArray snap; for (auto v : presetSnapshot) snap.add (juce::String (v, 6));
    state.setProperty ("presetSnapshot", snap.joinIntoString (","), nullptr);   // keeps the "modified" marker across sessions

    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void LinijaProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;

    for (auto& c : ccMap) c.store (-1);
    auto map = state.getChildWithName ("MIDIMAP");
    for (int i = 0; i < 128; ++i)
        if (map.hasProperty ("cc" + juce::String (i)))
        {
            const int t = (int) map.getProperty ("cc" + juce::String (i));
            if ((t >= 0 && t < ids::numParams) || t == kTapTarget || t == kPresetTarget) ccMap[(size_t) i].store (t);
        }
    uiScale.store (juce::jlimit (0.5f, 1.5f, (float) state.getProperty ("uiScale", 1.0f)));

    // the preset is identified by name (indices change when user presets are added/removed)
    const auto name = state.getProperty ("presetName", factory()[0].name).toString();
    const bool isUser = (bool) state.getProperty ("presetIsUser", false);
    const auto names = getAllPresetNames();
    const int nf = getNumFactoryPresets();
    int idx = isUser ? indexOfUser (names, nf, name) : names.indexOf (name);
    if (! isUser && idx >= nf) idx = -1;
    presetIndex.store (idx);
    setPresetName (name);

    state.removeChild (map, nullptr);
    const auto snapText = state.getProperty ("presetSnapshot").toString();
    state.removeProperty ("presetSnapshot", nullptr);
    apvts.replaceState (state);   // parameters exactly as saved in the session (also when they differ from the preset)

    // replaceState() skips a parameter whose *denormalised* value already matches (e.g. a bool sitting at 0.42 reads as
    // "off"), which leaves a non-canonical value behind. Set every parameter explicitly so the restore is exact.
    for (const auto& child : state)
        if (child.hasType ("PARAM"))
            if (auto* rp = apvts.getParameter (child.getProperty ("id").toString()))
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
    takeSnapshot();
    juce::StringArray snap; snap.addTokens (snapText, ",", {});
    if (snap.size() == ids::numParams)
        for (int i = 0; i < ids::numParams; ++i) presetSnapshot[(size_t) i] = snap[i].getFloatValue();
}

juce::AudioProcessorEditor* LinijaProcessor::createEditor() { return new LinijaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LinijaProcessor(); }
