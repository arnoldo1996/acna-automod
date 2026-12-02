#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include "Core/ParamIDs.h"

namespace acna::automod
{

//==============================================================================
namespace
{
    juce::String laneParam (const char* pattern, int lane)
    {
        return param::laneId (pattern, juce::jlimit (0, kNumLanes - 1, lane));
    }

    juce::String slotParam (const char* pattern, int slot)
    {
        return param::slotId (pattern, juce::jlimit (0, kNumSlots - 1, slot));
    }

    struct LcgRandom
    {
        explicit LcgRandom (juce::uint32 seed) : state (seed | 1u) {}

        juce::uint32 next() noexcept
        {
            state = state * 1664525u + 1013904223u;
            return state;
        }

        float nextFloat() noexcept { return (float) ((next() >> 8) & 0x00ffffffu) / 16777216.0f; }
        int   nextInt (int maxExclusive) noexcept { return maxExclusive <= 0 ? 0 : (int) (next() % (juce::uint32) maxExclusive); }

        juce::uint32 state;
    };
}

//==============================================================================
AutomodProcessor::AutomodProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout()),
      presets (*this)
{
    ph.build (apvts);
    shared.reset();

    for (int l = 0; l < kNumLanes; ++l)
    {
        lastGen[(size_t) l] = (int) *ph.lane[(size_t) l].gen();
        lastSeed[(size_t) l] = (int) *ph.lane[(size_t) l].seed();
    }

    host.onLatencyChanged = [this] (int samples) { setLatencySamples (samples); };

    refreshAllLuts();
    loadFactoryMotion (0);
}

AutomodProcessor::~AutomodProcessor()
{
    cancelPendingUpdate();
}

//==============================================================================
bool AutomodProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    const auto& in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()
        && in != juce::AudioChannelSet::disabled())
        return false;

    return true;
}

void AutomodProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = juce::jmax (8000.0, sampleRate);

    chainBuffer.setSize (2, juce::jmax (samplesPerBlock, 2048), false, true, false);
    chainBuffer.clear();

    for (auto& m : slotMidi)
    {
        m.clear();
        m.ensureSize (8192);
    }

    laneEngine.prepare (sr);
    host.prepare (sr, samplesPerBlock);

    std::array<GenType, kNumLanes> types {};
    std::array<int, kNumLanes> seeds {};

    for (int l = 0; l < kNumLanes; ++l)
    {
        types[(size_t) l] = (GenType) juce::jlimit (0, kNumGenerators - 1,
                                                    (int) *ph.lane[(size_t) l].gen());
        seeds[(size_t) l] = (int) *ph.lane[(size_t) l].seed();
        lastGen[(size_t) l] = (int) types[(size_t) l];
        lastSeed[(size_t) l] = seeds[(size_t) l];
    }

    bank.renderAll (types, seeds);
    shared.reset();
    setLatencySamples (host.getChainLatencySamples());
}

void AutomodProcessor::releaseResources()
{
    host.release();
}

//==============================================================================
void AutomodProcessor::updateTriggers() noexcept
{
    auto rising = [] (std::atomic<float>* p, bool& previous) noexcept
    {
        const bool now = p != nullptr && p->load() > 0.5f;
        const bool was = previous;
        previous = now;
        return now && ! was;
    };

    bool any = false;

    if (rising (ph.g[gTrigGenerate],  prevGenerate))  { pendingAction.store ((int) PendingAction::Generate);  any = true; }
    if (rising (ph.g[gTrigRandomise], prevRandomise)) { pendingAction.store ((int) PendingAction::Randomise); any = true; }
    if (rising (ph.g[gTrigMutate],    prevMutate))    { pendingAction.store ((int) PendingAction::Mutate);    any = true; }
    if (rising (ph.g[gTrigPrism],     prevPrism))     { pendingAction.store ((int) PendingAction::Prism);     any = true; }
    if (rising (ph.g[gTrigRoute],     prevRoute))     { pendingAction.store ((int) PendingAction::Route);     any = true; }

    if (any)
        triggerAsyncUpdate();
}

