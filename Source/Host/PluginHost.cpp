#include "Host/PluginHost.h"
#include "AcnaUserPaths.h"
#include <algorithm>

namespace acna::automod
{

//==============================================================================
struct PluginHost::ScannerThread final : public juce::Thread
{
    explicit ScannerThread (PluginHost& o) : juce::Thread ("ACNA AUTOMOD plugin scan"), owner (o) {}

    void run() override
    {
        auto* format = owner.findVST3Format();

        if (format == nullptr)
        {
            {
                const juce::ScopedLock sl (owner.nameLock);
                owner.lastScanError = "VST3 hosting is not available in this build.";
            }
            owner.finishScan();
            return;
        }

        juce::KnownPluginList found;
        auto paths = format->getDefaultLocationsToSearch();

        juce::PluginDirectoryScanner directoryScanner (found, *format, paths, true,
                                                       owner.deadMansPedalFile, true);

        juce::String name;

        while (! threadShouldExit() && directoryScanner.scanNextFile (true, name))
        {
            {
                const juce::ScopedLock sl (owner.nameLock);
                owner.currentName = name;
            }

            owner.progress.store (directoryScanner.getProgress());

            const juce::ScopedLock sl (owner.listLock);
            for (const auto& type : found.getTypes())
                owner.knownPlugins.addType (type);
        }

        if (! threadShouldExit())
        {
            const juce::ScopedLock sl (owner.listLock);
            for (const auto& type : found.getTypes())
                owner.knownPlugins.addType (type);

            owner.progress.store (1.0f);
        }

        owner.finishScan();
    }

