#pragma once
#include "ThemePalette.h"

#include <JuceHeader.h>
#include "VortexSequencer.h"
#include "VortexExpansion.h"
#include "FxLevelPins.h"
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

class VortexAudioProcessor final : public juce::AudioProcessor,
                                   private juce::Timer
{
public:
    VortexAudioProcessor();
    ~VortexAudioProcessor() override
    {
        midiCaptureEnabled.store(false, std::memory_order_release);
        stopTimer();
    }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return parameters.getParameter("bypass");
    }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // GUI zoom belongs to the DAW instance, never to effect presets.
    void setInstanceZoom(int percent) noexcept
    {
        instanceZoomPercent.store(juce::jlimit(75, 300, percent),
                                  std::memory_order_relaxed);
    }
    int getInstanceZoom() const noexcept
    {
        return instanceZoomPercent.load(std::memory_order_relaxed);
    }

    // Global HSL default is independent of presets; lock is DAW-instance state.
    std::array<float, 3> getColourDefaults() const noexcept
    {
        return { defaultHue.load(std::memory_order_relaxed),
                 defaultSaturation.load(std::memory_order_relaxed),
                 defaultLuminance.load(std::memory_order_relaxed) };
    }
    bool isColourLocked() const noexcept
    {
        return hasColourDefault.load(std::memory_order_relaxed)
            && colourLocked.load(std::memory_order_relaxed);
    }
    bool hasSavedColourDefault() const noexcept
    {
        return hasColourDefault.load(std::memory_order_relaxed);
    }
    void setColourLocked(bool locked) noexcept
    {
        colourLocked.store(locked, std::memory_order_relaxed);
    }
    void storeColourDefaults(float hue, float saturation, float luminance);

    // Same persistent CC-learn contract as Transform v1.43.25.
    // The audio callback captures only 3-byte CC messages into atomics.
    // Learning, parameter notifications and sequence disk I/O are on the
    // message thread, independent of whether the editor is open.
    bool isMidiLearnTarget(const juce::String& id) const;
    void nudgeSequencerPattern(bool gates, int displacement);
    void armMidiLearn(const juce::String& id);
    void cancelMidiLearn();
    void clearMidiLearn(const juce::String& id);
    int getMidiLearnCC(const juce::String& id) const;
    juce::String getArmedMidiLearn() const
    {
        const juce::ScopedLock lock(midiStateLock);
        return midiArmedId;
    }
    int getMidiWaveformIndex() const noexcept
    {
        return selectedWaveformIndex.load(std::memory_order_relaxed);
    }
    int getMidiUserIndex() const noexcept
    {
        return selectedUserIndex.load(std::memory_order_relaxed);
    }
    void selectWaveform(int index);
    bool selectUserSequence(int index);
    void refreshUserSequences();

    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();
    static juce::File getDataDirectory();
    static juce::File getSettingsDirectory();
    templateTheme::Palette& componentPalette() noexcept { return componentColours; }
    juce::File& componentThemeFile() noexcept { return associatedThemeFile; }
    const juce::File& componentThemeSettings() const noexcept { return themeSettings; }
    static juce::File getPresetsDirectory();
    static juce::File getSequencesDirectory();
    juce::Result savePresetToFile(const juce::File&);
    juce::Result loadPresetFromFile(const juce::File&);
    juce::File getCurrentPresetFile() const;
    vortex::levelPins::Packed getLevelPins() const noexcept
    {
        return levelPins.load(std::memory_order_relaxed);
    }
    void setLevelPins(vortex::levelPins::Packed packed) noexcept
    {
        levelPins.store(vortex::levelPins::sanitise(packed), std::memory_order_relaxed);
    }
    std::optional<float> getSavedParameterValue(
        const juce::String& parameterId) const;
    int getActiveSequencerStep() const noexcept
    {
        return activeSequencerStep.load(std::memory_order_relaxed);
    }
    std::optional<float> getSequencerAnimatedNormalised(
        const juce::String& parameterId) const noexcept;
    std::array<float, 4> getPhaserSweepDisplay() const noexcept
    {
        return { phaserDisplayHz[0].load(std::memory_order_relaxed),
                 phaserDisplayHz[1].load(std::memory_order_relaxed),
                 phaserDisplayMinimumHz.load(std::memory_order_relaxed),
                 phaserDisplayMaximumHz.load(std::memory_order_relaxed) };
    }
    // Chorus red sweep boundaries and legacy extrema, published once per block.
    std::array<float, 4> getChorusSweepDisplay() const noexcept
    {
        return { chorusDisplayMs[0].load(std::memory_order_relaxed),
                 chorusDisplayMs[1].load(std::memory_order_relaxed),
                 chorusDisplayMinimumMs.load(std::memory_order_relaxed),
                 chorusDisplayMaximumMs.load(std::memory_order_relaxed) };
    }
    // One live marker per active Chorus voice. Stereo voices use the mean
    // of their actual L/R tap delay times; no extra DSP reads are performed.
    std::array<float, 8> getChorusVoiceDisplayMs() const noexcept
    {
        std::array<float, 8> values {};
        for (size_t voice = 0; voice < values.size(); ++voice)
            values[voice] = chorusVoiceDisplayMs[voice].load(
                std::memory_order_relaxed);
        return values;
    }
    int getChorusDisplayVoiceCount() const noexcept
    {
        return chorusVoiceDisplayCount.load(std::memory_order_relaxed);
    }
    std::array<float, 4> getFlangerSweepDisplay() const noexcept
    {
        return { flangerDisplayMs[0].load(std::memory_order_relaxed),
                 flangerDisplayMs[1].load(std::memory_order_relaxed),
                 flangerDisplayMinimumMs.load(std::memory_order_relaxed),
                 flangerDisplayMaximumMs.load(std::memory_order_relaxed) };
    }
    // Doubler markers show the current minimum/maximum active voice timing;
    // the red span also includes the two heads of timing/detune crossfades.
    std::array<float, 4> getDoublerSweepDisplay() const noexcept
    {
        return { doublerDisplayMs[0].load(std::memory_order_relaxed),
                 doublerDisplayMs[1].load(std::memory_order_relaxed),
                 doublerDisplayMinimumMs.load(std::memory_order_relaxed),
                 doublerDisplayMaximumMs.load(std::memory_order_relaxed) };
    }

    vortex::expansion::Guide getExpansionGuide(int engine) const noexcept
    {
        vortex::expansion::Guide result;
        if (engine < 0 || engine >= vortex::expansion::engineCount) return result;
        const auto& src = expansionGuideDisplay[static_cast<size_t>(engine)];
        result.count = src.count.load(std::memory_order_relaxed);
        result.low = src.low.load(std::memory_order_relaxed);
        result.high = src.high.load(std::memory_order_relaxed);
        for (size_t i=0; i<result.position.size(); ++i)
            result.position[i] = src.position[i].load(std::memory_order_relaxed);
        return result;
    }