//==============================================================================
void AutomodProcessor::fillSnapshots (LaneSnapshot* snaps) noexcept
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        auto& s = snaps[(size_t) l];
        auto& L = ph.lane[(size_t) l];

        s.enabled     = L.enabled()->load() > 0.5f;
        s.type        = (GenType) juce::jlimit (0, kNumGenerators - 1, (int) L.gen()->load());
        s.seed        = (int) L.seed()->load();
        s.division    = juce::jlimit (0, numDivisions() - 1, (int) L.rate()->load());
        s.phaseOffset = juce::jlimit (0.0f, 1.0f, L.phase()->load());
        s.polarity    = (Polarity) juce::jlimit (0, 2, (int) L.polarity()->load());
        s.smoothMs    = juce::jlimit (0.0f, 250.0f, L.smooth()->load());
        s.destSlot    = juce::jlimit (0, kNumSlots - 1, (int) L.destSlot()->load());
        s.destParam   = (int) L.destParam()->load();
        s.lut         = bank.lut (l);
    }
}

//==============================================================================
void AutomodProcessor::applyModulation (const LaneSnapshot* snaps) noexcept
{
    struct Accum
    {
        int   slot = -1;
        int   param = -1;
        float base = 0.5f;
        float delta = 0.0f;
    };

    std::array<Accum, kNumLanes> accs {};
    int numAcc = 0;

    const float amount = juce::jlimit (0.0f, 1.0f, ph.g[gAmount]->load() / 100.0f);
    const auto& values = laneEngine.output().value;

    for (int l = 0; l < kNumLanes; ++l)
    {
        const auto& s = snaps[(size_t) l];

        if (! s.enabled || s.destParam < 0 || s.destParam >= kMaxParams)
            continue;

        auto* slot = host.slotForAudio (s.destSlot);
        if (slot == nullptr || slot->instance == nullptr || slot->paramCount <= 0)
            continue;

        if (s.destParam >= slot->paramCount)
            continue;

        if (ph.slot[(size_t) s.destSlot].p[spEnabled] == nullptr
            || ph.slot[(size_t) s.destSlot].p[spEnabled]->load() <= 0.5f)
            continue;

        const float depth = juce::jlimit (-1.0f, 1.0f, ph.lane[(size_t) l].depth()->load() / 100.0f);
        if (std::abs (depth) < 0.0001f)
            continue;

        const float raw = values[(size_t) l];
        float shaped = raw;

        switch (s.polarity)
        {
            case Polarity::Invert:  shaped = -raw; break;
            case Polarity::Bipolar: shaped = 2.0f * raw - 1.0f; break;
            case Polarity::Unipolar:
            default:                shaped = raw; break;
        }

        const float base  = juce::jlimit (0.0f, 1.0f, ph.lane[(size_t) l].base()->load());
        const float delta = depth * amount * shaped;

        int found = -1;
        for (int k = 0; k < numAcc; ++k)
            if (accs[(size_t) k].slot == s.destSlot && accs[(size_t) k].param == s.destParam)
            {
                found = k;
                break;
            }

        if (found < 0 && numAcc < (int) accs.size())
        {
            found = numAcc++;
            accs[(size_t) found] = { s.destSlot, s.destParam, base, 0.0f };
        }

        if (found >= 0)
            accs[(size_t) found].delta += delta;
    }

    for (int k = 0; k < numAcc; ++k)
    {
        auto& a = accs[(size_t) k];
        auto* slot = host.slotForAudio (a.slot);
        if (slot == nullptr || slot->instance == nullptr
            || a.param < 0 || a.param >= (int) slot->lastApplied.size())
            continue;

        const auto& params = slot->instance->getParameters();
        if (a.param >= params.size())
            continue;

        auto* parameter = params[a.param];
        if (parameter == nullptr)
            continue;

        const float target = juce::jlimit (0.0f, 1.0f, a.base + a.delta);
        auto& last  = slot->lastApplied[(size_t) a.param];
        auto& valid = slot->lastValid[(size_t) a.param];

        if (valid == 0 || std::abs (target - last) > 1.0e-4f)
        {
            parameter->setValue (target);
            last = target;
            valid = 1;
        }
    }
}

