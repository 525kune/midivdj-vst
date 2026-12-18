#include "PluginEditor.h"

namespace
{
    // Deep navy + slate blue + off-white + vivid yellow (same palette as the web version)
    const juce::Colour navy      { 0xff0a1628 };
    const juce::Colour navyPanel { 0xff12233d };
    const juce::Colour slate     { 0xff3d5a80 };
    const juce::Colour offWhite  { 0xfff2f0e6 };
    const juce::Colour yellow    { 0xffffd60a };
    const juce::Colour dimText   { 0xff9db2cc };

    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }
}

//==============================================================================
// OutputComponent
//==============================================================================
OutputComponent::OutputComponent()
{
    setWantsKeyboardFocus (true);
   // VideoComponent is created lazily in showVideo(): constructing the
   // native video view during editor creation crashed some hosts.
}

void OutputComponent::showImage (const juce::Image& image, float alpha)
{
    hideVisual();
    currentImage = image;
    imageAlpha = juce::jlimit (0.05f, 1.0f, alpha);
    repaint();
}

bool OutputComponent::showVideo (const juce::File& file, PlayMode mode, float alpha)
{
   #if MIDIVDJ_HAS_VIDEO
    hideVisual();
    videoMode = mode;
    videoStoppedFlag = false;

    if (video == nullptr)
    {
        video = std::make_unique<juce::VideoComponent> (false);
        addChildComponent (*video);
        video->setAudioVolume (0.0f); // visuals only; never fight the DAW audio
        video->onPlaybackStopped = [this] { videoStoppedFlag = true; };
        video->setBounds (getLocalBounds());
    }

    const auto result = video->load (file);

    if (result.failed())
    {
        showMessage (u8 ("動画を読み込めませんでした: ") + file.getFileName()
                     + "\n" + result.getErrorMessage());
        return false;
    }

    showingVideo = true;
    video->setVisible (true);
    video->setAlpha (juce::jlimit (0.05f, 1.0f, alpha)); // native peers may ignore this
    video->setPlayPosition (0.0);
    video->play();
    resized();
    repaint();
    return true;
   #else
    juce::ignoreUnused (mode, alpha);
    showMessage (u8 ("このOSでは動画再生に未対応です（Windowsで再生できます）\n")
                 + file.getFileName());
    return false;
   #endif
}

void OutputComponent::showMessage (const juce::String& text)
{
    hideVisual();
    message = text;
    repaint();
}

void OutputComponent::hideVisual()
{
    currentImage = {};
    message.clear();
    showingVideo = false;
    videoStoppedFlag = false;

   #if MIDIVDJ_HAS_VIDEO
    if (video != nullptr && video->isVideoOpen())
    {
        video->stop();
        video->closeVideo();
    }
    if (video != nullptr) video->setVisible (false);
   #endif

    repaint();
}

bool OutputComponent::pollVideoEnded()
{
   #if MIDIVDJ_HAS_VIDEO
    if (! showingVideo)
        return false;

    if (video == nullptr) return false;
    const double duration = video->getVideoDuration();
    const bool ended = videoStoppedFlag
        || (duration > 0.0 && video->getPlayPosition() >= duration - 0.05);

    if (! ended)
        return false;

    if (videoMode == PlayMode::loop)
    {
        videoStoppedFlag = false;
        video->setPlayPosition (0.0);
        video->play();
        return false;
    }

    if (videoMode == PlayMode::oneShot)
        return true; // caller hides the visual

    return false; // gate: stays until note-off
   #else
    return false;
   #endif
}

void OutputComponent::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);

    if (currentImage.isValid())
    {
        g.setOpacity (imageAlpha);
        g.drawImageWithin (currentImage, 0, 0, getWidth(), getHeight(),
                           juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }
    else if (! showingVideo)
    {
        g.setColour (dimText);
        g.setFont (juce::FontOptions (15.0f));
        g.drawFittedText (message.isNotEmpty() ? message
                                               : u8 ("パッドを叩くと映像が出ます"),
                          getLocalBounds().reduced (16),
                          juce::Justification::centred, 4);
    }
}

void OutputComponent::resized()
{
   #if MIDIVDJ_HAS_VIDEO
    if (video != nullptr) video->setBounds (getLocalBounds());
   #endif
}

bool OutputComponent::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && onExitFullscreen != nullptr)
    {
        onExitFullscreen();
        return true;
    }
    return false;
}

void OutputComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onExitFullscreen != nullptr)
        onExitFullscreen();
}

//==============================================================================
// PadComponent
//==============================================================================
void PadComponent::setInfo (const juce::String& newFileName, const juce::String& newNoteName,
                            const juce::String& newModeLabel, bool isAssigned)
{
    fileName = newFileName;
    noteName = newNoteName;
    modeLabel = newModeLabel;
    assigned = isAssigned;
    repaint();
}

void PadComponent::setActive (bool shouldBeActive)
{
    if (active != shouldBeActive) { active = shouldBeActive; repaint(); }
}

void PadComponent::setSelected (bool shouldBeSelected)
{
    if (selected != shouldBeSelected) { selected = shouldBeSelected; repaint(); }
}

void PadComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (3.0f);

    g.setColour (active ? yellow : (assigned ? navyPanel : navy));
    g.fillRoundedRectangle (bounds, 8.0f);

    g.setColour (selected ? yellow : slate);
    g.drawRoundedRectangle (bounds, 8.0f, selected ? 2.5f : 1.0f);

    const auto textColour = active ? navy : offWhite;
    auto area = getLocalBounds().reduced (9, 7);

    g.setColour (active ? navy : dimText);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (noteName + "  " + modeLabel, area.removeFromTop (16),
                juce::Justification::topLeft);

    g.setColour (textColour);
    g.setFont (juce::FontOptions (13.0f));
    g.drawFittedText (assigned ? fileName : u8 ("（空き）\nドロップでアサイン"),
                      area, juce::Justification::centred, 3);
}

void PadComponent::mouseDown (const juce::MouseEvent&)
{
    if (onPadPressed != nullptr)
        onPadPressed (index, true);
}

void PadComponent::mouseUp (const juce::MouseEvent&)
{
    if (onPadPressed != nullptr)
        onPadPressed (index, false);
}

void PadComponent::filesDropped (const juce::StringArray& files, int, int)
{
    if (onFilesDropped != nullptr)
        onFilesDropped (index, files);
}

//==============================================================================
// MidiVdjEditor
//==============================================================================
MidiVdjEditor::MidiVdjEditor (MidiVdjProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    juce::Logger::writeToLog ("editor ctor start");
    setSize (920, 640);
    setResizable (true, true);
    setResizeLimits (720, 520, 1800, 1200);

    output = std::make_unique<OutputComponent>();
    output->onExitFullscreen = [this]
    {
        if (outputWindow != nullptr)
            exitFullscreen();
    };
    addAndMakeVisible (*output);

    for (int i = 0; i < MidiVdjProcessor::numPads; ++i)
    {
        auto* pad = padComponents.add (new PadComponent (i));
        pad->onPadPressed = [this] (int index, bool isDown)
        {
            selectPad (index);
            if (isDown)
                triggerPad (index, 1.0f);
            else
                releasePad (index);
        };
        pad->onFilesDropped = [this] (int index, const juce::StringArray& files)
        {
            selectPad (index);
            assignFiles (files, index);
        };
        addAndMakeVisible (pad);
    }

    titleLabel.setText ("MIDIVDJ", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, yellow);
    addAndMakeVisible (titleLabel);

    baseNoteLabel.setColour (juce::Label::textColourId, offWhite);
    baseNoteLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (baseNoteLabel);

    auto styleButton = [] (juce::TextButton& button)
    {
        button.setColour (juce::TextButton::buttonColourId, slate);
        button.setColour (juce::TextButton::textColourOffId, offWhite);
    };

    for (auto* button : { &baseDownButton, &baseUpButton, &fullscreenButton,
                          &assignButton, &multiAssignButton, &clearButton })
    {
        styleButton (*button);
        addAndMakeVisible (button);
    }
    fullscreenButton.setColour (juce::TextButton::buttonColourId, yellow);
    fullscreenButton.setColour (juce::TextButton::textColourOffId, navy);

    baseDownButton.onClick = [this]
    {
        processor.baseNote = juce::jmax (0, processor.baseNote - 12);
        refreshPads();
    };
    baseUpButton.onClick = [this]
    {
        processor.baseNote = juce::jmin (127 - MidiVdjProcessor::numPads + 1,
                                         processor.baseNote + 12);
        refreshPads();
    };
    fullscreenButton.onClick = [this] { enterFullscreen(); };
    assignButton.onClick = [this] { chooseFilesForSelectedPad(); };
    multiAssignButton.onClick = [this] { chooseMultipleFiles(); };
    clearButton.onClick = [this]
    {
        processor.pads[(size_t) selectedPad] = {};
        if (activePad == selectedPad)
            hideActiveVisual();
        refreshPads();
        refreshSelectedControls();
    };

    modeCombo.addItem (u8 ("ゲート（押している間）"), 1);
    modeCombo.addItem (u8 ("ワンショット"), 2);
    modeCombo.addItem (u8 ("ループ"), 3);
    modeCombo.onChange = [this]
    {
        const int id = modeCombo.getSelectedId();
        if (id > 0)
        {
            processor.pads[(size_t) selectedPad].mode = (PlayMode) (id - 1);
            refreshPads();
        }
    };
    addAndMakeVisible (modeCombo);

    velocityButton.setColour (juce::ToggleButton::textColourId, offWhite);
    velocityButton.setColour (juce::ToggleButton::tickColourId, yellow);
    velocityButton.setToggleState (processor.velocityBrightness,
                                   juce::dontSendNotification);
    velocityButton.onClick = [this]
    {
        processor.velocityBrightness = velocityButton.getToggleState();
    };
    addAndMakeVisible (velocityButton);

    selectedLabel.setColour (juce::Label::textColourId, offWhite);
    selectedLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (selectedLabel);

    statusLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (statusLabel);

    helpLabel.setColour (juce::Label::textColourId, dimText);
    helpLabel.setFont (juce::FontOptions (12.5f));
    helpLabel.setText (u8 ("使い方: 画像/動画をパッドへドロップ。\n"
                           "MIDIノート、またはパッドのクリックで再生。\n"
                           "全画面出力は Esc / ダブルクリックで戻ります。"),
                       juce::dontSendNotification);
    addAndMakeVisible (helpLabel);

    processor.addChangeListener (this);
    refreshPads();
    refreshSelectedControls();
    startTimerHz (30);
    resized(); // setSize() in the ctor ran before children existed
    juce::Logger::writeToLog ("editor ctor end");
}