private:
    templateTheme::Palette componentColours = templateTheme::factoryPalette();
    juce::File associatedThemeFile, themeSettings;
    static constexpr int stateSchemaVersion = 9;
    std::atomic<vortex::levelPins::Packed> levelPins { 0 };
    static constexpr int channelCount = 2;
    static constexpr int maxPhaserStages = 12;
    using LinearSmoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    struct ParameterPointers
    {
        std::atomic<float>* chorusRate = nullptr;
        std::atomic<float>* chorusDepth = nullptr;
        std::atomic<float>* chorusVoices = nullptr;
        std::atomic<float>* chorusLfoShape = nullptr;
        std::atomic<float>* chorusFeedback = nullptr;
        std::atomic<float>* chorusPreDelay = nullptr;
        std::atomic<float>* chorusWidth = nullptr;
        std::atomic<float>* chorusEnabled = nullptr;
        std::atomic<float>* phaserEnabled = nullptr;
        std::atomic<float>* flangerEnabled = nullptr;
        std::atomic<float>* doublerEnabled = nullptr;
        std::array<std::atomic<float>*, 4> effectLevels {};
        std::atomic<float>* doublerVoices = nullptr;
        std::atomic<float>* doublerPitchDepth = nullptr;
        std::atomic<float>* doublerPitchRate = nullptr;
        std::atomic<float>* doublerTiming = nullptr;
        std::atomic<float>* phaserRate = nullptr;
        std::atomic<float>* phaserDepth = nullptr;
        std::atomic<float>* phaserStages = nullptr;
        std::atomic<float>* phaserCenter = nullptr;
        std::atomic<float>* phaserFeedback = nullptr;
        std::atomic<float>* phaserStereo = nullptr;
        std::atomic<float>* phaserLfoShape = nullptr;
        std::atomic<float>* flangerRate = nullptr;
        std::atomic<float>* flangerDepth = nullptr;
        std::atomic<float>* flangerFeedback = nullptr;
        std::atomic<float>* flangerPhase = nullptr;
        std::atomic<float>* flangerOffset = nullptr;
        std::atomic<float>* flangerShape = nullptr;
        std::atomic<float>* flangerTone = nullptr;
        std::atomic<float>* doublerTightness = nullptr;
        std::atomic<float>* doublerDetune = nullptr;
        std::atomic<float>* doublerSpread = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* sequencerEnabled = nullptr;
        std::atomic<float>* sequencerHostSync = nullptr;
        std::atomic<float>* sequencerRate = nullptr;
        std::atomic<float>* sequencerStart = nullptr;
        std::atomic<float>* sequencerEnd = nullptr;
        std::atomic<float>* sequencerDirection = nullptr;
        std::atomic<float>* sequencerBipolar = nullptr;
        std::atomic<float>* sequencerUnipolarNegative = nullptr;
        std::atomic<float>* sequencerAttack = nullptr;
        std::atomic<float>* sequencerRelease = nullptr;
        std::atomic<float>* sequencerPeak = nullptr;
        std::atomic<float>* sequencerMove = nullptr;
        std::atomic<float>* sequencerGateShortLength = nullptr;
        std::atomic<float>* sequencerGateLongLength = nullptr;
        std::atomic<float>* sequencerGateMode = nullptr;
        std::array<std::atomic<float>*, vortex::sequencer::stepCount>
            sequencerSteps {};
        std::array<std::atomic<float>*, vortex::sequencer::stepCount>
            sequencerGateSteps {};
        std::array<std::atomic<float>*, vortex::sequencer::targetSlotCount>
            sequencerTargets {};
        std::array<std::atomic<float>*, vortex::sequencer::targetSlotCount>
            sequencerTargetEnabled {};
        std::array<std::atomic<float>*, vortex::sequencer::targetSlotCount>
            sequencerTargetDepth {};
    } raw;

    void timerCallback() override;
    void captureMidiCC(const juce::MidiBuffer&) noexcept;
    void updateMidiCapture();
    void writeMidiMappingsToState(juce::ValueTree&) const;
    void restoreMidiMappingsFromState(juce::ValueTree&);
    void notifyMidiMappingChanged();
    void applyMidiLearnValue(const juce::String&, int value);
    void setMidiParameterActual(juce::RangedAudioParameter*, float);
    void bindParameterPointers();
    void setSavedParameterState(const juce::ValueTree&);
    static float load(const std::atomic<float>*) noexcept;
    bool isSequencerTargetAssigned(int targetChoice) const noexcept;
    float sequencerTargetDepth(int targetChoice) const noexcept;
    float sequencerModulatedValue(int targetChoice, float baseValue,
        float canonicalSequenceValue, bool bipolar, bool unipolarNegative,
        juce::RangedAudioParameter* valueParameter = nullptr) const noexcept;
    static float sanitiseSample(float, float) noexcept;
    void resetEffectState() noexcept;
    float readDelay(const std::vector<float>& line, int writeIndex, float delaySamples) const noexcept;

    std::atomic<int> activeSequencerStep { -1 };
    double sequencerFreePhase = 0.0;
    int sequencerHeldNotes = 0;
    bool sequencerOnceRunning = false;
    float previousSequencerCanonical = 1.0f;
    float sequencerGateGain = 1.0f;
    std::array<juce::RangedAudioParameter*, vortex::sequencer::targets.size()>
        sequencerTargetParameters {};
    mutable std::array<std::atomic<float>, vortex::sequencer::targets.size()>
        sequencerAnimatedNormalised {};

    double currentSampleRate = 44100.0;
    LinearSmoother mixValue, outputGainValue, bypassValue;
    std::array<LinearSmoother, 4> effectLevelValues {};
    LinearSmoother chorusLfoShapeValue, chorusRateValue, chorusDepthValue, chorusFeedbackValue,
        chorusPreDelayValue, chorusWidthValue, phaserRateValue, phaserDepthValue, phaserStagesValue,
        phaserCenterValue, phaserFeedbackValue, phaserStereoValue, phaserLfoShapeValue,
        flangerRateValue, flangerDepthValue, flangerFeedbackValue,
        flangerPhaseValue, flangerOffsetValue, flangerShapeValue,
        flangerToneValue,
        doublerTightnessValue, doublerDetuneValue, doublerSpreadValue,
        doublerPitchDepthValue, doublerPitchRateValue, doublerTimingValue;
    std::array<LinearSmoother, 8> chorusVoiceGain {};
    std::array<LinearSmoother, 8> doublerVoiceGain {};
    std::array<LinearSmoother, 4> effectEnabledValues {};
    struct ExpansionParameters
    {
        std::array<std::atomic<float>*, vortex::expansion::controlCount> controls {};
        std::atomic<float>* enabled = nullptr;
        std::array<LinearSmoother, vortex::expansion::controlCount> smoothed {};
        LinearSmoother gain;
    };
    struct ExpansionGuideDisplay
    {
        std::array<std::atomic<float>, 8> position {};
        std::atomic<float> low { 0.0f }, high { 1.0f };
        std::atomic<int> count { 0 };
    };
    std::array<ExpansionParameters, vortex::expansion::engineCount> expansionParameters {};
    std::array<ExpansionGuideDisplay, vortex::expansion::engineCount> expansionGuideDisplay {};
    vortex::expansion::Bank expansionBank;
    std::array<std::vector<float>, channelCount> chorusDelay, flangerDelay, doublerDelay;
    // Table is built only in prepareToPlay. Linear interpolation differs from
    // the original all-pass coefficient by less than floating-point precision
    // over the permitted sweep, avoiding twelve tan() calls per stereo sample.
    static constexpr int phaserCoefficientTableSize = 16384;
    std::array<float, phaserCoefficientTableSize + 1> phaserCoefficientTable {};
    // Shared 65,536-step sine/rounded-square lookups prepared outside the
    // audio callback. Interpolation minimises waveform approximation error.
    static constexpr int modulationSineTableSize = 65536;
    std::array<float, modulationSineTableSize + 1> modulationSineTable {};
    std::array<float, modulationSineTableSize + 1> modulationRoundedSquareTable {};
    std::array<float, maxPhaserStages / 2> phaserPoleRatios {};
    float phaserCoefficientTableScale = 0.0f;
    std::array<std::array<float, maxPhaserStages>, channelCount> phaserState {};
    // Inactive filter states are cleared once after their wet fade reaches zero.
    bool phaserProcessingLastSample = false, flangerProcessingLastSample = false;
    std::array<std::atomic<float>, channelCount> phaserDisplayHz {};
    std::atomic<float> phaserDisplayMinimumHz { 0.0f };
    std::atomic<float> phaserDisplayMaximumHz { 0.0f };
    std::array<std::atomic<float>, channelCount> chorusDisplayMs {}, flangerDisplayMs {};
    std::array<std::atomic<float>, 8> chorusVoiceDisplayMs {};
    std::atomic<int> chorusVoiceDisplayCount { 0 };
    std::atomic<float> chorusDisplayMinimumMs { 0.0f }, chorusDisplayMaximumMs { 0.0f };
    std::atomic<float> flangerDisplayMinimumMs { 0.0f }, flangerDisplayMaximumMs { 0.0f };
    std::array<std::atomic<float>, 2> doublerDisplayMs {};
    std::atomic<float> doublerDisplayMinimumMs { 0.0f }, doublerDisplayMaximumMs { 0.0f };
    std::array<float, channelCount> flangerToneState {}, flangerToneSecondState {};
    std::array<float, channelCount> phaserFeedbackSample {}, flangerFeedbackSample {},
        chorusFeedbackSample {};
    int chorusWriteIndex = 0, flangerWriteIndex = 0, doublerWriteIndex = 0;
    std::array<double, 8> chorusVoicePhases {};
    std::array<std::uint32_t, 8> chorusRandomSeeds {};
    std::array<float, 8> chorusRandomCurrent {}, chorusRandomNext {},
        chorusRandomFuture {};
    std::array<std::array<float, 8>, channelCount> chorusWaveSmoothed {};
    // Flanger has its own deterministic Random LFO and smooth delay read heads.
    std::uint32_t flangerRandomSeed = 0;
    float flangerRandomCurrent = 0.0f, flangerRandomNext = 0.0f,
        flangerRandomFuture = 0.0f;
    std::array<float, channelCount> flangerWaveSmoothed {};
    // Phaser uses the same smoothed wave choices, with its own random cycle.
    std::uint32_t phaserRandomSeed = 0;
    float phaserRandomCurrent = 0.0f, phaserRandomNext = 0.0f,
        phaserRandomFuture = 0.0f;
    std::array<float, channelCount> phaserWaveSmoothed {};
    float chorusWaveSmoothingAlpha = 1.0f;
    double phaserPhase = 0.0, flangerPhase = 0.0;
    // Eight persistent, independent modulation clocks; no voice-count retuning.
    std::array<double, 8> doublerVoicePitchPhases {}, doublerVoiceDriftPhases {},
        doublerVoiceDetunePhases {};
    // Two static delay heads crossfade when Timing or Tightness changes.
    // This avoids the dramatic Doppler sweep of directly moving an 800 ms tap.
    float doublerBaseFromMs = 0.0f, doublerBaseToMs = 0.0f;
    float doublerBaseFade = 1.0f;
    mutable juce::CriticalSection savedParameterStateLock;
    juce::ValueTree savedParameterState;
    std::atomic<bool> pendingProcessingReset { false };
    static constexpr int midiCCCount = 120; // Do not map channel-mode 120-127.
    std::array<std::atomic<std::uint64_t>, midiCCCount> midiIncoming {};
    std::array<std::atomic<int>, midiCCCount> midiFirstValue {};
    std::array<std::uint64_t, midiCCCount> midiConsumed {};
    mutable juce::CriticalSection midiStateLock;
    std::array<juce::String, midiCCCount> midiMapping {};
    std::atomic<unsigned int> midiCaptureGeneration { 0 };
    std::atomic<unsigned int> midiCaptureAcknowledged { 0 };
    std::atomic<std::uint64_t> midiLatest { 0 };
    std::atomic<bool> midiCaptureEnabled { false };
    std::uint64_t midiSerial = 0; // Audio callback only.
    std::uint64_t midiArmAfter = 0, midiLastDrained = 0;
    juce::String midiArmedId;
    juce::Array<juce::File> userSequenceFiles;
    juce::uint32 userSequenceRefreshTime = 0;
    std::atomic<int> selectedWaveformIndex { -1 }, selectedUserIndex { -1 };
    juce::String selectedUserSequencePath;

    std::atomic<int> instanceZoomPercent { -1 };
    std::atomic<bool> colourLocked { false };
    std::atomic<bool> hasColourDefault { false };
    std::atomic<float> defaultHue { 0.5f }, defaultSaturation { 0.5f },
                       defaultLuminance { 0.5f };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VortexAudioProcessor)
};