//==============================================================================
void AutomodProcessor::processChain (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, int numSamples)
{
    const int bufferChannels = buffer.getNumChannels();

    for (int s = 0; s < kNumSlots; ++s)
    {
        auto* slot = host.slotForAudio (s);
        if (slot == nullptr || slot->instance == nullptr)
            continue;

        if (ph.slot[(size_t) s].p[spEnabled] == nullptr
            || ph.slot[(size_t) s].p[spEnabled]->load() <= 0.5f)
            continue;

        auto& instance = *slot->instance;

        const int inChannels  = instance.getTotalNumInputChannels();
        const int outChannels = instance.getTotalNumOutputChannels();

        if (outChannels <= 0)
            continue;

        const int chansIn  = juce::jlimit (1, 2, inChannels);
        const int chansOut = juce::jlimit (1, 2, outChannels);
        const int procCh   = juce::jmax (chansIn, chansOut);

        auto& midiForSlot = slotMidi[(size_t) s];
        midiForSlot.clear();
        if (instance.acceptsMidi())
            midiForSlot.addEvents (midi, 0, numSamples, 0);

        if (inChannels <= 0)
        {
            // Instrument: render into a silent scratch and add the result.
            for (int ch = 0; ch < 2; ++ch)
                chainBuffer.clear (ch, 0, numSamples);
        }
        else
        {
            for (int ch = 0; ch < procCh; ++ch)
            {
                if (ch < bufferChannels)
                    chainBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);
                else
                    chainBuffer.clear (ch, 0, numSamples);
            }
        }

        juce::AudioBuffer<float> sub (chainBuffer.getArrayOfWritePointers(), procCh, numSamples);
        instance.processBlock (sub, midiForSlot);

        if (inChannels <= 0)
        {
            for (int ch = 0; ch < bufferChannels && ch < chansOut; ++ch)
                buffer.addFrom (ch, 0, chainBuffer, ch, 0, numSamples);
        }
        else if (outChannels == 1)
        {
            buffer.copyFrom (0, 0, chainBuffer, 0, 0, numSamples);

            if (bufferChannels > 1)
                buffer.copyFrom (1, 0, chainBuffer, 0, 0, numSamples);
        }
        else
        {
            buffer.copyFrom (0, 0, chainBuffer, 0, 0, numSamples);

            if (bufferChannels > 1)
                buffer.copyFrom (1, 0, chainBuffer, 1, 0, numSamples);
        }

        const float gain = dbToGain (ph.slot[(size_t) s].p[spGain] != nullptr
                                         ? ph.slot[(size_t) s].p[spGain]->load()
                                         : 0.0f);

        if (std::abs (gain - 1.0f) > 1.0e-5f)
            for (int ch = 0; ch < bufferChannels; ++ch)
                buffer.applyGain (ch, 0, numSamples, gain);
    }
}

//==============================================================================
void AutomodProcessor::sanitiseBuffer (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);

        for (int i = 0; i < numSamples; ++i)
        {
            const float v = data[i];

            if (! std::isfinite (v))
                data[i] = 0.0f;
            else if (std::abs (v) < kAcnaDenormalGuard)
                data[i] = 0.0f;
        }
    }
}

