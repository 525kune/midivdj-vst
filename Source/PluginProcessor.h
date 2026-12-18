#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

//==============================================================================
// MIDIVDJ (VST3 prototype)
//
// A MIDI-triggered visual sampler: 4x4 pads, each pad holds an image or a
// short video file. Note-on shows the material (cut), note-off behaviour
// depends on the pad's play mode (gate / one-shot / loop).
// Audio output is silent stereo; this is an instrument so that a DAW routes
// MIDI notes into it.
//==============================================================================

enum class PlayMode
{
    gate = 0,   // visible while the note is held
    oneShot,    // video plays to the end then hides (images stay)
    loop        // video loops until another pad is triggered
};

struct PadData
{
    juce::String filePath;
    PlayMode mode = PlayMode::loop;
};

// One MIDI note event passed from the audio thread to the editor.
struct NoteEvent
{
    bool isNoteOn = false;
    int noteNumber = 0;
    float velocity = 0.0f; // 0..1
};

class MidiVdjProcessor final : public juce::AudioProcessor,
                               public juce::ChangeBroadcaster
{
public:
    static constexpr int numPads = 16;
    static constexpr int defaultBaseNote = 36; // C1 in Ableton numbering (bank A of the web version: 36-51)

    MidiVdjProcessor();
    ~MidiVdjProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Pad state. Written/read on the message thread only (editor + state
    // save/load); the audio thread never touches this.
    std::array<PadData, numPads> pads;
    int baseNote = defaultBaseNote;
    bool velocityBrightness = true; // velocity -> image/video alpha

    //==========================================================================
    // Lock-free FIFO: audio thread (producer) -> editor (consumer).
    // Returns false when the queue is full (event dropped).
    bool popNoteEvent (NoteEvent& event);

private:
    static constexpr int fifoSize = 512;
    juce::AbstractFifo fifo { fifoSize };
    std::array<NoteEvent, fifoSize> fifoBuffer {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiVdjProcessor)
};
