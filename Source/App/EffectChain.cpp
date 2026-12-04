#include "EffectChain.h"
#include "PluginHost.h"
#include "DSP/EffectFactory.h"

namespace ethereal
{

juce::String FxSlot::getName() const
{
    if (builtin) return builtin->getName();
    if (plugin)  return plugin->getName();
    return "Empty";
}

void EffectChain::prepare (double sr, int block)
{
    sampleRate = sr;
    blockSize = juce::jmax (32, block);
    pluginBuffer.setSize (8, blockSize);
    midi.ensureSize (256);
    for (auto& s : slots)
    {
        if (s->builtin) s->builtin->prepare (sampleRate, blockSize);
        if (s->plugin)  preparePlugin (*s->plugin);
    }
}

void EffectChain::preparePlugin (juce::AudioPluginInstance& p) const
{
    p.releaseResources();
    auto layout = p.getBusesLayout();
    juce::AudioProcessor::BusesLayout stereoLayout;
    stereoLayout.inputBuses.add (juce::AudioChannelSet::stereo());
    stereoLayout.outputBuses.add (juce::AudioChannelSet::stereo());
    if (p.checkBusesLayoutSupported (stereoLayout))
        p.setBusesLayout (stereoLayout);
    p.setRateAndBufferSizeDetails (sampleRate, blockSize);
    p.prepareToPlay (sampleRate, blockSize);
}

void EffectChain::reset()
{
    for (auto& s : slots)
    {
        if (s->builtin) s->builtin->reset();
        if (s->plugin)  s->plugin->reset();
    }
}

void EffectChain::setHostBpm (double bpm)
{
    for (auto& s : slots)
        if (s->builtin) s->builtin->hostBpm = bpm;
}

void EffectChain::process (juce::AudioBuffer<float>& stereo) noexcept
{
    const int n = stereo.getNumSamples();
    for (auto& s : slots)
    {
        if (s->bypassed.load()) continue;

        if (s->builtin)
            s->builtin->process (stereo);
        else if (s->plugin)
        {
            auto& p = *s->plugin;
            const int chans = juce::jmax (2, juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()));
            if (chans > pluginBuffer.getNumChannels() || n > pluginBuffer.getNumSamples())
                continue;   // never allocate on the audio thread
            juce::AudioBuffer<float> view (pluginBuffer.getArrayOfWritePointers(), chans, n);
            view.clear();
            view.copyFrom (0, 0, stereo, 0, 0, n);
            view.copyFrom (1, 0, stereo, 1, 0, n);
            midi.clear();
            if (p.isSuspended())
                continue;
            {
                const juce::ScopedLock sl (p.getCallbackLock());
                p.processBlock (view, midi);
            }
            if (p.getTotalNumOutputChannels() >= 2)
            {
                stereo.copyFrom (0, 0, view, 0, 0, n);
                stereo.copyFrom (1, 0, view, 1, 0, n);
            }
            else if (p.getTotalNumOutputChannels() == 1)
            {
                stereo.copyFrom (0, 0, view, 0, 0, n);
                stereo.copyFrom (1, 0, view, 0, 0, n);
            }
        }
    }
}

int EffectChain::getLatencySamples() const
{
    int l = 0;
    for (auto& s : slots)
    {
        if (s->bypassed) continue;
        if (s->builtin) l += s->builtin->getLatencySamples();
        if (s->plugin)  l += s->plugin->getLatencySamples();
    }
    return l;
}

double EffectChain::getTailSeconds() const
{
    double t = 0.0;
    for (auto& s : slots)
    {
        if (s->builtin) t += s->builtin->getTailSeconds();
        if (s->plugin)  t += juce::jmin (10.0, s->plugin->getTailLengthSeconds());
    }
    return juce::jmin (12.0, t);
}

std::unique_ptr<FxSlot> EffectChain::createBuiltinSlot (const juce::String& effectId) const
{
    auto fx = EffectFactory::create (effectId);
    if (fx == nullptr) return {};
    fx->prepare (sampleRate, blockSize);
    auto slot = std::make_unique<FxSlot>();
    slot->id = nextSlotId++;
    slot->builtin = std::move (fx);
    return slot;
}

std::unique_ptr<FxSlot> EffectChain::createPluginSlot (std::unique_ptr<juce::AudioPluginInstance> instance) const
{
    if (instance == nullptr) return {};
    preparePlugin (*instance);
    auto slot = std::make_unique<FxSlot>();
    slot->id = nextSlotId++;
    slot->plugin = std::move (instance);
    return slot;
}

juce::ValueTree EffectChain::toValueTree() const
{
    juce::ValueTree chain ("CHAIN");
    for (auto& s : slots)
    {
        juce::ValueTree slot ("SLOT");
        slot.setProperty ("bypassed", s->bypassed.load(), nullptr);
        if (s->builtin)
        {
            slot.setProperty ("kind", "builtin", nullptr);
            slot.addChild (s->builtin->getState(), -1, nullptr);
        }
        else if (s->plugin)
        {
            slot.setProperty ("kind", "plugin", nullptr);
            if (auto xml = s->plugin->getPluginDescription().createXml())
                slot.setProperty ("description", xml->toString(), nullptr);
            juce::MemoryBlock mb;
            s->plugin->getStateInformation (mb);
            slot.setProperty ("state", mb.toBase64Encoding(), nullptr);
        }
        chain.addChild (slot, -1, nullptr);
    }
    return chain;
}

void EffectChain::fromValueTree (const juce::ValueTree& chain, PluginHost* host)
{
    slots.clear();
    for (auto slotTree : chain)
    {
        std::unique_ptr<FxSlot> slot;
        if (slotTree["kind"].toString() == "builtin")
        {
            auto fxTree = slotTree.getChildWithName ("EFFECT");
            slot = createBuiltinSlot (fxTree["type"].toString());
            if (slot) slot->builtin->setState (fxTree);
        }
        else if (host != nullptr)
        {
            juce::PluginDescription desc;
            if (auto xml = juce::XmlDocument::parse (slotTree["description"].toString()))
                desc.loadFromXml (*xml);
            juce::String err;
            if (auto inst = host->createInstance (desc, sampleRate, blockSize, err))
            {
                juce::MemoryBlock mb;
                mb.fromBase64Encoding (slotTree["state"].toString());
                if (mb.getSize() > 0) inst->setStateInformation (mb.getData(), (int) mb.getSize());
                slot = createPluginSlot (std::move (inst));
            }
            else
            {
                DBG ("Could not load plug-in " << desc.name << ": " << err);
            }
        }
        if (slot)
        {
            slot->bypassed = (bool) slotTree["bypassed"];
            slots.push_back (std::move (slot));
        }
    }
}

} // namespace ethereal