//==============================================================================
void AutomodProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOut     = getTotalNumOutputChannels();

    for (int ch = buffer.getNumChannels(); ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples <= 0 || numOut <= 0)
        return;

    updateTriggers();

    // ---- transport --------------------------------------------------------
    double bpm = ph.g[gBpm] != nullptr ? (double) ph.g[gBpm]->load() : 120.0;
    double ppq = 0.0;
    bool playing = false;
    bool valid = false;

    if (auto* phd = getPlayHead())
    {
        if (auto pos = phd->getPosition())
        {
            if (pos->getBpm().hasValue())
                bpm = *pos->getBpm();

            if (pos->getPpqPosition().hasValue())
            {
                ppq = *pos->getPpqPosition();
                valid = true;
            }

            playing = pos->getIsPlaying();
        }
    }

    if (ph.g[gTempoSync] != nullptr && ph.g[gTempoSync]->load() <= 0.5f)
        valid = false;

    bpm = juce::jlimit (20.0, 300.0, bpm);

    const bool bypassed = ph.g[gBypass] != nullptr && ph.g[gBypass]->load() > 0.5f;

    // ---- lane curves ------------------------------------------------------
    // Tell the LUT bank which buffer this block will read before touching any
    // curve. The triple buffer then guarantees the message thread never writes
    // the buffer the audio thread is using.
    bank.acknowledge();

    LaneSnapshot snaps[kNumLanes];
    fillSnapshots (snaps);

    laneEngine.renderBlock (snaps, kNumLanes, ppq, valid, playing, bpm, numSamples,
                            ph.g[gRate]->load(), ph.g[gSmooth]->load());

    publishLaneValues();

    // Host automation can change the generator or seed without the editor.
    for (int l = 0; l < kNumLanes; ++l)
    {
        const int g  = (int) *ph.lane[(size_t) l].gen();
        const int sd = (int) *ph.lane[(size_t) l].seed();

        if (g != lastGen[(size_t) l] || sd != lastSeed[(size_t) l])
        {
            lastGen[(size_t) l] = g;
            lastSeed[(size_t) l] = sd;
            lutDirtyMask.fetch_or (1u << l);
        }
    }

    if (lutDirtyMask.load() != 0u)
        triggerAsyncUpdate();

    // ---- chain ------------------------------------------------------------
    if (! bypassed)
    {
        const float inGain = dbToGain (ph.g[gInput]->load());
        if (std::abs (inGain - 1.0f) > 1.0e-5f)
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.applyGain (ch, 0, numSamples, inGain);

        if (host.tryLock())
        {
            applyModulation (snaps);
            processChain (buffer, midi, numSamples);
            host.unlock();
        }

        const float outGain = dbToGain (ph.g[gOutput]->load());
        if (std::abs (outGain - 1.0f) > 1.0e-5f)
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.applyGain (ch, 0, numSamples, outGain);
    }

    sanitiseBuffer (buffer, numSamples);

    // ---- meters -----------------------------------------------------------
    const float peakL = buffer.getNumChannels() > 0 ? buffer.getMagnitude (0, 0, numSamples) : 0.0f;
    const float peakR = buffer.getNumChannels() > 1 ? buffer.getMagnitude (1, 0, numSamples) : peakL;

    shared.peakL.store (juce::jmax (peakL, shared.peakL.load() * 0.86f));
    shared.peakR.store (juce::jmax (peakR, shared.peakR.load() * 0.86f));
}

//==============================================================================
void AutomodProcessor::publishLaneValues()
{
    const auto& out = laneEngine.output();

    for (int l = 0; l < kNumLanes; ++l)
    {
        shared.laneValue[(size_t) l].store (out.value[(size_t) l]);
        shared.lanePhase[(size_t) l].store (out.phase[(size_t) l]);
    }
}

//==============================================================================
void AutomodProcessor::handleAsyncUpdate()
{
    const auto action = (PendingAction) pendingAction.exchange ((int) PendingAction::None);

    switch (action)
    {
        case PendingAction::Generate:  applyGenerator ((int) *ph.g[gGenPreset]); break;
        case PendingAction::Randomise: randomiseAll (false); break;
        case PendingAction::Mutate:    mutate(); break;
        case PendingAction::Prism:     prism(); break;
        case PendingAction::Route:     scatterRoutes(); break;
        case PendingAction::None:
        default: break;
    }

    regenerateDirtyLuts();
}

void AutomodProcessor::regenerateDirtyLuts()
{
    const auto mask = lutDirtyMask.exchange (0u);

    for (int l = 0; l < kNumLanes; ++l)
        if ((mask & (1u << l)) != 0u)
            bank.renderNow (l, (GenType) juce::jlimit (0, kNumGenerators - 1, (int) *ph.lane[(size_t) l].gen()),
                            (int) *ph.lane[(size_t) l].seed());
}

//==============================================================================
void AutomodProcessor::refreshLaneLut (int lane)
{
    if (lane < 0 || lane >= kNumLanes)
        return;

    const auto type = (GenType) juce::jlimit (0, kNumGenerators - 1, (int) *ph.lane[(size_t) lane].gen());
    const int seed = (int) *ph.lane[(size_t) lane].seed();

    bank.renderNow (lane, type, seed);
}

