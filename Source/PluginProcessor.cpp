#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
MidiVdjProcessor::MidiVdjProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    // Crash-diagnosis log: ~/Documents/MIDIVDJ/MIDIVDJ-log.txt
    if (juce::Logger::getCurrentLogger() == nullptr)
        juce::Logger::setCurrentLogger (
            juce::FileLogger::createDefaultAppLogger ("MIDIVDJ", "MIDIVDJ-log.txt",
                                                      "MIDIVDJ started"));
    juce::Logger::writeToLog ("MidiVdjProcessor constructed");
}

void MidiVdjProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::Logger::writeToLog ("prepareToPlay sr=" + juce::String (sampleRate)
                              + " block=" + juce::String (samplesPerBlock));
}

bool MidiVdjProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Silent stereo output only, no input bus.
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MidiVdjProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                     juce::MidiBuffer& midiMessages)
{
    // No allocation, no locks, no file IO on the audio thread:
    // just forward note events through the lock-free FIFO.
    for (const auto metadata : midiMessages)
    {
        const auto message = metadata.getMessage();

        if (message.isNoteOn() || message.isNoteOff())
        {
            NoteEvent event;
            event.isNoteOn = message.isNoteOn();
            event.noteNumber = message.getNoteNumber();
            event.velocity = message.getFloatVelocity();

            int start1, size1, start2, size2;
            fifo.prepareToWrite (1, start1, size1, start2, size2);

            if (size1 > 0)
            {
                fifoBuffer[(size_t) start1] = event;
                fifo.finishedWrite (1);
            }
            // If the FIFO is full the event is dropped; the editor drains
            // it at 30 Hz so this should not happen in practice.
        }
    }

    buffer.clear(); // silent output
}

bool MidiVdjProcessor::popNoteEvent (NoteEvent& event)
{
    int start1, size1, start2, size2;
    fifo.prepareToRead (1, start1, size1, start2, size2);

    if (size1 <= 0)
        return false;

    event = fifoBuffer[(size_t) start1];
    fifo.finishedRead (1);
    return true;
}

//==============================================================================
juce::AudioProcessorEditor* MidiVdjProcessor::createEditor()
{
    juce::Logger::writeToLog ("createEditor called");
    auto* editor = new MidiVdjEditor (*this);
    juce::Logger::writeToLog ("editor constructed");
    return editor;
}

//==============================================================================
void MidiVdjProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("MIDIVDJ");
    state.setProperty ("version", 1, nullptr);
    state.setProperty ("baseNote", baseNote, nullptr);
    state.setProperty ("velocityBrightness", velocityBrightness, nullptr);

    for (int i = 0; i < numPads; ++i)
    {
        juce::ValueTree pad ("PAD");
        pad.setProperty ("index", i, nullptr);
        pad.setProperty ("file", pads[(size_t) i].filePath, nullptr);
        pad.setProperty ("mode", (int) pads[(size_t) i].mode, nullptr);
        state.appendChild (pad, nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MidiVdjProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        const auto state = juce::ValueTree::fromXml (*xml);

        if (! state.hasType ("MIDIVDJ"))
            return;

        velocityBrightness = (bool) state.getProperty ("velocityBrightness", true);
        baseNote = juce::jlimit (0, 127 - numPads + 1,
                                 (int) state.getProperty ("baseNote", defaultBaseNote));

        for (auto pad : state)
        {
            if (! pad.hasType ("PAD"))
                continue;

            const int index = (int) pad.getProperty ("index", -1);

            if (juce::isPositiveAndBelow (index, numPads))
            {
                pads[(size_t) index].filePath = pad.getProperty ("file").toString();
                pads[(size_t) index].mode = (PlayMode) juce::jlimit (0, 2, (int) pad.getProperty ("mode", 2));
            }
        }

        sendChangeMessage(); // let an open editor refresh
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MidiVdjProcessor();
}