MidiVdjEditor::~MidiVdjEditor()
{
    stopTimer();
    processor.removeChangeListener (this);
    exitFullscreen(); // bring the output component back before it is destroyed
}

void MidiVdjEditor::paint (juce::Graphics& g)
{
    static bool logged = false;
    if (! logged) { logged = true; juce::Logger::writeToLog ("editor first paint"); }
    g.fillAll (navy);
}

void MidiVdjEditor::resized()
{
    // setSize() in the constructor triggers resized() before the pad
    // components exist; touching them here was the startup crash.
    if (output == nullptr || padComponents.size() < MidiVdjProcessor::numPads)
        return;

    auto area = getLocalBounds().reduced (12);

    auto header = area.removeFromTop (42);
    titleLabel.setBounds (header.removeFromLeft (170));
    fullscreenButton.setBounds (header.removeFromRight (150).reduced (0, 4));
    header.removeFromRight (16);
    baseUpButton.setBounds (header.removeFromRight (56).reduced (0, 4));
    baseNoteLabel.setBounds (header.removeFromRight (190));
    baseDownButton.setBounds (header.removeFromRight (56).reduced (0, 4));

    area.removeFromTop (8);

    auto padsArea = area.removeFromBottom (232);
    area.removeFromBottom (8);

    auto side = area.removeFromRight (248);
    area.removeFromRight (10);

    if (outputWindow == nullptr)
        output->setBounds (area);

    selectedLabel.setBounds (side.removeFromTop (26));
    side.removeFromTop (4);
    modeCombo.setBounds (side.removeFromTop (34));
    side.removeFromTop (8);
    assignButton.setBounds (side.removeFromTop (38));
    side.removeFromTop (6);
    multiAssignButton.setBounds (side.removeFromTop (38));
    side.removeFromTop (6);
    clearButton.setBounds (side.removeFromTop (38));
    side.removeFromTop (6);
    velocityButton.setBounds (side.removeFromTop (30));
    side.removeFromTop (12);
    statusLabel.setBounds (side.removeFromTop (44));
    helpLabel.setBounds (side);

    const int cellW = padsArea.getWidth() / 4;
    const int cellH = padsArea.getHeight() / 4;

    for (int i = 0; i < MidiVdjProcessor::numPads; ++i)
    {
        // MPC layout: pad 1 at bottom-left, counting right then up.
        const int column = i % 4;
        const int rowFromBottom = i / 4;
        padComponents[i]->setBounds (padsArea.getX() + column * cellW,
                                     padsArea.getY() + (3 - rowFromBottom) * cellH,
                                     cellW, cellH);
    }
}

