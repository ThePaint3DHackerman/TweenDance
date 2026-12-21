#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

namespace
{
constexpr uint32_t kStateMagic   = 0x5457444E; // 'TWDN'
constexpr uint32_t kStateVersion = 2;
std::atomic<int> gInstanceCounter { 0 };
}

TweenDanceAudioProcessor::TweenDanceAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      instanceId (juce::Uuid().toString().replaceCharacter ('-', '_')),
      instanceIndex (gInstanceCounter.fetch_add (1, std::memory_order_relaxed))
{
}

void TweenDanceAudioProcessor::prepareToPlay (double sampleRate, int)
{
    const double cutoffHz = 140.0;
    const double dt = 1.0 / std::max (sampleRate, 8000.0);
    const double rc = 1.0 / (2.0 * juce::MathConstants<double>::pi * cutoffHz);
    lpAlpha = static_cast<float> (dt / (rc + dt));
    lpState = 0.0f;
    kickEnv = 0.0f;
}

bool TweenDanceAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == mainOut;
}

void TweenDanceAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();
    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            aIsPlaying.store (pos->getIsPlaying(), std::memory_order_relaxed);
            if (auto bpm = pos->getBpm())
                aBpm.store (*bpm, std::memory_order_relaxed);
            if (auto ppq = pos->getPpqPosition())
                aPpq.store (*ppq, std::memory_order_relaxed);
            if (auto barStart = pos->getPpqPositionOfLastBarStart())
                aBarStartPpq.store (*barStart, std::memory_order_relaxed);
            if (auto bar = pos->getBarCount())
                aBarCount.store (*bar, std::memory_order_relaxed);
            if (auto sig = pos->getTimeSignature())
            {
                aSigNum.store (sig->numerator, std::memory_order_relaxed);
                aSigDen.store (sig->denominator, std::memory_order_relaxed);
            }
        }
    }

    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();
    if (numChannels > 0 && numSamples > 0)
    {
        double sumSq = 0.0;
        const float* ch0 = buffer.getReadPointer (0);
        const float* ch1 = numChannels > 1 ? buffer.getReadPointer (1) : ch0;

        for (int i = 0; i < numSamples; ++i)
        {
            const float mono = 0.5f * (ch0[i] + ch1[i]);
            sumSq += static_cast<double> (mono) * static_cast<double> (mono);
            lpState += lpAlpha * (mono - lpState);
            const float absLp = std::abs (lpState);
            kickEnv = absLp > kickEnv ? (0.35f * absLp + 0.65f * kickEnv) : (kickEnv * 0.9992f);
        }

        const float rms = static_cast<float> (std::sqrt (sumSq / static_cast<double> (numSamples)));
        aRms.store  (std::min (1.0f, rms * 3.0f),     std::memory_order_relaxed);
        aKick.store (std::min (1.0f, kickEnv * 3.5f), std::memory_order_relaxed);
    }
}

TweenDanceAudioProcessor::TransportSnapshot TweenDanceAudioProcessor::getTransportSnapshot() const
{
    TransportSnapshot s;
    s.isPlaying   = aIsPlaying.load   (std::memory_order_relaxed);
    s.bpm         = aBpm.load         (std::memory_order_relaxed);
    s.ppq         = aPpq.load         (std::memory_order_relaxed);
    s.barStartPpq = aBarStartPpq.load (std::memory_order_relaxed);
    s.barCount    = aBarCount.load    (std::memory_order_relaxed);
    s.timeSigNum  = aSigNum.load      (std::memory_order_relaxed);
    s.timeSigDen  = aSigDen.load      (std::memory_order_relaxed);
    s.rms         = aRms.load         (std::memory_order_relaxed);
    s.kick        = aKick.load        (std::memory_order_relaxed);
    return s;
}

void TweenDanceAudioProcessor::setSavedUiStateJson (const juce::String& jsonText)
{
    const juce::ScopedLock sl (stateLock);
    savedUiStateJson = jsonText;
}

juce::String TweenDanceAudioProcessor::getSavedUiStateJson() const
{
    const juce::ScopedLock sl (stateLock);
    return savedUiStateJson;
}

void TweenDanceAudioProcessor::setSavedCustomDancesJson (const juce::String& jsonText)
{
    const juce::ScopedLock sl (stateLock);
    savedCustomDancesJson = jsonText.isNotEmpty() ? jsonText : "[]";
}