    PluginHost& owner;
};

//==============================================================================
PluginHost::PluginHost()
    : listFile (acna::userpaths::productRoot (kProduct).getChildFile ("Plugins.xml")),
      deadMansPedalFile (acna::userpaths::productRoot (kProduct).getChildFile ("RecentlyCrashedPluginsList"))
{
    formatManager.addDefaultFormats();

    if (auto xml = juce::XmlDocument::parse (listFile))
    {
        const juce::ScopedLock sl (listLock);
        knownPlugins.recreateFromXml (*xml);
    }
}

PluginHost::~PluginHost()
{
    scanning.store (false);

    if (scanner != nullptr)
    {
        scanner->signalThreadShouldExit();
        scanner->stopThread (6000);
        scanner.reset();
    }

    {
        const juce::SpinLock::ScopedLockType sl (chainLock);
        for (auto& s : slots)
        {
            if (s.instance != nullptr)
                s.instance->releaseResources();
            s.instance.reset();
        }
    }

    retired.clear();
}

//==============================================================================
void PluginHost::prepare (double sampleRate, int blockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    currentBlockSize  = juce::jmax (16, blockSize);

    {
        const juce::SpinLock::ScopedLockType sl (chainLock);

        for (auto& s : slots)
        {
            if (s.instance == nullptr)
                continue;

            const int inCh  = juce::jlimit (0, 2, s.instance->getTotalNumInputChannels());
            const int outCh = juce::jlimit (1, 2, s.instance->getTotalNumOutputChannels());

            s.instance->setPlayConfigDetails (inCh, outCh, currentSampleRate, currentBlockSize);
            s.instance->prepareToPlay (currentSampleRate, currentBlockSize);
        }
    }

    applyLatency();
}

void PluginHost::release()
{
    const juce::SpinLock::ScopedLockType sl (chainLock);
    for (auto& s : slots)
        if (s.instance != nullptr)
            s.instance->releaseResources();
}

//==============================================================================
juce::AudioPluginFormat* PluginHost::findVST3Format() const
{
    for (int i = 0; i < formatManager.getNumFormats(); ++i)
        if (auto* f = formatManager.getFormat (i))
            if (f->getName().containsIgnoreCase ("VST3"))
                return f;

    return nullptr;
}

//==============================================================================
void PluginHost::scanAsync()
{
    if (scanning.exchange (true))
        return;

    progress.store (0.0f);
    {
        const juce::ScopedLock sl (nameLock);
        currentName.clear();
        lastScanError.clear();
    }

    scanner = std::make_unique<ScannerThread> (*this);
    scanner->startThread();
    sendChangeMessage();
}

void PluginHost::cancelScan()
{
    if (scanner != nullptr)
        scanner->signalThreadShouldExit();
}

void PluginHost::finishScan()
{
    progress.store (1.0f);
    savePluginList();

    {
        const juce::ScopedLock sl (nameLock);
        currentName.clear();
    }

    scanning.store (false);
    sendChangeMessage();
}

juce::String PluginHost::currentScanName() const
{
    const juce::ScopedLock sl (nameLock);
    return currentName;
}

juce::String PluginHost::scanError() const
{
    const juce::ScopedLock sl (nameLock);
    return lastScanError;
}

//==============================================================================
void PluginHost::savePluginList()
{
    std::unique_ptr<juce::XmlElement> xml;

    {
        const juce::ScopedLock sl (listLock);
        xml = knownPlugins.createXml();
    }

    if (xml != nullptr)
    {
        listFile.getParentDirectory().createDirectory();
        xml->writeTo (listFile);
    }
}

void PluginHost::getKnownPlugins (juce::Array<juce::PluginDescription>& out) const
{
    const juce::ScopedLock sl (listLock);
    out = knownPlugins.getTypes();
}

bool PluginHost::hasKnownPlugins() const
{
    const juce::ScopedLock sl (listLock);
    return ! knownPlugins.getTypes().isEmpty();
}

//==============================================================================
namespace
{
    /** Keeps the hosted plug-in to one main mono/stereo bus. Sidechain and
        auxiliary buses would otherwise ask for channels we never supply. */
    bool configureMainBuses (juce::AudioPluginInstance& instance)
    {
        auto layout = instance.getBusesLayout();

        for (int i = 1; i < layout.inputBuses.size(); ++i)
            layout.inputBuses.set (i, juce::AudioChannelSet::disabled());

        for (int i = 1; i < layout.outputBuses.size(); ++i)
            layout.outputBuses.set (i, juce::AudioChannelSet::disabled());

        if (! layout.outputBuses.isEmpty())
        {
            auto& out = layout.outputBuses.getReference (0);

            if (out.isDisabled())
                return false;

            if (out.size() > 2)
                out = juce::AudioChannelSet::stereo();
        }

        if (! layout.inputBuses.isEmpty())
        {
            auto& in = layout.inputBuses.getReference (0);

            if (! in.isDisabled() && in.size() > 2)
                in = juce::AudioChannelSet::stereo();
        }

        return instance.setBusesLayout (layout);
    }
}

bool PluginHost::loadPlugin (int slotIndex, const juce::PluginDescription& desc,
                             const juce::MemoryBlock* stateToRestore, juce::String& error)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
    {
        error = "Invalid slot.";
        return false;
    }

    juce::String createError;
    auto instance = formatManager.createPluginInstance (desc, currentSampleRate,
                                                        currentBlockSize, createError);

    if (instance == nullptr)
    {
        error = createError.isNotEmpty() ? createError : "The plug-in could not be created.";
        const juce::SpinLock::ScopedLockType sl (chainLock);
        slots[(size_t) slotIndex].loadError = error;
        return false;
    }

    instance->enableAllBuses();

    // Keep only the main bus. A rejected layout still proceeds with whatever
    // the plug-in reports; the channel counts below are clamped either way.
    configureMainBuses (*instance);

    const int inCh  = juce::jlimit (0, 2, instance->getTotalNumInputChannels());
    const int outCh = juce::jlimit (0, 2, instance->getTotalNumOutputChannels());

    if (outCh == 0)
    {
        error = "The plug-in has no audio output.";
        const juce::SpinLock::ScopedLockType sl (chainLock);
        slots[(size_t) slotIndex].loadError = error;
        return false;
    }

    instance->setPlayConfigDetails (inCh, outCh, currentSampleRate, currentBlockSize);
    instance->prepareToPlay (currentSampleRate, currentBlockSize);