//==============================================================================
void MidiVdjEditor::timerCallback()
{
    NoteEvent event;
    while (processor.popNoteEvent (event))
    {
        const int padIndex = event.noteNumber - processor.baseNote;

        if (! juce::isPositiveAndBelow (padIndex, MidiVdjProcessor::numPads))
            continue;

        if (event.isNoteOn)
            triggerPad (padIndex, event.velocity);
        else
            releasePad (padIndex);
    }

    if (activePad >= 0 && output->pollVideoEnded())
        hideActiveVisual();
}

void MidiVdjEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    velocityButton.setToggleState (processor.velocityBrightness,
                                   juce::dontSendNotification);
    refreshPads();
    refreshSelectedControls();
}

void MidiVdjEditor::filesDropped (const juce::StringArray& files, int, int)
{
    assignFiles (files, -1);
}

//==============================================================================
void MidiVdjEditor::refreshPads()
{
    baseNoteLabel.setText (u8 ("ノート ") + noteName (processor.baseNote)
                               + " - " + noteName (processor.baseNote + 15),
                           juce::dontSendNotification);

    for (int i = 0; i < MidiVdjProcessor::numPads; ++i)
    {
        const auto& pad = processor.pads[(size_t) i];
        const juce::File file (pad.filePath);
        padComponents[i]->setInfo (file.getFileName(),
                                   noteName (processor.baseNote + i),
                                   modeLabel (pad.mode),
                                   pad.filePath.isNotEmpty());
        padComponents[i]->setActive (i == activePad);
        padComponents[i]->setSelected (i == selectedPad);
    }
}

void MidiVdjEditor::refreshSelectedControls()
{
    const auto& pad = processor.pads[(size_t) selectedPad];
    const juce::File file (pad.filePath);

    selectedLabel.setText (u8 ("パッド ") + juce::String (selectedPad + 1)
                               + " (" + noteName (processor.baseNote + selectedPad) + ")",
                           juce::dontSendNotification);
    modeCombo.setSelectedId ((int) pad.mode + 1, juce::dontSendNotification);
    statusLabel.setText (pad.filePath.isEmpty()
                             ? u8 ("未アサイン")
                             : file.getFileName() + (file.existsAsFile() ? ""
                                                                          : u8 ("\n（ファイルが見つかりません）")),
                         juce::dontSendNotification);
}

void MidiVdjEditor::selectPad (int index)
{
    selectedPad = index;
    refreshPads();
    refreshSelectedControls();
}

void MidiVdjEditor::triggerPad (int index, float velocity)
{
    const auto& pad = processor.pads[(size_t) index];

    if (pad.filePath.isEmpty())
    {
        statusLabel.setText (u8 ("パッド ") + juce::String (index + 1) + u8 (" は未アサインです"),
                             juce::dontSendNotification);
        return;
    }

    const juce::File file (pad.filePath);

    if (! file.existsAsFile())
    {
        output->showMessage (u8 ("ファイルが見つかりません:\n") + pad.filePath);
        activePad = index;
        refreshPads();
        return;
    }

    // Velocity -> opacity (guaranteed for images; native video peers may
    // ignore component alpha).
    const float alpha = processor.velocityBrightness
                            ? juce::jlimit (0.1f, 1.0f, velocity) : 1.0f;

    if (isImageFile (file))
    {
        const auto image = juce::ImageFileFormat::loadFrom (file);

        if (image.isValid())
            output->showImage (image, alpha);
        else
            output->showMessage (u8 ("画像を読み込めませんでした: ") + file.getFileName());
    }
    else if (isVideoFile (file))
    {
        output->showVideo (file, pad.mode, alpha);
    }
    else
    {
        output->showMessage (u8 ("未対応の形式です: ") + file.getFileName());
    }

    activePad = index;
    refreshPads();
}

void MidiVdjEditor::releasePad (int index)
{
    if (index == activePad
        && processor.pads[(size_t) index].mode == PlayMode::gate)
        hideActiveVisual();
}

void MidiVdjEditor::hideActiveVisual()
{
    output->hideVisual();
    activePad = -1;
    refreshPads();
}

