#pragma once
#include "SharedThemeStore.h"

#include <JuceHeader.h>
#include "VortexSequencer.h"
#include "VortexExpansion.h"
#include "VortexChorus2.h"
#include "FxLevelPins.h"
#include "SequencerTrigger.h"
#include "TemplateEnvelope.h"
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
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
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

    // FX page is instance UI state, not an automatable sound parameter.
    // The processor survives hosts closing/recreating the editor on focus loss.
    static constexpr int effectPageCount = 1 + (vortex::expansion::engineCount + 3) / 4;
    void setInstanceEffectPage(int page, bool notifyHost = true)
    {
        if (page < 0 || page >= effectPageCount)
            return;
        const int previous = instanceEffectPage.exchange(page, std::memory_order_relaxed);
        if (notifyHost && previous != page)
            updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    }
    int getInstanceEffectPage() const noexcept
    {
        return instanceEffectPage.load(std::memory_order_relaxed);
    }

    // Instance-only UI flags: bit 0 = open, bit 1 = ENV, bits 2–3 = bank.
    int getEditorLowerPanelState() const noexcept { return editorLowerPanelState.load(std::memory_order_relaxed); }
    void setEditorLowerPanelState(int state) noexcept
    {
        if (state >= 0 && state < 4 * vortex::sequencer::bankCount)
            editorLowerPanelState.store(state, std::memory_order_relaxed);
    }
    bool isMidiLearnTarget(const juce::String& id) const;
    void nudgeSequencerPattern(bool gates, int displacement, int bank = 0);
    static juce::Array<juce::File> listUserSequences();
    int getSelectedWaveform(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedWaveforms[static_cast<size_t>(bank)]; }
    juce::File getSelectedUserSequence(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedUserSequences[static_cast<size_t>(bank)]; }
    void selectWaveform(int index, bool force = false, int bank = 0);
    bool selectUserSequence(const juce::File&, bool force = false, int bank = 0);
    void armMidiLearn(const juce::String& id);
    void cancelMidiLearn();
    void clearMidiLearn(const juce::String& id);
    int getMidiLearnCC(const juce::String& id) const;
    juce::String getArmedMidiLearn() const
    {
        const juce::ScopedLock lock(midiStateLock);
        return midiArmedId;
    }
    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();
    static juce::File getDataDirectory();
    static juce::File getSettingsDirectory();
    // Global live theme, shared by every editor, independent of host/preset state.
    templateTheme::Palette& componentPalette() noexcept { return sharedTheme().palette; }
    juce::File& componentThemeFile() noexcept { return sharedTheme().association; }
    const juce::File& componentThemeSettings() const noexcept { return sharedTheme().settings; }
    void componentThemeChanged() { sharedTheme().changed(); }
    void flushComponentTheme() { sharedTheme().flush(); }
    void serviceComponentTheme(bool forcePoll=false) { sharedTheme().service(forcePoll); }
    std::uint64_t componentThemeRevision() const noexcept { return sharedTheme().revision(); }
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
    struct SequencerDisplaySteps { int sequence; int gate; };
    SequencerDisplaySteps getSequencerDisplaySteps(int bank) const noexcept
    {
        const auto snapshot = sequencerDisplaySteps.load(std::memory_order_relaxed);
        return { static_cast<int>((snapshot >> (6 * bank)) & 63u) - 1,
                 static_cast<int>((snapshot >> 18) & 63u) - 1 };
    }
    int assignedSequencerBank(int targetChoice) const noexcept;
    dca::targetOwnership::DropPlan planSequencerTargetDrop(int targetChoice, int bank) const noexcept;
    bool commitSequencerTargetDrop(int targetChoice, int bank, dca::targetOwnership::Location expectedOwner);
    void randomiseSequencerTargets(int bank);
    void removeSequencerTarget(int bank, int slot);
    bool addEnvelopeTarget(int choice);
    void removeEnvelopeTarget(int slot);
    bool isEnvelopeTargetAssigned(int choice) const noexcept;
    juce::Colour envelopeColour() const noexcept { return templateTheme::colour(sharedTheme().palette, templateTheme::envelopeTrace); }
    std::array<std::uint32_t, templatefx::envelope::historySize> envelopeDisplay() const noexcept;
    bool isEnvelopeEffective() const noexcept
    {
        const auto stamp=lastProcessBlockMs.load(std::memory_order_relaxed);
        return !lastCallbackWasBypassed.load(std::memory_order_relaxed) && envEffective.load(std::memory_order_relaxed) && stamp!=0
            && juce::Time::getMillisecondCounter()-stamp<=250u;
    }
    bool isEnvelopeExternalSelected() const noexcept
    {
        const auto stamp = lastProcessBlockMs.load(std::memory_order_relaxed);
        if (stamp == 0 || juce::Time::getMillisecondCounter() - stamp > 250u
            || lastCallbackWasBypassed.load(std::memory_order_relaxed))
            return load(envControls[7]) >= 0.5f;
        return envExternalSelected.load(std::memory_order_relaxed);
    }
    bool isEnvelopeExternalAvailable() const noexcept { return envExternalAvailable.load(std::memory_order_relaxed); }
    juce::Colour sequencerColour(int bank) const noexcept
    { return templateTheme::colour(sharedTheme().palette, templateTheme::sequencerRole(bank)); }
    std::optional<float> getSequencerAnimatedNormalised(
        const juce::String& parameterId) const noexcept;
    std::optional<float> getSequencerAnimatedNormalised(int choice) const noexcept;
    struct TargetHighlights
    {
        vortex::sequencer::TargetLayout::Owners sequencerOwners {};
        std::array<bool, vortex::sequencer::targets.size()+1> envelopeOwners {};
    };
    TargetHighlights getTargetHighlights() const noexcept;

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
    static templateTheme::SharedThemeStore& sharedTheme();
    static constexpr int stateSchemaVersion = 12;
    std::atomic<vortex::levelPins::Packed> levelPins { 0 };
    std::atomic<int> editorLowerPanelState { -1 };
    static constexpr int channelCount = 2;
    static constexpr int maxPhaserStages = 12;
    using LinearSmoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    struct ParameterPointers
    {
        std::atomic<float>* chorusMode = nullptr;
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
        std::atomic<float>* sequencerDirectionMode = nullptr;
        std::atomic<float>* sequencerBipolar = nullptr;
        std::atomic<float>* sequencerUnipolarNegative = nullptr;
        std::atomic<float>* sequencerAttack = nullptr;
        std::atomic<float>* sequencerRelease = nullptr;
        std::atomic<float>* sequencerPeak = nullptr;
        std::atomic<float>* sequencerMove = nullptr;
        std::atomic<float>* sequencerGateShortLength = nullptr;
        std::atomic<float>* sequencerGateLongLength = nullptr;
        std::atomic<float>* sequencerGateAttack = nullptr;
        std::atomic<float>* sequencerGateRelease = nullptr;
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
        std::array<std::atomic<float>*, vortex::sequencer::targetSlotCount> sequencerTargetPhase {};
    } raw;
    std::array<ParameterPointers, vortex::sequencer::bankCount - 1> extraBanks {};
    std::atomic<float>* masterSequencerEnabled = nullptr;
    const ParameterPointers& bankPointers(int bank) const noexcept
    { return bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)]; }


    void timerCallback() override;
    void captureMidiCC(const juce::MidiBuffer&) noexcept;
    void updateMidiCapture();
    void writeMidiMappingsToState(juce::ValueTree&) const;
    void restoreMidiMappingsFromState(juce::ValueTree&);
    void notifyMidiMappingChanged();
    void bindParameterPointers();
    vortex::sequencer::TargetLayout sequencerTargetLayout() const noexcept;
    static bool validateSequencerTargetState(const juce::ValueTree&);
    void setSequencerTargetValue(const juce::String& id, float value);
    void setSavedParameterState(const juce::ValueTree&);
    static float load(const std::atomic<float>*) noexcept;
    bool isSequencerTargetAssigned(int targetChoice) const noexcept;
    float applySequencerFrames(int targetChoice, float baseValue,
        const std::array<vortex::sequencer::ModulationFrame, vortex::sequencer::bankCount>& frames) const noexcept;

    void dispatchMidiValue(const juce::String&, int);
    static float sanitiseSample(float, float) noexcept;
    void resetEffectState() noexcept;
    float readDelay(const std::vector<float>& line, int writeIndex, float delaySamples) const noexcept;

    using BankClock = dca::sequencerTrigger::Clock;
    dca::sequencerTrigger::MidiPhraseTracker midiPhrases;
    dca::sequencerTrigger::EnvelopeEdges envTriggerEdges;
    std::array<BankClock, vortex::sequencer::bankCount> bankClocks {};
    // Four six-bit fields (three banks and Gate); zero denotes no active step.
    std::atomic<std::uint32_t> lastProcessBlockMs { 0 };
    std::atomic<bool> lastCallbackWasBypassed { false };
    std::atomic<std::uint32_t> sequencerDisplaySteps { 0 };
    std::array<vortex::sequencer::ModulationFrame, vortex::sequencer::bankCount> previousFrames {};
    vortex::sequencer::GateRouteEnvelopes sequencerGateEnvelopes;
    std::array<juce::RangedAudioParameter*, vortex::sequencer::targets.size()>
        sequencerTargetParameters {};
    std::array<int, vortex::sequencer::targets.size()> sequencerSelectorChoiceCounts {};
    // Audio-thread state; GUI reads only the atomic graph and status snapshots.
    templatefx::envelope::Detector envDetector;
    std::array<std::atomic<float>*, 8> envControls {};
    std::array<std::atomic<float>*, templatefx::envelope::slotCount> envChoices {}, envDepths {}, envEnabledSlots {};
    std::array<float, vortex::sequencer::targets.size()+1> envAmounts {};
    std::array<std::atomic<std::uint32_t>, templatefx::envelope::historySize> envHistory {};
    std::atomic<unsigned> envHistoryWrite { 0 };
    std::atomic<bool> envEffective { false }, envExternalAvailable { false }, envExternalSelected { false };
    unsigned envHistoryCounter = 0;
    float envBlockLevel = 0.0f, envDetectedPeak = 0.0f;
    // Audio-thread-only cache; invalidated on processing reset/sample rate change.
    std::array<float, 5> envCoefficientSettings { -1000, -1, -1, -1, -1 };
    float envGain = 1, envAttackCoefficient = 0, envReleaseCoefficient = 0;
    float envHPCoefficient = 0, envLPCoefficient = 0;
    bool envLastExternal = false, envWasActive = false;
    void resetEnvelopeState() noexcept;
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
    LinearSmoother chorusModeBlend;
    vortex::chorus2::Engine chorus2Engine;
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
    std::array<int, vortex::sequencer::bankCount> selectedWaveforms { 4, 4, 4 };
    std::array<juce::File, vortex::sequencer::bankCount> selectedUserSequences;
    void ensureInitPreset() const;
    juce::ValueTree factoryParameterState;
    juce::Result completeCompatibleState(juce::ValueTree&, bool hostState);
    std::atomic<int> instanceZoomPercent { -1 };
    std::atomic<int> instanceEffectPage { 0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VortexAudioProcessor)
};
