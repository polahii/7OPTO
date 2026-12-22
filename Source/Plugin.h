#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Fet.h"
#include <atomic>

class SevenOptoProcessor : public juce::AudioProcessor
{
public:
    SevenOptoProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                { return true; }
    const juce::String getName() const override    { return "7OPTO"; }
    bool acceptsMidi() const override              { return false; }
    bool producesMidi() const override             { return false; }
    double getTailLengthSeconds() const override   { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override               { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    float value (const char* id) const             { return apvts.getRawParameterValue (id)->load(); }
    void set (const char* id, float realValue);
    void applyPreset (int);

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> vuDb { -60.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    sevenfet::Compressor dsp;
    juce::dsp::Oversampling<float> oversampling { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::AudioBuffer<float> work;
    float vuPower = 0.0f;
    int program = 0, maxBlock = 512;
};
