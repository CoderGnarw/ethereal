#include "EffectFactory.h"
#include "Effects.h"

namespace ethereal
{

const std::vector<EffectInfo>& EffectFactory::getAll()
{
    static const std::vector<EffectInfo> all {
        { "eq",     "Parametric EQ",   "Tone",     "High-pass, shelves and two bell bands" },
        { "comp",   "Compressor",      "Dynamics", "Smooth feed-forward compressor with soft knee" },
        { "gate",   "Noise Gate",      "Dynamics", "Mutes the signal between phrases" },
        { "deess",  "De-Esser",        "Dynamics", "Tames harsh S and T sounds" },
        { "limit",  "Limiter",         "Dynamics", "Look-ahead brickwall limiter" },
        { "verb",   "Reverb",          "Space",    "Lush 8-line feedback delay network reverb" },
        { "delay",  "Delay",           "Space",    "Stereo / ping-pong echo" },
        { "chorus", "Chorus",          "Modulation","Widening and doubling" },
        { "satur",  "Saturation",      "Colour",   "Tape, tube and fuzz drive (2x oversampled)" },
        { "pitch",  "Pitch Shifter",   "Pitch",    "Shift the voice up or down" },
        { "radio",  "Radio",           "Colour",   "Telephone, AM radio, megaphone, walkie-talkie" },
        { "tune",   "Tune",            "Pitch",    "Automatic pitch correction" },
    };
    return all;
}

const EffectInfo* EffectFactory::find (const juce::String& id)
{
    for (auto& e : getAll())
        if (e.id == id)
            return &e;
    return nullptr;
}

std::unique_ptr<EffectBase> EffectFactory::create (const juce::String& id)
{
    if (id == "eq")     return std::make_unique<EqEffect>();
    if (id == "comp")   return std::make_unique<CompressorEffect>();
    if (id == "gate")   return std::make_unique<GateEffect>();
    if (id == "deess")  return std::make_unique<DeEsserEffect>();
    if (id == "limit")  return std::make_unique<LimiterEffect>();
    if (id == "verb")   return std::make_unique<ReverbEffect>();
    if (id == "delay")  return std::make_unique<DelayEffect>();
    if (id == "chorus") return std::make_unique<ChorusEffect>();
    if (id == "satur")  return std::make_unique<SaturationEffect>();
    if (id == "pitch")  return std::make_unique<PitchShiftEffect>();
    if (id == "radio")  return std::make_unique<RadioEffect>();
    if (id == "tune")   return std::make_unique<TuneEffect>();
    return {};
}

} // namespace ethereal
