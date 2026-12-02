#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "Core/Constants.h"

namespace acna::automod
{

//==============================================================================
/** Owns the managed VST3 chain.

    Threading contract
    ------------------
    * The message thread creates, prepares and swaps instances.
    * The audio thread calls tryLock() once per block. If it cannot take the
      lock it passes audio through unchanged for that block.
    * Instances that are replaced are moved to a retired list. The UI closes
      any hosted editors before purgeRetired() actually destroys them, so an
      editor can never outlive its instance.
*/
class PluginHost : public juce::ChangeBroadcaster
{
public:
    struct Slot
    {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::PluginDescription description;
        juce::String name;
        juce::String manufacturer;
        juce::String loadError;

        // Audio-thread-only modulation cache. Sized on the message thread.
        std::vector<float>      lastApplied;
        std::vector<juce::uint8> lastValid;
        juce::uint32 generation = 0;

        int  paramCount = 0;
        bool hasState = false;
        juce::MemoryBlock state;
    };

    PluginHost();
    ~PluginHost() override;

    //==========================================================================
    void prepare (double sampleRate, int blockSize);
    void release();

    //==========================================================================
    // Message-thread API
    //==========================================================================
    void scanAsync();
    void cancelScan();
    bool isScanning() const noexcept { return scanning.load(); }
    float scanProgress() const noexcept { return progress.load(); }
    juce::String currentScanName() const;
    juce::String scanError() const;

    void getKnownPlugins (juce::Array<juce::PluginDescription>& out) const;
    bool hasKnownPlugins() const;
    void savePluginList();

    /** Called on the message thread whenever the reported chain latency changes. */
    std::function<void (int)> onLatencyChanged;

    bool loadPlugin (int slot, const juce::PluginDescription& desc,
                     const juce::MemoryBlock* stateToRestore, juce::String& error);

    /** Loads a single .vst3 bundle by path (also useful for drag-and-drop). */
    bool loadPluginFromFile (int slot, const juce::File& file, juce::String& error);
    void unloadPlugin (int slot);
    void purgeRetired();

    bool isSlotLoaded (int slot) const;
    juce::String getSlotName (int slot) const;
    juce::String getSlotManufacturer (int slot) const;
    juce::String getSlotError (int slot) const;
    int  getSlotParamCount (int slot) const;
    juce::AudioPluginInstance* getInstance (int slot) const;

    /** Returns a hosted parameter (or nullptr). The object stays alive while
        the instance is active or retired, which is at least five seconds. */
    juce::AudioProcessorParameter* getParameter (int slot, int index) const;

    /** Fills out with the hosted parameter names for a slot (message thread). */
    void getSlotParameterNames (int slot, juce::StringArray& out) const;

    /** Writes/reads the chain into a ValueTree (message thread). */
    void saveChainTo (juce::ValueTree& parent);
    void restoreChainFrom (const juce::ValueTree& parent);

    int getChainLatencySamples() const;

    //==========================================================================
    // Audio-thread API
    //==========================================================================
    bool tryLock() noexcept   { return chainLock.tryEnter(); }
    void unlock() noexcept    { chainLock.exit(); }

    /** Only valid while the chain lock is held. */
    Slot* slotForAudio (int index) noexcept
    {
        return (index >= 0 && index < kNumSlots) ? &slots[(size_t) index] : nullptr;
    }

    //==========================================================================
    // Accessors used by the UI (message thread).
    //==========================================================================
    const juce::KnownPluginList& getKnownPluginList() const noexcept { return knownPlugins; }

private:
    friend struct ScannerThread;

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList          knownPlugins;
    juce::CriticalSection          listLock;
    juce::File                     listFile;
    juce::File                     deadMansPedalFile;

    std::array<Slot, kNumSlots> slots;
    std::vector<std::pair<std::unique_ptr<juce::AudioPluginInstance>, juce::int64>> retired;
    mutable juce::SpinLock chainLock;

    struct ScannerThread;
    std::unique_ptr<ScannerThread> scanner;

    std::atomic<bool>  scanning { false };
    std::atomic<float> progress { 0.0f };
    juce::String       currentName;
    juce::CriticalSection nameLock;
    juce::String       lastScanError;

    double currentSampleRate = 48000.0;
    int    currentBlockSize  = 512;

    void finishScan();
    void applyLatency();
    juce::AudioPluginFormat* findVST3Format() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginHost)
};

} // namespace acna::automod
