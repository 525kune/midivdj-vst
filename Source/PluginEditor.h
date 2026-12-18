#pragma once

#include "PluginProcessor.h"

#if JUCE_WINDOWS || JUCE_MAC || JUCE_IOS || JUCE_ANDROID
 #define MIDIVDJ_HAS_VIDEO 1
 #include <juce_video/juce_video.h>
#else
 // juce::VideoComponent has no implementation on Linux; images still work
 // there and videos show a placeholder. The target platform is Windows.
 #define MIDIVDJ_HAS_VIDEO 0
#endif

//==============================================================================
// The visual output. One instance only: it lives in the editor as a preview
// and is moved into a separate full-screen window for projection, because
// a native video view cannot be duplicated cheaply.
//==============================================================================
class OutputComponent final : public juce::Component
{
public:
    OutputComponent();
    ~OutputComponent() override = default;

    void showImage (const juce::Image& image, float alpha);
    bool showVideo (const juce::File& file, PlayMode mode, float alpha); // false = load failed / unsupported
    void showMessage (const juce::String& text);
    void hideVisual();

    // Called from the editor timer. Returns true when a one-shot video has
    // finished and the visual should be hidden.
    bool pollVideoEnded();

    bool isShowingVideo() const { return showingVideo; }

    std::function<void()> onExitFullscreen; // Esc / double-click

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Image currentImage;
    float imageAlpha = 1.0f;
    juce::String message;
    bool showingVideo = false;
    PlayMode videoMode = PlayMode::loop;
    bool videoStoppedFlag = false;

   #if MIDIVDJ_HAS_VIDEO
    std::unique_ptr<juce::VideoComponent> video; // created lazily on first video
   #endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OutputComponent)
};

//==============================================================================
class PadComponent final : public juce::Component,
                           public juce::FileDragAndDropTarget
{
public:
    explicit PadComponent (int padIndex) : index (padIndex)
    {
        setWantsKeyboardFocus (false);
    }

    void setInfo (const juce::String& fileName, const juce::String& noteName,
                  const juce::String& modeLabel, bool assigned);
    void setActive (bool shouldBeActive);
    void setSelected (bool shouldBeSelected);

    std::function<void (int, bool)> onPadPressed;                    // index, isDown
    std::function<void (int, const juce::StringArray&)> onFilesDropped;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    int index;
    juce::String fileName, noteName, modeLabel;
    bool assigned = false, active = false, selected = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadComponent)
};

//==============================================================================
class OutputWindow final : public juce::DocumentWindow
{
public:
    OutputWindow()
        : DocumentWindow ("MIDIVDJ Output", juce::Colours::black,
                          juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
    }

    std::function<void()> onCloseRequested;
    void closeButtonPressed() override
    {
        if (onCloseRequested != nullptr)
            onCloseRequested();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OutputWindow)
};

//==============================================================================
class MidiVdjEditor final : public juce::AudioProcessorEditor,
                            private juce::Timer,
                            private juce::ChangeListener,
                            public juce::FileDragAndDropTarget
{
public:
    explicit MidiVdjEditor (MidiVdjProcessor&);
    ~MidiVdjEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void refreshPads();
    void refreshSelectedControls();
    void selectPad (int index);
    void triggerPad (int index, float velocity);
    void releasePad (int index);
    void hideActiveVisual();
    void assignFiles (const juce::StringArray& files, int firstPad); // firstPad < 0 = empty pads only
    void chooseFilesForSelectedPad();
    void chooseMultipleFiles();
    void enterFullscreen();
    void exitFullscreen();

    static bool isImageFile (const juce::File&);
    static bool isVideoFile (const juce::File&);
    static juce::String noteName (int noteNumber);
    static juce::String modeLabel (PlayMode);

    MidiVdjProcessor& processor;

    std::unique_ptr<OutputComponent> output;
    std::unique_ptr<OutputWindow> outputWindow;
    juce::OwnedArray<PadComponent> padComponents;

    juce::Label titleLabel, baseNoteLabel, selectedLabel, statusLabel, helpLabel;
    juce::TextButton baseDownButton { "-12" }, baseUpButton { "+12" };
    juce::TextButton fullscreenButton { juce::String::fromUTF8 ("全画面出力") };
    juce::TextButton assignButton { juce::String::fromUTF8 ("ファイルを選ぶ") };
    juce::TextButton multiAssignButton { juce::String::fromUTF8 ("複数一括アサイン") };
    juce::TextButton clearButton { juce::String::fromUTF8 ("クリア") };
    juce::ToggleButton velocityButton { juce::String::fromUTF8 ("ベロシティで明るさ") };
    juce::ComboBox modeCombo;
    std::unique_ptr<juce::FileChooser> fileChooser;

    int selectedPad = 0;
    int activePad = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiVdjEditor)
};