    if (stateToRestore != nullptr && stateToRestore->getSize() > 0)
    {
        instance->setStateInformation (stateToRestore->getData(),
                                       (int) stateToRestore->getSize());
    }

    const int paramCount = instance->getParameters().size();
    std::vector<float>      applied ((size_t) paramCount, -1.0f);
    std::vector<juce::uint8> valid   ((size_t) paramCount, 0);

    {
        const juce::SpinLock::ScopedLockType sl (chainLock);

        auto& s = slots[(size_t) slotIndex];

        if (s.instance != nullptr)
            retired.emplace_back (std::move (s.instance), juce::Time::currentTimeMillis());

        s.instance      = std::move (instance);
        s.description   = desc;
        s.name          = s.instance->getName();
        s.manufacturer  = desc.manufacturerName;
        s.loadError.clear();
        s.paramCount    = paramCount;
        s.lastApplied   = std::move (applied);
        s.lastValid     = std::move (valid);
        s.generation   += 1;
    }

    applyLatency();
    sendChangeMessage();
    error.clear();
    return true;
}

bool PluginHost::loadPluginFromFile (int slotIndex, const juce::File& file, juce::String& error)
{
    auto* format = findVST3Format();

    if (format == nullptr)
    {
        error = "VST3 hosting is not available in this build.";
        return false;
    }

    if (! file.exists())
    {
        error = "File not found: " + file.getFullPathName();
        return false;
    }

    juce::KnownPluginList temporary;
    juce::PluginDirectoryScanner directoryScanner (temporary, *format, juce::FileSearchPath(), false,
                                                   deadMansPedalFile, false);
    directoryScanner.setFilesOrIdentifiersToScan ({ file.getFullPathName() });

    juce::String scannedName;

    while (directoryScanner.scanNextFile (true, scannedName))
    {
        if (auto types = temporary.getTypes(); ! types.isEmpty())
        {
            error.clear();
            return loadPlugin (slotIndex, types.getFirst(), nullptr, error);
        }
    }

    if (auto types = temporary.getTypes(); ! types.isEmpty())
        return loadPlugin (slotIndex, types.getFirst(), nullptr, error);

    error = "No loadable VST3 was found in " + file.getFileName() + ".";
    return false;
}

void PluginHost::unloadPlugin (int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return;

    {
        const juce::SpinLock::ScopedLockType sl (chainLock);

        auto& s = slots[(size_t) slotIndex];

        if (s.instance != nullptr)
            retired.emplace_back (std::move (s.instance), juce::Time::currentTimeMillis());

        s.description = {};
        s.name.clear();
        s.manufacturer.clear();
        s.loadError.clear();
        s.paramCount = 0;
        s.lastApplied.clear();
        s.lastValid.clear();
        s.generation += 1;
    }

    applyLatency();
    sendChangeMessage();
}

void PluginHost::purgeRetired()
{
    const auto now = juce::Time::currentTimeMillis();
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [now] (const auto& entry)
                                   {
                                       return now - entry.second > 5000;
                                   }),
                   retired.end());
}

//==============================================================================
bool PluginHost::isSlotLoaded (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return false;

    const juce::SpinLock::ScopedLockType sl (chainLock);
    return slots[(size_t) slotIndex].instance != nullptr;
}

juce::String PluginHost::getSlotName (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return {};

    const juce::SpinLock::ScopedLockType sl (chainLock);
    return slots[(size_t) slotIndex].name;
}

juce::String PluginHost::getSlotManufacturer (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return {};

    const juce::SpinLock::ScopedLockType sl (chainLock);
    return slots[(size_t) slotIndex].manufacturer;
}

juce::String PluginHost::getSlotError (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return {};

    const juce::SpinLock::ScopedLockType sl (chainLock);
    return slots[(size_t) slotIndex].loadError;
}

int PluginHost::getSlotParamCount (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return 0;

    const juce::SpinLock::ScopedLockType sl (chainLock);
    return slots[(size_t) slotIndex].paramCount;
}

