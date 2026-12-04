#pragma once

#include "EditorState.h"
#include "App/AudioEngine.h"
#include <juce_dsp/juce_dsp.h>

namespace ethereal
{

/** Real-time spectrum analyzer of the master output. */
class SpectrumAnalyzer : public juce::Component
{
public:
    explicit SpectrumAnalyzer (AudioEngine&);
    void tick();
    void paint (juce::Graphics&) override;

private:
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    AudioEngine& engine;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ring = std::vector<float> (fftSize, 0.0f);
    std::vector<float> fftData = std::vector<float> (fftSize * 2, 0.0f);
    std::vector<float> readBuf = std::vector<float> (16384, 0.0f);
    std::vector<float> levels = std::vector<float> (fftSize / 2, -100.0f);
    std::vector<float> peaks = std::vector<float> (fftSize / 2, -100.0f);
    int ringPos = 0;
    bool active = false;
};

/** Right-hand column: analyzer, loudness (LUFS), master meters and volume. */
class MasterPanel : public juce::Component, private juce::Timer
{
public:
    MasterPanel (Project&, AudioEngine&);
    ~MasterPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

    std::function<void()> onMasterFx;

private:
    void timerCallback() override;

    Project& project;
    AudioEngine& engine;
    SpectrumAnalyzer analyzer;
    juce::Slider masterVolume;
    juce::TextButton resetLufs { "Reset" };
    juce::ComboBox targetBox;
    IconButton fxButton { "Master bus effects", Icon::Fx, "Master FX" };

    juce::Rectangle<int> lufsArea, meterArea;
    float levelL = 0.0f, levelR = 0.0f, holdL = 0.0f, holdR = 0.0f;
    int holdTimer = 0;
    bool clipped = false;
};

} // namespace ethereal
