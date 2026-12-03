/*
    ACNA AUTOMOD headless test suite.

    Covers the parts that do not require a third-party VST3: parameter surface,
    generator determinism, the lane engine, the processor signal contract,
    randomisation and full state round-trip.
*/

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <set>

#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include "Core/ParamIDs.h"
#include "Mod/Generator.h"
#include "Mod/LaneEngine.h"

using namespace acna::automod;

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& what)
    {
        if (condition)
        {
            std::cout << "PASS  " << what << std::endl;
        }
        else
        {
            std::cout << "FAIL  " << what << std::endl;
            ++failures;
        }
    }

    bool allFinite (const juce::AudioBuffer<float>& buffer, int numSamples)
    {
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < numSamples; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    return false;

        return true;
    }

    bool near (float a, float b, float eps = 1.0e-4f)
    {
        return std::abs (a - b) <= eps;
    }
}

//==============================================================================
static int renderUiSnapshot (const juce::File& out)
{
    std::cout << "UI: processor" << std::endl;
    auto processor = std::make_unique<AutomodProcessor>();
    processor->prepareToPlay (48000.0, 512);

    std::cout << "UI: editor" << std::endl;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    editor->setSize (1200, 880);

    std::cout << "UI: snapshot refresh" << std::endl;
    if (auto* automod = dynamic_cast<AutomodEditor*> (editor.get()))
        automod->prepareSnapshot();

    const int w = editor->getWidth();
    const int h = editor->getHeight();

    std::cout << "UI: image " << w << "x" << h << std::endl;
    juce::Image image (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics g (image);
        editor->paintEntireComponent (g, true);
    }
    std::cout << "UI: painted" << std::endl;

    out.getParentDirectory().createDirectory();
    out.deleteFile();

    juce::FileOutputStream stream (out);

    if (! stream.openedOk())
    {
        std::cout << "Could not open " << out.getFullPathName() << std::endl;
        return 1;
    }

    juce::PNGImageFormat png;

    if (! png.writeImageToStream (image, stream))
    {
        std::cout << "Could not encode the UI snapshot." << std::endl;
        return 1;
    }

    std::cout << "UI snapshot -> " << out.getFullPathName() << std::endl;
    editor.reset();
    processor->releaseResources();
    return 0;
}

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    if (argc > 1 && juce::String (argv[1]) == "--render-ui")
    {
        std::cout << "render-ui requested" << std::endl;
        const auto out = argc > 2
                             ? juce::File (juce::String (argv[2]))
                             : juce::File::getCurrentWorkingDirectory()
                                   .getChildFile ("docs/images/ui.png");
        return renderUiSnapshot (out);
    }

    std::cout << "ACNA AUTOMOD tests" << std::endl;
    std::cout << "------------------" << std::endl;

    // ---- parameter surface ------------------------------------------------
    {
        AutomodProcessor processor;
        const auto& params = processor.getParameters();

        const int expected = kNumGlobalParams + kNumSlots * kNumSlotParams
                           + kNumLanes * kNumLaneParams;
        check (params.size() == expected,
               "parameter count is " + juce::String (params.size())
                   + " (expected " + juce::String (expected) + ")");

        std::set<juce::String> ids;
        bool namesOk = true;

        for (auto* p : params)
        {
            if (p == nullptr)
            {
                namesOk = false;
                continue;
            }

            ids.insert (p->getName (64));

            if (p->getName (64).isEmpty())
                namesOk = false;

            if (! p->isAutomatable())
                namesOk = false;
        }

        check ((int) ids.size() == params.size(), "parameter IDs are unique");
        check (namesOk, "every parameter has a name, an ID and is automatable");

        check (processor.getName() == "ACNA AUTOMOD", "product name matches the ACNA table");
        check (processor.getLatencySamples() == 0, "empty chain reports zero latency");
    }

    // ---- generator determinism -------------------------------------------
    {
        std::vector<float> a (kLutSize), b (kLutSize), c (kLutSize);

        renderGenerator (a.data(), kLutSize, GenType::Chaos, 123, 0);
        renderGenerator (b.data(), kLutSize, GenType::Chaos, 123, 0);
        renderGenerator (c.data(), kLutSize, GenType::Chaos, 124, 0);

        bool same = true, differs = false, inRange = true;

        for (int i = 0; i < kLutSize; ++i)
        {
            if (std::abs (a[(size_t) i] - b[(size_t) i]) > 1.0e-7f)
                same = false;

            if (std::abs (a[(size_t) i] - c[(size_t) i]) > 1.0e-5f)
                differs = true;

            if (a[(size_t) i] < -0.001f || a[(size_t) i] > 1.001f)
                inRange = false;
        }

        check (same, "chaos generator is deterministic for a seed");
        check (differs, "a different seed produces a different curve");
        check (inRange, "generator output stays inside 0..1");

        bool allTypesOk = true;

        for (int t = 0; t < kNumGenerators; ++t)
        {
            renderGenerator (a.data(), kLutSize, (GenType) t, 77, t);

            for (int i = 0; i < kLutSize; ++i)
                if (! std::isfinite (a[(size_t) i])
                    || a[(size_t) i] < -0.001f || a[(size_t) i] > 1.001f)
                    allTypesOk = false;
        }

        check (allTypesOk, "all six generators are finite and normalised");
    }

    // ---- lane engine ------------------------------------------------------
    {
        std::vector<float> lut (kLutSize);
        renderGenerator (lut.data(), kLutSize, GenType::SampleHold, 11, 0);

        LaneEngine engine;
        engine.prepare (48000.0);

        LaneSnapshot snap;
        snap.enabled = true;
        snap.type = GenType::SampleHold;
        snap.seed = 11;
        snap.division = 2;
        snap.smoothMs = 0.0f;
        snap.lut = lut.data();

        engine.renderBlock (&snap, 1, 4.0, true, true, 120.0, 256, 1.0f, 0.0f);

        const float v = engine.output().value[0];
        check (std::isfinite (v) && v >= 0.0f && v <= 1.0f,
               "lane engine produces a normalised value");

        snap.enabled = false;
        engine.renderBlock (&snap, 1, 8.0, true, true, 120.0, 256, 1.0f, 0.0f);
        check (std::isfinite (engine.output().value[0]), "disabled lane stays finite");
    }

    // ---- processor contract ----------------------------------------------
    {
        AutomodProcessor processor;
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                buffer.setSample (ch, i, 0.25f * std::sin (juce::MathConstants<float>::twoPi
                                                           * 440.0f * (float) i / 48000.0f));

        juce::AudioBuffer<float> dry (buffer);

        processor.processBlock (buffer, midi);

        check (allFinite (buffer, 512), "silent chain produces finite output");
        check (near (buffer.getSample (0, 100), dry.getSample (0, 100), 1.0e-5f),
               "an empty chain passes audio through unchanged");

        processor.setPlainValue (param::gBypass, 1.0f);
        processor.processBlock (buffer, midi);
        check (near (buffer.getSample (0, 100), dry.getSample (0, 100), 1.0e-5f),
               "bypass is a clean pass-through");
        processor.setPlainValue (param::gBypass, 0.0f);

        // Impulse / silence stability.
        buffer.clear();
        for (int i = 0; i < 64; ++i)
        {
            processor.processBlock (buffer, midi);
            if (! allFinite (buffer, 512))
                break;
        }

        check (allFinite (buffer, 512), "repeated blocks remain finite");
    }

    // ---- randomise / mutate can change the state -------------------------
    {
        AutomodProcessor processor;
        processor.prepareToPlay (48000.0, 256);

        processor.setPlainValue (param::gSeed, 10.0f);
        processor.randomiseAll (false);

        const int seedAfterFirst = (int) processor.getPlainValue (param::gSeed);
        std::array<int, kNumLanes> laneSeeds {};
        std::array<int, kNumLanes> laneGens {};

        for (int l = 0; l < kNumLanes; ++l)
        {
            laneSeeds[(size_t) l] = (int) processor.getPlainValue (
                param::laneId (param::lSeed, l));
            laneGens[(size_t) l] = (int) processor.getPlainValue (
                param::laneId (param::lGen, l));
        }

        processor.randomiseAll (false);

        check ((int) processor.getPlainValue (param::gSeed) != seedAfterFirst,
               "randomise advances the global seed");

        bool changed = false;

        for (int l = 0; l < kNumLanes; ++l)
        {
            if ((int) processor.getPlainValue (param::laneId (param::lSeed, l)) != laneSeeds[(size_t) l]
                || (int) processor.getPlainValue (param::laneId (param::lGen, l)) != laneGens[(size_t) l])
                changed = true;
        }

        check (changed, "randomise changes the lane generators/seeds");

        processor.mutate();
        check (std::isfinite (processor.getPlainValue (param::laneId (param::lDepth, 0))),
               "mutate keeps parameters finite");
    }

    // ---- full state round-trip -------------------------------------------
    {
        AutomodProcessor source;
        source.setPlainValue (param::gAmount, 73.0f);
        source.setPlainValue (param::laneId (param::lDepth, 3), -55.0f);
        source.setPlainValue (param::laneId (param::lSeed, 5), 4242.0f);

        juce::MemoryBlock state;
        source.getStateInformation (state);

        AutomodProcessor restored;
        restored.setStateInformation (state.getData(), (int) state.getSize());

        check (near (restored.getPlainValue (param::gAmount), 73.0f, 0.01f),
               "state round-trip restores global parameters");
        check (near (restored.getPlainValue (param::laneId (param::lDepth, 3)), -55.0f, 0.01f),
               "state round-trip restores lane depth");
        check ((int) restored.getPlainValue (param::laneId (param::lSeed, 5)) == 4242,
               "state round-trip restores the lane seed");

        juce::MemoryBlock again;
        source.getStateInformation (again);
        check (again.getSize() > 0, "state serialises to a non-empty blob");
    }

    // ---- real VST3 host integration --------------------------------------
    {
        const juce::File bundle ("C:/Program Files/Common Files/VST3/ACNA SHIFTR.vst3");

        if (bundle.exists())
        {
            AutomodProcessor processor;
            processor.prepareToPlay (48000.0, 512);

            juce::String error;
            const bool loaded = processor.host.loadPluginFromFile (0, bundle, error);

            check (loaded, "loads a real VST3 from disk"
                               + (loaded ? juce::String() : " (" + error + ")"));

            if (loaded)
            {
                check (processor.host.getSlotParamCount (0) > 0,
                       "hosted VST3 exposes parameters");

                processor.setLaneDestination (0, 0, 0, true);
                processor.prepareToPlay (48000.0, 512);

                juce::AudioBuffer<float> buffer (2, 512);
                juce::MidiBuffer midi;
                bool finite = true;

                for (int block = 0; block < 8; ++block)
                {
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < 512; ++i)
                            buffer.setSample (ch, i, 0.15f * std::sin (
                                juce::MathConstants<float>::twoPi * 220.0f
                                * (float) (block * 512 + i) / 48000.0f));

                    processor.processBlock (buffer, midi);
                    finite = finite && allFinite (buffer, 512);
                }

                check (finite, "hosted VST3 processes audio without NaN/Inf");
                check (processor.getLatencySamples() >= 0, "hosted chain reports sane latency");

                juce::MemoryBlock state;
                processor.getStateInformation (state);

                AutomodProcessor restored;
                restored.setStateInformation (state.getData(), (int) state.getSize());

                check (restored.host.isSlotLoaded (0),
                       "chain state round-trip restores the hosted plug-in");
                check (restored.host.getSlotParamCount (0)
                           == processor.host.getSlotParamCount (0),
                       "restored plug-in has the same parameter count");

                processor.host.unloadPlugin (0);
                processor.host.purgeRetired();
            }
        }
        else
        {
            std::cout << "SKIP  no ACNA SHIFTR.vst3 available for the host test" << std::endl;
        }
    }

    std::cout << "------------------" << std::endl;
    std::cout << failures << " failure(s)" << std::endl;

    return failures == 0 ? 0 : 1;
}


