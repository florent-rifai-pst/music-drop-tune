#pragma once
#include "PluginProcessor.h"

class DropTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DropTuneEditor (DropTuneProcessor&);
    ~DropTuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateStrings();

    DropTuneProcessor& proc;
    juce::Slider semi, fine, mix;
    juce::ComboBox grain;
    juce::ToggleButton bypass { "Bypass" };
    juce::ToggleButton tunerBtn { "Accordeur (coupe la sortie)" };
    juce::Slider ref;
    juce::Label refL;
    float hz = 0.f; juce::String noteTxt = "--"; float cents = 0.f; bool hasNote = false, tunerOn = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tunerA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> refA;
    juce::Label semiL, fineL, mixL, grainL, strings;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> semiA, fineA, mixA;
    std::unique_ptr<CA> grainA;
    std::unique_ptr<BA> bypassA;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DropTuneEditor)
};
