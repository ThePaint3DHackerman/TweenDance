#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

class TweenDanceAudioProcessor : public juce::AudioProcessor
{
public:
    TweenDanceAudioProcessor();
    ~TweenDanceAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    struct TransportSnapshot
    {
        bool isPlaying = false;
        double bpm = 128.0;
        double ppq = 0.0;
        double barStartPpq = 0.0;
        int64_t barCount = 0;
        int timeSigNum = 4;
        int timeSigDen = 4;
        float rms = 0.0f;
        float kick = 0.0f;
    };

    TransportSnapshot getTransportSnapshot() const;

    const juce::String& getInstanceId() const noexcept { return instanceId; }
    int getInstanceIndex() const noexcept { return instanceIndex; }

    void setSavedUiStateJson (const juce::String& jsonText);
    juce::String getSavedUiStateJson() const;

    void setSavedCustomDancesJson (const juce::String& jsonText);
    juce::String getSavedCustomDancesJson() const;

    void setSavedCustomGlb (const juce::String& fileName, const juce::MemoryBlock& bytes);
    void clearSavedCustomGlb();
    bool hasSavedCustomGlb() const;
    juce::String getSavedCustomGlbName() const;
    juce::MemoryBlock getSavedCustomGlbBytes() const;

    void setSavedOverlayCenter (int x, int y);
    bool getSavedOverlayCenter (int& outX, int& outY) const;
    void clearSavedOverlayCenter();

private:
    const juce::String instanceId;
    const int instanceIndex;

    std::atomic<bool>    aIsPlaying   { false };
    std::atomic<double>  aBpm         { 128.0 };
    std::atomic<double>  aPpq         { 0.0 };
    std::atomic<double>  aBarStartPpq { 0.0 };
    std::atomic<int64_t> aBarCount    { 0 };
    std::atomic<int>     aSigNum      { 4 };
    std::atomic<int>     aSigDen      { 4 };
    std::atomic<float>   aRms         { 0.0f };
    std::atomic<float>   aKick        { 0.0f };

    float lpState = 0.0f;
    float lpAlpha = 0.05f;
    float kickEnv = 0.0f;

    mutable juce::CriticalSection stateLock;
    juce::String savedUiStateJson;
    juce::String savedCustomDancesJson { "[]" };
    juce::String savedCustomGlbName;
    juce::MemoryBlock savedCustomGlbBytes;
    bool hasOverlayCenter = false;
    int savedOverlayX = 0;
    int savedOverlayY = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TweenDanceAudioProcessor)
};