void AutomodProcessor::refreshAllLuts()
{
    for (int l = 0; l < kNumLanes; ++l)
        refreshLaneLut (l);
}

//==============================================================================
void AutomodProcessor::applyGenerator (int genIndex)
{
    genIndex = juce::jlimit (0, kNumGenerators - 1, genIndex);

    const int baseSeed = juce::jlimit (0, 9999, (int) *ph.g[gSeed]);
    LcgRandom rng ((juce::uint32) (baseSeed * 7919u + 17u));

    const int divisions[] = { 4, 4, 5, 5, 6, 6, 7, 7 };

    for (int l = 0; l < kNumLanes; ++l)
    {
        setPlainValue (laneParam (param::lEnabled, l), 1.0f);
        setPlainValue (laneParam (param::lGen, l), (float) genIndex);
        setPlainValue (laneParam (param::lRate, l), (float) divisions[l]);

        const float depth = 28.0f + rng.nextFloat() * 46.0f;
        setPlainValue (laneParam (param::lDepth, l), depth);
        setPlainValue (laneParam (param::lPhase, l), (genIndex == 2) ? 0.0f : rng.nextFloat());
        setPlainValue (laneParam (param::lPolarity, l),
                       (float) (genIndex == 2 ? (l & 1) : 0));
        setPlainValue (laneParam (param::lSmooth, l), 8.0f + rng.nextFloat() * 30.0f);

        const int seed = (genIndex == 2)
                             ? baseSeed + l / 2
                             : baseSeed + l * 137 + rng.nextInt (500);
        setPlainValue (laneParam (param::lSeed, l), (float) juce::jlimit (0, 9999, seed));
    }

    refreshAllLuts();
    currentFactory = -1;
}

void AutomodProcessor::randomiseAll (bool doScatterRoutes)
{
    const int newSeed = ((int) *ph.g[gSeed] + 1) % 10000;
    setPlainValue (param::gSeed, (float) newSeed);

    LcgRandom rng ((juce::uint32) (newSeed * 2654435761u + 97u));

    for (int l = 0; l < kNumLanes; ++l)
    {
        const int gen = rng.nextInt (kNumGenerators);

        setPlainValue (laneParam (param::lEnabled, l), 1.0f);
        setPlainValue (laneParam (param::lGen, l), (float) gen);

        int div = rng.nextInt (numDivisions());
        if (div > 9) div = 2 + rng.nextInt (8);
        setPlainValue (laneParam (param::lRate, l), (float) div);

        const float mag = 18.0f + rng.nextFloat() * 72.0f;
        const bool negative = rng.nextFloat() < 0.22f;
        setPlainValue (laneParam (param::lDepth, l), negative ? -mag : mag);

        setPlainValue (laneParam (param::lPhase, l), rng.nextFloat());

        const float pol = rng.nextFloat() < 0.68f ? 0.0f : (rng.nextFloat() < 0.6f ? 2.0f : 1.0f);
        setPlainValue (laneParam (param::lPolarity, l), pol);

        setPlainValue (laneParam (param::lSmooth, l), rng.nextFloat() * 60.0f);
        setPlainValue (laneParam (param::lSeed, l), (float) rng.nextInt (10000));
    }

    if (doScatterRoutes)
        scatterRoutes();

    refreshAllLuts();
    currentFactory = -1;
}

void AutomodProcessor::mutate()
{
    const int baseSeed = juce::jlimit (0, 9999, (int) *ph.g[gSeed]);
    LcgRandom rng ((juce::uint32) (baseSeed * 40503u + 11u));

    for (int l = 0; l < kNumLanes; ++l)
    {
        const int seed = ((int) *ph.lane[(size_t) l].seed() + 1 + rng.nextInt (997)) % 10000;
        setPlainValue (laneParam (param::lSeed, l), (float) seed);

        const float phase = std::fmod ((float) *ph.lane[(size_t) l].phase()
                                       + (rng.nextFloat() - 0.5f) * 0.16f + 1.0f, 1.0f);
        setPlainValue (laneParam (param::lPhase, l), phase);

        const float depth = juce::jlimit (-100.0f, 100.0f,
                                          (float) *ph.lane[(size_t) l].depth()
                                          + (rng.nextFloat() - 0.5f) * 22.0f);
        setPlainValue (laneParam (param::lDepth, l), depth);

        const float smooth = juce::jlimit (0.0f, 250.0f,
                                           (float) *ph.lane[(size_t) l].smooth()
                                           + (rng.nextFloat() - 0.5f) * 20.0f);
        setPlainValue (laneParam (param::lSmooth, l), smooth);

        if (rng.nextFloat() < 0.10f)
            setPlainValue (laneParam (param::lGen, l), (float) rng.nextInt (kNumGenerators));
    }

    refreshAllLuts();
    currentFactory = -1;
}