juce::AudioPluginInstance* PluginHost::getInstance (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return nullptr;

    const juce::SpinLock::ScopedLockType sl (chainLock);
    return slots[(size_t) slotIndex].instance.get();
}

juce::AudioProcessorParameter* PluginHost::getParameter (int slotIndex, int index) const
{
    const juce::SpinLock::ScopedLockType sl (chainLock);

    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return nullptr;

    auto* instance = slots[(size_t) slotIndex].instance.get();
    if (instance == nullptr)
        return nullptr;

    const auto& params = instance->getParameters();

    if (index < 0 || index >= params.size())
        return nullptr;

    return params[index];
}

void PluginHost::getSlotParameterNames (int slotIndex, juce::StringArray& out) const
{
    out.clear();

    const juce::SpinLock::ScopedLockType sl (chainLock);

    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return;

    auto* instance = slots[(size_t) slotIndex].instance.get();
    if (instance == nullptr)
        return;

    const auto& params = instance->getParameters();
    out.ensureStorageAllocated (params.size());

    for (int i = 0; i < params.size(); ++i)
    {
        auto* p = params[i];
        if (p == nullptr)
        {
            out.add ("Parameter " + juce::String (i + 1));
            continue;
        }

        juce::String label = p->getName (64);

        if (label.isEmpty())
            label = "Parameter " + juce::String (i + 1);

        if (const auto unit = p->getLabel(); unit.isNotEmpty())
            label += " (" + unit + ")";

        out.add (label);
    }
}

//==============================================================================
void PluginHost::saveChainTo (juce::ValueTree& parent)
{
    auto chain = parent.getChildWithName ("CHAIN");

    if (! chain.isValid())
    {
        chain = juce::ValueTree ("CHAIN");
        parent.addChild (chain, -1, nullptr);
    }

    chain.removeAllChildren (nullptr);

    const juce::SpinLock::ScopedLockType sl (chainLock);

    for (int i = 0; i < kNumSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        if (s.instance == nullptr)
            continue;

        juce::MemoryBlock state;
        s.instance->getStateInformation (state);

        juce::ValueTree node ("SLOT");
        node.setProperty ("index", i, nullptr);
        node.setProperty ("name", s.name, nullptr);

        if (auto descXml = s.description.createXml())
            node.setProperty ("desc", descXml->toString (juce::XmlElement::TextFormat().singleLine()), nullptr);

        node.setProperty ("state", state.toBase64Encoding(), nullptr);
        chain.addChild (node, -1, nullptr);
    }
}

void PluginHost::restoreChainFrom (const juce::ValueTree& parent)
{
    auto chain = parent.getChildWithName ("CHAIN");

    for (int i = 0; i < kNumSlots; ++i)
        unloadPlugin (i);

    if (! chain.isValid())
        return;

    for (int i = 0; i < chain.getNumChildren(); ++i)
    {
        const auto node = chain.getChild (i);
        if (! node.hasType ("SLOT"))
            continue;

        const int index = (int) node.getProperty ("index", -1);
        if (index < 0 || index >= kNumSlots)
            continue;

        const juce::String descXml = node.getProperty ("desc").toString();
        if (descXml.isEmpty())
            continue;

        auto xml = juce::XmlDocument::parse (descXml);
        if (xml == nullptr)
            continue;

        juce::PluginDescription desc;
        if (! desc.loadFromXml (*xml))
            continue;

        juce::MemoryBlock state;
        const juce::String base64 = node.getProperty ("state").toString();
        if (base64.isNotEmpty())
            state.fromBase64Encoding (base64);

        juce::String error;
        loadPlugin (index, desc, state.getSize() > 0 ? &state : nullptr, error);
    }
}

int PluginHost::getChainLatencySamples() const
{
    int total = 0;

    const juce::SpinLock::ScopedLockType sl (chainLock);

    for (const auto& s : slots)
        if (s.instance != nullptr)
            total += juce::jmax (0, s.instance->getLatencySamples());

    return total;
}

void PluginHost::applyLatency()
{
    if (onLatencyChanged)
        onLatencyChanged (getChainLatencySamples());
}

} // namespace acna::automod
