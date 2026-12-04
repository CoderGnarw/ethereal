#include "ChainPresets.h"
#include "DSP/EffectFactory.h"

namespace ethereal::chainpresets
{

const std::vector<ChainPreset>& factory()
{
    static const std::vector<ChainPreset> presets {
        { "Podcast Voice", "Clean, upfront and consistent spoken word",
          { { "gate", "Voice Gate" }, { "eq", "Voice Clarity" }, { "comp", "Podcast Voice" }, { "deess", "Gentle" }, { "limit", "Podcast Loud" } } },
        { "Radio Host", "Warm, dense broadcast sound",
          { { "eq", "Warm Broadcast" }, { "comp", "Radio Punch" }, { "deess", "Male Voice" }, { "satur", "Subtle Warmth" }, { "limit", "Safety (-1 dB)" } } },
        { "Stream Ready", "Tight gate and loud, clear voice for streaming",
          { { "gate", "Tight Podcast" }, { "eq", "Voice Clarity" }, { "comp", "Podcast Voice" }, { "deess", "Gentle" }, { "limit", "Streaming Master" } } },
        { "Audiobook Narrator", "Natural, intimate and even",
          { { "gate", "Gentle Room Tamer" }, { "eq", "De-Mud" }, { "comp", "Gentle Leveler" }, { "deess", "Gentle" }, { "limit", "Safety (-1 dB)" } } },
        { "Warm Vocal", "Smooth singing vocal with plate and slapback",
          { { "eq", "De-Mud" }, { "comp", "Vocal Glue" }, { "deess", "Gentle" }, { "delay", "Slapback" }, { "verb", "Studio Plate" } } },
        { "Pop Vocal (Tuned)", "Polished, pitch-corrected modern vocal",
          { { "tune", "Pop Polish" }, { "eq", "Air & Presence" }, { "comp", "Vocal Glue" }, { "deess", "Female Voice" }, { "chorus", "Subtle Width" }, { "verb", "Vocal Room" } } },
        { "Hard Tune", "Robotic pitch-correction effect",
          { { "tune", "Hard Tune (Robot)" }, { "eq", "Air & Presence" }, { "comp", "Vocal Glue" }, { "delay", "Ping-Pong Eighths" }, { "verb", "Vocal Room" } } },
        { "Ethereal Dream", "Wide, floating, ambient voice",
          { { "eq", "Air & Presence" }, { "chorus", "Lush 80s" }, { "delay", "Distant Voice" }, { "verb", "Ethereal Wash" } } },
        { "Cathedral", "Huge sacred space",
          { { "eq", "Air & Presence" }, { "chorus", "Vocal Double" }, { "verb", "Cathedral" } } },
        { "Telephone Call", "Narrow band phone voice",
          { { "radio", "Telephone" }, { "comp", "Radio Punch" } } },
        { "Megaphone", "Distorted bullhorn",
          { { "radio", "Megaphone" }, { "verb", "Small Booth" } } },
        { "Monster", "Deep, gritty creature voice",
          { { "pitch", "Octave Down (Monster)" }, { "satur", "Gritty" }, { "eq", "Warm Broadcast" }, { "verb", "Small Booth" } } },
    };
    return presets;
}

static void swapChain (EffectChain& chain, Project& project, std::vector<std::unique_ptr<FxSlot>> newSlots)
{
    std::vector<std::unique_ptr<FxSlot>> old;
    {
        const juce::ScopedLock sl (project.lock);
        old = std::move (chain.slots);
        chain.slots = std::move (newSlots);
    }
    old.clear();
    project.changed();
}

void apply (const ChainPreset& preset, EffectChain& chain, Project& project)
{
    std::vector<std::unique_ptr<FxSlot>> slots;
    for (auto& [id, presetName] : preset.effects)
    {
        auto slot = chain.createBuiltinSlot (id);
        if (slot == nullptr) continue;
        for (auto& p : slot->builtin->getFactoryPresets())
            if (p.name == presetName)
                slot->builtin->applyPreset (p);
        slots.push_back (std::move (slot));
    }
    swapChain (chain, project, std::move (slots));
}

void applyState (const juce::ValueTree& state, EffectChain& chain, Project& project, PluginHost* host)
{
    EffectChain temp;
    temp.prepare (chain.getSampleRate(), chain.getBlockSize());
    temp.fromValueTree (state, host);
    swapChain (chain, project, std::move (temp.slots));
}

juce::File userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("Ethereal").getChildFile ("Chains");
}

juce::Array<juce::File> listUser()
{
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.etherealchain");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    return files;
}

bool saveUser (const EffectChain& chain, const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    userFolder().createDirectory();
    if (auto xml = chain.toValueTree().createXml())
        return xml->writeTo (userFolder().getChildFile (clean + ".etherealchain"));
    return false;
}

juce::ValueTree loadUser (const juce::File& f)
{
    if (auto xml = juce::XmlDocument::parse (f))
        return juce::ValueTree::fromXml (*xml);
    return {};
}

} // namespace ethereal::chainpresets