void AutomodProcessor::prism()
{
    const int source = 0;

    const int   gen   = juce::jlimit (0, kNumGenerators - 1, (int) *ph.lane[(size_t) source].gen());
    const int   div   = juce::jlimit (0, numDivisions() - 1, (int) *ph.lane[(size_t) source].rate());
    const float depth = (float) *ph.lane[(size_t) source].depth();
    const float phase = (float) *ph.lane[(size_t) source].phase();
    const float smooth = (float) *ph.lane[(size_t) source].smooth();
    const int   seed  = (int) *ph.lane[(size_t) source].seed();

    for (int l = 0; l < kNumLanes; ++l)
    {
        setPlainValue (laneParam (param::lEnabled, l), 1.0f);
        setPlainValue (laneParam (param::lGen, l), (float) gen);
        setPlainValue (laneParam (param::lRate, l), (float) div);

        const float d = (l & 1) ? -depth : depth;
        setPlainValue (laneParam (param::lDepth, l), juce::jlimit (-100.0f, 100.0f, d));
        setPlainValue (laneParam (param::lPhase, l), std::fmod (phase + (float) l * 0.125f, 1.0f));
        setPlainValue (laneParam (param::lPolarity, l), (float) ((l & 1) ? 1 : 0));
        setPlainValue (laneParam (param::lSmooth, l), smooth);
        setPlainValue (laneParam (param::lSeed, l), (float) juce::jlimit (0, 9999, seed + l / 2));
    }

    refreshAllLuts();
    currentFactory = -1;
}

void AutomodProcessor::scatterRoutes()
{
    struct Dest { int slot; int param; };
    std::vector<Dest> available;

    for (int s = 0; s < kNumSlots; ++s)
    {
        const int count = host.getSlotParamCount (s);

        for (int p = 0; p < count; ++p)
            available.push_back ({ s, p });
    }

    if (available.empty())
        return;

    LcgRandom rng ((juce::uint32) (juce::Time::currentTimeMillis() & 0xffffffffu));

    // Fisher-Yates so lanes get distinct destinations while they last.
    for (int i = (int) available.size() - 1; i > 0; --i)
        std::swap (available[(size_t) i], available[(size_t) rng.nextInt (i + 1)]);

    const int n = juce::jmin (kNumLanes, (int) available.size());

    for (int l = 0; l < n; ++l)
        setLaneDestination (l, available[(size_t) l].slot, available[(size_t) l].param, true);

    currentFactory = -1;
}

//==============================================================================
void AutomodProcessor::setLaneDestination (int lane, int slot, int paramIndex, bool doCaptureBase)
{
    if (lane < 0 || lane >= kNumLanes)
        return;

    slot = juce::jlimit (0, kNumSlots - 1, slot);
    paramIndex = juce::jlimit (-1, kMaxParams - 1, paramIndex);

    setPlainValue (laneParam (param::lSlot, lane), (float) slot);
    setPlainValue (laneParam (param::lParam, lane), (float) paramIndex);
    setPlainValue (laneParam (param::lEnabled, lane), 1.0f);

    if (doCaptureBase && paramIndex >= 0)
        captureLaneBase (lane);

    currentFactory = -1;
}

void AutomodProcessor::captureLaneBase (int lane)
{
    if (lane < 0 || lane >= kNumLanes)
        return;

    const int slot  = (int) *ph.lane[(size_t) lane].destSlot();
    const int param = (int) *ph.lane[(size_t) lane].destParam();

    if (param < 0)
        return;

    auto* parameter = host.getParameter (slot, param);
    if (parameter == nullptr)
        return;

    setPlainValue (laneParam (param::lBase, lane),
                   juce::jlimit (0.0f, 1.0f, parameter->getValue()));
}

