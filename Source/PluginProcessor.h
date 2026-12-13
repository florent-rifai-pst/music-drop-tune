#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DropShifter.h"
#include "Tuner.h"

class DropTuneProcessor : public juce::AudioProcessor,
                          private juce::AudioProcessorValueTreeState::Listener,
                          private juce::AsyncUpdater
{
public:
    DropTuneProcessor();
    ~DropTuneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Drop Tune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> tunerHz { 0.f }; // fréquence détectée (0 = rien), lue par l'éditeur

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void applyParams();
    void pushDryAndRead (juce::AudioBuffer<float>& io, juce::AudioBuffer<float>* wetIn, float mix);

    DropShifter shifter;
    Tuner tuner;
    std::vector<float> tunerMono;
    std::atomic<float>* pTuner = nullptr;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    std::atomic<float>* pSemi = nullptr; std::atomic<float>* pFine = nullptr;
    std::atomic<float>* pMix = nullptr;  std::atomic<float>* pGrain = nullptr;

    juce::AudioBuffer<float> dryRing;
    int dryPos = 0, dryMask = 0, currentGrain = -1;
    juce::AudioBuffer<float> dryCopy;
    double sampleRateHz = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DropTuneProcessor)
};