//==============================================================================
void MidiVdjEditor::assignFiles (const juce::StringArray& files, int firstPad)
{
    juce::Array<juce::File> media;

    for (const auto& path : files)
    {
        const juce::File file (path);
        if (file.existsAsFile() && (isImageFile (file) || isVideoFile (file)))
            media.add (file);
    }

    if (media.isEmpty())
    {
        statusLabel.setText (u8 ("対応する画像/動画ファイルがありませんでした"),
                             juce::dontSendNotification);
        return;
    }

    int assignedCount = 0;
    int nextEmptySearchFrom = 0;

    for (int i = 0; i < media.size(); ++i)
    {
        int target = -1;

        if (i == 0 && firstPad >= 0)
        {
            target = firstPad;
        }
        else
        {
            while (nextEmptySearchFrom < MidiVdjProcessor::numPads
                   && processor.pads[(size_t) nextEmptySearchFrom].filePath.isNotEmpty())
                ++nextEmptySearchFrom;

            if (nextEmptySearchFrom < MidiVdjProcessor::numPads)
                target = nextEmptySearchFrom++;
        }

        if (target < 0)
            break; // no empty pads left

        processor.pads[(size_t) target].filePath = media[i].getFullPathName();
        ++assignedCount;
    }

    const int overflow = media.size() - assignedCount;
    statusLabel.setText (juce::String (assignedCount) + u8 (" 件アサインしました")
                             + (overflow > 0
                                    ? u8 ("（空きパッド不足で ") + juce::String (overflow) + u8 (" 件入りませんでした）")
                                    : juce::String()),
                         juce::dontSendNotification);
    refreshPads();
    refreshSelectedControls();
}

void MidiVdjEditor::chooseFilesForSelectedPad()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        u8 ("画像/動画ファイルを選ぶ"), juce::File(),
        "*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.mp4;*.mov;*.wmv;*.m4v;*.avi;*.mkv;*.webm");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();
        if (file.existsAsFile())
            assignFiles ({ file.getFullPathName() }, selectedPad);
    });
}

void MidiVdjEditor::chooseMultipleFiles()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        u8 ("複数の画像/動画を選ぶ（空きパッドへ順にアサイン）"), juce::File(),
        "*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.mp4;*.mov;*.wmv;*.m4v;*.avi;*.mkv;*.webm");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& chooser)
    {
        juce::StringArray paths;
        for (const auto& file : chooser.getResults())
            paths.add (file.getFullPathName());

        if (! paths.isEmpty())
            assignFiles (paths, -1);
    });
}

//==============================================================================
void MidiVdjEditor::enterFullscreen()
{
    if (outputWindow != nullptr)
        return;

    removeChildComponent (output.get());

    outputWindow = std::make_unique<OutputWindow>();
    outputWindow->onCloseRequested = [this] { exitFullscreen(); };
    outputWindow->setContentNonOwned (output.get(), false);

    // Prefer the second display (projector / external monitor) when present.
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* target = displays.getPrimaryDisplay();

    if (displays.displays.size() > 1)
        target = &displays.displays.getReference (1);

    if (target != nullptr)
        outputWindow->setBounds (target->totalArea);

    outputWindow->setVisible (true);
    outputWindow->setFullScreen (true);
    output->grabKeyboardFocus();
}

void MidiVdjEditor::exitFullscreen()
{
    if (outputWindow == nullptr)
        return;

    outputWindow->setFullScreen (false);
    outputWindow->setContentNonOwned (nullptr, false);
    outputWindow.reset();

    addAndMakeVisible (*output);
    resized();
    repaint();
}

//==============================================================================
bool MidiVdjEditor::isImageFile (const juce::File& file)
{
    return file.hasFileExtension ("png;jpg;jpeg;gif;bmp");
}

bool MidiVdjEditor::isVideoFile (const juce::File& file)
{
    return file.hasFileExtension ("mp4;mov;wmv;m4v;avi;mkv;webm");
}

juce::String MidiVdjEditor::noteName (int noteNumber)
{
    // Ableton numbering: middle C (60) = C3, so 36 = C1.
    return juce::MidiMessage::getMidiNoteName (noteNumber, true, true, 3);
}

juce::String MidiVdjEditor::modeLabel (PlayMode mode)
{
    switch (mode)
    {
        case PlayMode::gate:    return "GATE";
        case PlayMode::oneShot: return "1SHOT";
        case PlayMode::loop:    return "LOOP";
    }
    return {};
}