juce::String TweenDanceAudioProcessor::getSavedCustomDancesJson() const
{
    const juce::ScopedLock sl (stateLock);
    return savedCustomDancesJson;
}

void TweenDanceAudioProcessor::setSavedCustomGlb (const juce::String& fileName, const juce::MemoryBlock& bytes)
{
    const juce::ScopedLock sl (stateLock);
    savedCustomGlbName = fileName;
    savedCustomGlbBytes = bytes;
}

void TweenDanceAudioProcessor::clearSavedCustomGlb()
{
    const juce::ScopedLock sl (stateLock);
    savedCustomGlbName.clear();
    savedCustomGlbBytes.reset();
}

bool TweenDanceAudioProcessor::hasSavedCustomGlb() const
{
    const juce::ScopedLock sl (stateLock);
    return savedCustomGlbBytes.getSize() > 0;
}

juce::String TweenDanceAudioProcessor::getSavedCustomGlbName() const
{
    const juce::ScopedLock sl (stateLock);
    return savedCustomGlbName;
}

juce::MemoryBlock TweenDanceAudioProcessor::getSavedCustomGlbBytes() const
{
    const juce::ScopedLock sl (stateLock);
    return savedCustomGlbBytes;
}

void TweenDanceAudioProcessor::setSavedOverlayCenter (int x, int y)
{
    const juce::ScopedLock sl (stateLock);
    hasOverlayCenter = true;
    savedOverlayX = x;
    savedOverlayY = y;
}

bool TweenDanceAudioProcessor::getSavedOverlayCenter (int& outX, int& outY) const
{
    const juce::ScopedLock sl (stateLock);
    if (! hasOverlayCenter)
        return false;
    outX = savedOverlayX;
    outY = savedOverlayY;
    return true;
}

void TweenDanceAudioProcessor::clearSavedOverlayCenter()
{
    const juce::ScopedLock sl (stateLock);
    hasOverlayCenter = false;
}

void TweenDanceAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const juce::ScopedLock sl (stateLock);
    juce::MemoryOutputStream out (destData, false);
    out.writeInt (static_cast<int> (kStateMagic));
    out.writeInt (static_cast<int> (kStateVersion));
    out.writeString (savedUiStateJson);
    out.writeString (savedCustomDancesJson);
    out.writeString (savedCustomGlbName);
    out.writeInt64 (static_cast<int64_t> (savedCustomGlbBytes.getSize()));
    if (savedCustomGlbBytes.getSize() > 0)
        out.write (savedCustomGlbBytes.getData(), savedCustomGlbBytes.getSize());
    out.writeBool (hasOverlayCenter);
    out.writeInt (savedOverlayX);
    out.writeInt (savedOverlayY);
}

void TweenDanceAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes < 8)
        return;

    juce::MemoryInputStream in (data, static_cast<size_t> (sizeInBytes), false);
    const auto magic = static_cast<uint32_t> (in.readInt());
    const auto version = static_cast<uint32_t> (in.readInt());
    if (magic != kStateMagic || (version != 1 && version != kStateVersion))
        return;

    const auto uiJson     = in.readString();
    const auto dancesJson = in.readString();
    const auto glbName    = in.readString();
    const auto glbSize    = in.readInt64();

    juce::MemoryBlock glbBytes;
    if (glbSize > 0 && glbSize <= 64 * 1024 * 1024 && in.getNumBytesRemaining() >= glbSize)
    {
        glbBytes.setSize (static_cast<size_t> (glbSize));
        in.read (glbBytes.getData(), static_cast<int> (glbSize));
    }

    bool hasPos = false;
    int px = 0, py = 0;
    if (version >= 2 && in.getNumBytesRemaining() >= 9)
    {
        hasPos = in.readBool();
        px = in.readInt();
        py = in.readInt();
    }

    const juce::ScopedLock sl (stateLock);
    savedUiStateJson      = uiJson;
    savedCustomDancesJson = dancesJson.isNotEmpty() ? dancesJson : "[]";
    savedCustomGlbName    = glbName;
    savedCustomGlbBytes   = std::move (glbBytes);
    hasOverlayCenter      = hasPos;
    savedOverlayX         = px;
    savedOverlayY         = py;
}

juce::AudioProcessorEditor* TweenDanceAudioProcessor::createEditor()
{
    return new TweenDanceAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TweenDanceAudioProcessor();
}