void AutomodProcessor::captureBasesForSlot (int slot)
{
    for (int l = 0; l < kNumLanes; ++l)
        if ((int) *ph.lane[(size_t) l].destSlot() == slot
            && (int) *ph.lane[(size_t) l].destParam() >= 0)
            captureLaneBase (l);
}

//==============================================================================
bool AutomodProcessor::loadPluginIntoSlot (int slot, const juce::PluginDescription& desc, juce::String& error)
{
    if (! host.loadPlugin (slot, desc, nullptr, error))
        return false;

    captureBasesForSlot (slot);
    refreshAllLuts();
    return true;
}

void AutomodProcessor::unloadSlot (int slot)
{
    host.unloadPlugin (slot);
}

//==============================================================================
juce::String AutomodProcessor::getLaneDestinationText (int lane) const
{
    if (lane < 0 || lane >= kNumLanes)
        return {};

    const int slot  = (int) *ph.lane[(size_t) lane].destSlot();
    const int param = (int) *ph.lane[(size_t) lane].destParam();

    if (param < 0)
        return "Unmapped";

    const auto slotName = host.getSlotName (slot);
    juce::String out = slotName.isNotEmpty() ? slotName : ("Slot " + juce::String (slot + 1));

    const auto paramText = getParamText (slot, param);
    if (paramText.isNotEmpty())
        out += "  /  " + paramText;

    return out;
}

juce::String AutomodProcessor::getParamText (int slot, int paramIndex) const
{
    if (paramIndex < 0)
        return {};

    auto* p = host.getParameter (slot, paramIndex);
    if (p == nullptr)
        return {};

    const auto value = p->getText (p->getValue(), 32);
    const auto name = p->getName (48);

    return value.isNotEmpty() ? name + " = " + value : name;
}

