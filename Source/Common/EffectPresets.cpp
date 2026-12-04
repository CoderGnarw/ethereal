#include "EffectPresets.h"

namespace ethereal
{

juce::File EffectPresets::getRootFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("Ethereal").getChildFile ("Presets");
}

juce::File EffectPresets::getFolderFor (const juce::String& effectId)
{
    return getRootFolder().getChildFile (effectId);
}

juce::String EffectPresets::sanitiseName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).substring (0, 64);
}

juce::Array<juce::File> EffectPresets::listUserPresets (const juce::String& effectId)
{
    auto files = getFolderFor (effectId).findChildFiles (juce::File::findFiles, false, "*.etherealfx");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareIgnoreCase (b.getFileNameWithoutExtension()) < 0; });
    return files;
}

bool EffectPresets::save (const EffectBase& fx, const juce::String& name)
{
    const auto clean = sanitiseName (name);
    if (clean.isEmpty()) return false;
    auto folder = getFolderFor (fx.getId());
    if (! folder.createDirectory()) return false;
    auto state = fx.getState();
    state.setProperty ("presetName", name.trim(), nullptr);
    if (auto xml = state.createXml())
        return xml->writeTo (folder.getChildFile (clean + ".etherealfx"));
    return false;
}

bool EffectPresets::load (const juce::File& file, EffectBase& fx)
{
    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid() && state["type"].toString() == fx.getId())
        {
            fx.setState (state);
            return true;
        }
    }
    return false;
}

} // namespace ethereal
