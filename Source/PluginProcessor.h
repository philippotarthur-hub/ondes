#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "OndesEngine.h"

class OndesProcessor : public juce::AudioProcessor
{
public:
    OndesProcessor();
    ~OndesProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Ondes"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Ruban à l'écran (écrit par l'interface, lu par l'audio)
    std::atomic<bool>  uiRubanDown { false };
    std::atomic<float> uiRubanPitch { 60.0f }, uiRubanIntensity { 0.75f };

    // Affichage (écrit par l'audio, lu par l'interface)
    std::atomic<float> shownPitch { 60.0f }, shownLevel { 0.0f };

    static constexpr int rubanLow = 36, rubanHigh = 96;   // do1 → do6

private:
    void pullParams();
    void handleMidi (const juce::MidiMessage&);

    ondes::Engine engine;
    std::vector<float> scratch;
    bool rubanWasDown = false;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OndesProcessor)
};