//==============================================================================
void AutomodProcessor::setPlainValue (const juce::String& parameterId, float plainValue)
{
    if (auto* p = apvts.getParameter (parameterId))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

float AutomodProcessor::getPlainValue (const juce::String& parameterId) const
{
    if (auto* p = apvts.getParameter (parameterId))
        return p->convertFrom0to1 (p->getValue());

    return 0.0f;
}

//==============================================================================
int AutomodProcessor::getNumFactoryMotions() const { return 8; }

juce::String AutomodProcessor::getFactoryMotionName (int index) const
{
    static const char* names[] = {
        "Init Motion", "Chaos Bloom", "Neuro Grid", "Mirror Fold",
        "Staircase", "Slow Drift", "Fractal Choir", "Hybrid Engine"
    };

    return names[(size_t) juce::jlimit (0, getNumFactoryMotions() - 1, index)];
}

void AutomodProcessor::loadFactoryMotion (int index)
{
    index = juce::jlimit (0, getNumFactoryMotions() - 1, index);
    currentFactory = index;

    setPlainValue (param::gSeed, (float) (101 + index * 137));

    const int baseSeed = 101 + index * 137;

    auto setLane = [this] (int l, bool on, int gen, int div, float depth,
                           float phase, int polarity, float smooth, int seed)
    {
        setPlainValue (laneParam (param::lEnabled, l), on ? 1.0f : 0.0f);
        setPlainValue (laneParam (param::lGen, l), (float) gen);
        setPlainValue (laneParam (param::lRate, l), (float) div);
        setPlainValue (laneParam (param::lDepth, l), depth);
        setPlainValue (laneParam (param::lPhase, l), phase);
        setPlainValue (laneParam (param::lPolarity, l), (float) polarity);
        setPlainValue (laneParam (param::lSmooth, l), smooth);
        setPlainValue (laneParam (param::lSeed, l), (float) juce::jlimit (0, 9999, seed));
    };

    switch (index)
    {
        case 0: // Init Motion
            setPlainValue (param::gAmount, 50.0f);
            setPlainValue (param::gRate, 1.0f);
            setPlainValue (param::gSmooth, 25.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, l < 2, l == 0 ? 0 : 4, l == 0 ? 4 : 11,
                         l == 0 ? 40.0f : -28.0f, 0.0f, 0, 25.0f, baseSeed + l * 137);
            break;

        case 1: // Chaos Bloom
            setPlainValue (param::gAmount, 65.0f);
            setPlainValue (param::gRate, 0.75f);
            setPlainValue (param::gSmooth, 20.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, 0, 4 + (l & 3), 30.0f + l * 6.0f,
                         l * 0.11f, 0, 18.0f + l * 3.0f, baseSeed + l * 97);
            break;

        case 2: // Neuro Grid
            setPlainValue (param::gAmount, 75.0f);
            setPlainValue (param::gRate, 1.0f);
            setPlainValue (param::gSmooth, 6.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, 1, 2, 45.0f + l * 4.0f,
                         l * 0.07f, (l & 1) ? 2 : 0, 4.0f, baseSeed + l * 131);
            break;

        case 3: // Mirror Fold
            setPlainValue (param::gAmount, 60.0f);
            setPlainValue (param::gRate, 1.0f);
            setPlainValue (param::gSmooth, 20.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, 2, 4 + (l / 2), 50.0f, 0.0f,
                         (l & 1) ? 1 : 0, 18.0f, baseSeed + l / 2);
            break;

        case 4: // Staircase
            setPlainValue (param::gAmount, 55.0f);
            setPlainValue (param::gRate, 1.0f);
            setPlainValue (param::gSmooth, 0.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, 3, 2 + (l & 3), 40.0f,
                         l * 0.13f, 0, 0.0f, baseSeed + l * 181);
            break;

        case 5: // Slow Drift
            setPlainValue (param::gAmount, 45.0f);
            setPlainValue (param::gRate, 0.5f);
            setPlainValue (param::gSmooth, 150.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, 4, 12 + (l & 3), 22.0f + l * 2.0f,
                         l * 0.09f, 0, 150.0f, baseSeed + l * 211);
            break;

        case 6: // Fractal Choir
            setPlainValue (param::gAmount, 50.0f);
            setPlainValue (param::gRate, 1.0f);
            setPlainValue (param::gSmooth, 45.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, 5, 11 + (l % 3), 30.0f + l * 3.0f,
                         l * 0.17f, 2, 40.0f, baseSeed + l * 251);
            break;

        case 7: // Hybrid Engine
        default:
            setPlainValue (param::gAmount, 60.0f);
            setPlainValue (param::gRate, 1.0f);
            setPlainValue (param::gSmooth, 25.0f);
            for (int l = 0; l < kNumLanes; ++l)
                setLane (l, true, l % kNumGenerators, 3 + (l & 7), 35.0f + l * 5.0f,
                         l * 0.12f, (l % 3 == 0) ? 2 : 0, 25.0f, baseSeed + l * 293);
            break;
    }

    refreshAllLuts();
}

//==============================================================================
void AutomodProcessor::saveStateToTree (juce::ValueTree& root)
{
    root.setProperty ("version", 1, nullptr);
    root.addChild (apvts.copyState(), -1, nullptr);
    host.saveChainTo (root);
}

void AutomodProcessor::loadStateFromTree (const juce::ValueTree& tree)
{
    if (auto params = tree.getChildWithName (apvts.state.getType()); params.isValid())
        apvts.replaceState (params);

    host.restoreChainFrom (tree);

    for (int l = 0; l < kNumLanes; ++l)
    {
        lastGen[(size_t) l]  = (int) *ph.lane[(size_t) l].gen();
        lastSeed[(size_t) l] = (int) *ph.lane[(size_t) l].seed();
    }

    lutDirtyMask.store (0u);
    refreshAllLuts();
    currentFactory = -1;
}

void AutomodProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("AUTOMOD");
    saveStateToTree (root);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void AutomodProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);

        if (tree.isValid() && tree.hasType ("AUTOMOD"))
            loadStateFromTree (tree);
    }
}

//==============================================================================
juce::AudioProcessorEditor* AutomodProcessor::createEditor()
{
    return new AutomodEditor (*this);
}

} // namespace acna::automod

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new acna::automod::AutomodProcessor();
}
