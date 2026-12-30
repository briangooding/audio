#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff121316 };
    const juce::Colour panel      { 0xff1c1e23 };
    const juce::Colour outline    { 0xff363a43 };
    const juce::Colour accent     { 0xffffb454 };
    const juce::Colour textColour { 0xffe8e9ec };
    const juce::Colour dimText    { 0xff9aa1ad };
    const juce::Colour metal      { 0xffb9bec7 };

    constexpr int editorWidth = 860;
    constexpr int editorHeight = 480;
    constexpr int margin = 16;
    constexpr int headerHeight = 44;
    constexpr int displayHeight = 150;
    constexpr int groupTitleHeight = 24;
    constexpr int labelHeight = 18;
    constexpr int textBoxHeight = 22;
    constexpr int groupGap = 14;

    /** Fraction of the string length from the bridge shown in the picture. */
    constexpr float shownLength = 0.4f;

    /** Must match BowEngine: Placement 0..1 to fraction of the string from the bridge. */
    float positionForPlacement (float placement) { return 0.06f + 0.24f * placement; }

    juce::String noteName (float frequency)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const float midi = 69.0f + 12.0f * std::log2 (frequency / 440.0f);
        const int nearest = juce::roundToInt (midi);
        const int cents = juce::roundToInt ((midi - (float) nearest) * 100.0f);
        const int index = ((nearest % 12) + 12) % 12;

        auto text = juce::String (names[index]) + juce::String (nearest / 12 - 1);
        if (cents != 0)
            text << "  " << (cents > 0 ? "+" : "") << cents << " ct";
        return text;
    }
}

//==============================================================================
StringView::StringView (InfiniteBowProcessor& p) : processor (p)
{
    setTooltip ("Where the bow sits on the string. Move it with Placement: near the bridge "
                "(left) the sound is bright and thin, towards the neck (right) it is "
                "smooth and round. It glows while it is sustaining a note. With Nylon "
                "strings it stands for an acoustic driver, since a magnetic bow can't move nylon.");
}

void StringView::refresh()
{
    const auto& engine = processor.getEngine();
    const float newPlacement = processor.apvts.getRawParameterValue ("placement")->load() * 0.01f;
    const float newHarmonic = processor.apvts.getRawParameterValue ("harmonic")->load() * 0.01f;
    const float newEnvelope = engine.getDisplayEnvelope();
    const float newFrequency = engine.getDisplayFrequency();
    const bool newSounding = engine.isSounding();
    const bool newNylon = processor.apvts.getRawParameterValue ("strings")->load() > 0.5f;

    const bool changed = ! juce::exactlyEqual (newPlacement, placement) || ! juce::exactlyEqual (newHarmonic, harmonic)
                      || ! juce::exactlyEqual (newEnvelope, envelope) || ! juce::exactlyEqual (newFrequency, frequency)
                      || newSounding != sounding || newNylon != nylon;

    placement = newPlacement;
    harmonic = newHarmonic;
    envelope = newEnvelope;
    frequency = newFrequency;
    sounding = newSounding;
    nylon = newNylon;
    phase += 1.9f;

    if (changed || sounding)
        repaint();
}

void StringView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    auto readout = bounds.removeFromRight (210.0f).reduced (16.0f, 14.0f);
    auto diagram = bounds.reduced (14.0f, 16.0f);

    // --- the guitar ----------------------------------------------------------
    const float bridgeX = diagram.getX() + 18.0f;
    const float endX = diagram.getRight();
    const auto xFor = [&] (float fromBridge) { return bridgeX + fromBridge / shownLength * (endX - bridgeX); };

    const float top = diagram.getY() + 14.0f, bottom = diagram.getBottom() - 14.0f;
    constexpr int strings = 6;
    const auto yFor = [&] (int s) { return top + (bottom - top) * (float) s / (float) (strings - 1); };

    // Bridge.
    g.setColour (outline.brighter (0.2f));
    g.fillRoundedRectangle (bridgeX - 14.0f, top - 12.0f, 12.0f, bottom - top + 24.0f, 3.0f);

    // Steel: two magnetic pickups. Nylon: a classical guitar's sound hole, where
    // the acoustic driver's sound comes back out of the body.
    if (nylon)
    {
        const float holeX = xFor (0.33f);
        const float radius = (bottom - top) * 0.5f + 4.0f;
        const auto hole = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre ({ holeX, (top + bottom) * 0.5f });
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillEllipse (hole);
        g.setColour (juce::Colour (0xff6b5536));
        g.drawEllipse (hole.expanded (4.0f), 3.0f);
        g.drawEllipse (hole.expanded (9.0f), 1.0f);
    }

    for (float at : { 0.06f, 0.25f })
    {
        if (nylon)
            break;

        const auto pickup = juce::Rectangle<float> (26.0f, bottom - top + 22.0f).withCentre ({ xFor (at), (top + bottom) * 0.5f });
        g.setColour (juce::Colour (0xff26292f));
        g.fillRoundedRectangle (pickup, 5.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (pickup, 5.0f, 1.0f);

        g.setColour (juce::Colour (0xff4a4f58));
        for (int s = 0; s < strings; ++s)
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ pickup.getCentreX(), yFor (s) }));
    }

    // Strings; the one being bowed vibrates. Its shape is the standing wave of
    // the sounding mode (one loop, or two in harmonic mode).
    const int bowed = 4;
    const float amplitude = sounding ? envelope * 7.0f : 0.0f;

    for (int s = 0; s < strings; ++s)
    {
        // Nylon trebles are clear and thicker; the basses are wound in silver.
        const float thickness = nylon ? (s < 3 ? 1.6f + 0.3f * (float) s : 1.4f + 0.4f * (float) s) : 0.8f + 0.35f * (float) s;
        const auto stringColour = nylon && s < 3 ? juce::Colour (0xffe9dfc8) : metal;
        g.setColour (s == bowed && sounding ? stringColour.interpolatedWith (accent, envelope * 0.6f) : stringColour.withAlpha (0.75f));

        if (s != bowed || amplitude < 0.05f)
        {
            g.drawLine (bridgeX, yFor (s), endX, yFor (s), thickness);
            continue;
        }

        juce::Path wave;
        const float swing = std::sin (phase);
        for (int i = 0; i <= 80; ++i)
        {
            const float u = (float) i / 80.0f;                 // 0..1 across the shown part
            const float along = u * shownLength;               // fraction of the whole string
            const float fundamentalShape = std::sin (juce::MathConstants<float>::pi * along);
            const float octaveShape = std::sin (2.0f * juce::MathConstants<float>::pi * along);
            const float shape = (1.0f - harmonic) * fundamentalShape + harmonic * octaveShape;
            const juce::Point<float> point { bridgeX + u * (endX - bridgeX), yFor (s) + amplitude * 1.6f * shape * swing };
            i == 0 ? wave.startNewSubPath (point) : wave.lineTo (point);
        }
        g.strokePath (wave, juce::PathStrokeType (thickness));
    }

    // The bow device.
    const float bowX = xFor (positionForPlacement (placement));
    const auto bow = juce::Rectangle<float> (38.0f, bottom - top + 26.0f).withCentre ({ bowX, (top + bottom) * 0.5f });

    if (sounding && envelope > 0.01f)
    {
        g.setColour (accent.withAlpha (0.28f * envelope));
        g.fillRoundedRectangle (bow.expanded (8.0f), 12.0f);
    }

    g.setColour (juce::Colour (0xff2e3138).withAlpha (0.94f));
    g.fillRoundedRectangle (bow, 8.0f);
    g.setColour (sounding ? accent.withAlpha (0.45f + 0.55f * envelope) : outline.brighter (0.4f));
    g.drawRoundedRectangle (bow, 8.0f, 1.6f);
    g.setColour (sounding ? accent : dimText);
    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ bowX, bow.getY() + 10.0f }));

    g.setFont (juce::FontOptions (10.5f));
    g.setColour (dimText);
    g.drawText ("BRIDGE", juce::Rectangle<float> (bridgeX - 30.0f, diagram.getBottom() - 4.0f, 60.0f, 14.0f), juce::Justification::centred);
    if (nylon)
        g.drawText ("SOUND HOLE", juce::Rectangle<float> (xFor (0.33f) - 40.0f, diagram.getBottom() - 4.0f, 80.0f, 14.0f), juce::Justification::centred);
    else
        g.drawText ("NECK", juce::Rectangle<float> (xFor (0.25f) - 30.0f, diagram.getBottom() - 4.0f, 60.0f, 14.0f), juce::Justification::centred);
    g.drawText ("towards the frets  >", juce::Rectangle<float> (endX - 120.0f, diagram.getY() - 14.0f, 120.0f, 14.0f), juce::Justification::centredRight);

    // --- what is playing -----------------------------------------------------
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String (sounding ? "SUSTAINING" : "LISTENING") + (nylon ? "  -  NYLON" : "  -  STEEL"),
                readout.removeFromTop (18.0f), juce::Justification::centredLeft);

    g.setColour (sounding ? textColour : dimText);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (frequency > 0.0f ? noteName (frequency).upToFirstOccurrenceOf (" ", false, false) : "--",
                readout.removeFromTop (40.0f), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (13.0f));
    g.setColour (dimText);
    juce::String detail = frequency > 0.0f ? juce::String (frequency, 1) + " Hz" : "Play a single note";
    if (frequency > 0.0f)
    {
        const auto name = noteName (frequency);
        if (name.contains (" "))
            detail << "   " << name.fromFirstOccurrenceOf (" ", false, false).trim();
    }
    g.drawText (detail, readout.removeFromTop (20.0f), juce::Justification::centredLeft);

    readout.removeFromTop (12.0f);
    auto meter = readout.removeFromTop (6.0f);
    g.setColour (outline);
    g.fillRoundedRectangle (meter, 3.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, sounding ? envelope : 0.0f)), 3.0f);
}

//==============================================================================
InfiniteBowEditor::InfiniteBowEditor (InfiniteBowProcessor& p)
    : AudioProcessorEditor (&p), processor (p), stringView (p)
{
    lookAndFeel.setColourScheme ({ background, panel, panel, outline, textColour, accent, textColour, accent, textColour });
    lookAndFeel.setColour (juce::Slider::trackColourId, accent);
    lookAndFeel.setColour (juce::Slider::backgroundColourId, outline);
    lookAndFeel.setColour (juce::Slider::thumbColourId, textColour);
    lookAndFeel.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lookAndFeel.setColour (juce::Slider::textBoxTextColourId, textColour);
    lookAndFeel.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    lookAndFeel.setColour (juce::ToggleButton::tickColourId, accent);
    lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, juce::Colours::black);
    lookAndFeel.setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff5a5a5a));
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (stringView);

    groups.push_back ({ "BOW", { addFader ("placement", "Placement"), addFader ("intensity", "Intensity"),
                                 addFader ("harmonic", "Harmonic") }, {} });
    groups.push_back ({ "NOTE", { addFader ("swell", "Swell"), addFader ("glide", "Glide"),
                                  addFader ("sensitivity", "Sensitivity"), addFader ("release", "Release") }, {} });
    groups.push_back ({ "LEVEL", { addFader ("output", "Output"), addFader ("mix", "Wet/Dry") }, {} });

    tooltipsButton.setToggleState (processor.getTooltipsEnabled(), juce::dontSendNotification);
    tooltipsButton.setTooltip ("Show an explanation when the mouse rests on a control.");
    tooltipsButton.onClick = [this]
    {
        processor.setTooltipsEnabled (tooltipsButton.getToggleState());
        updateTooltipWindow();
    };
    addAndMakeVisible (tooltipsButton);
    updateTooltipWindow();

    stringsLabel.setText ("Strings", juce::dontSendNotification);
    stringsLabel.setColour (juce::Label::textColourId, dimText);
    stringsLabel.setJustificationType (juce::Justification::centredRight);
    stringsLabel.setTooltip (tooltipFor ("strings"));
    addAndMakeVisible (stringsLabel);

    for (auto* button : { &steelButton, &nylonButton })
    {
        button->setClickingTogglesState (false);
        button->setTooltip (tooltipFor ("strings"));
        addAndMakeVisible (button);
    }
    steelButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    nylonButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    steelButton.onClick = [this] { setStrings (false); };
    nylonButton.onClick = [this] { setStrings (true); };

    soundLabel.setText ("Sound", juce::dontSendNotification);
    soundLabel.setColour (juce::Label::textColourId, dimText);
    soundLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (soundLabel);
    for (int v = PluginConfig::latestSound; v >= 0; --v)
        soundBox.addItem (juce::String (PluginConfig::soundNames[v]) + ": " + PluginConfig::soundNotes[v], v + 1);
    soundBox.setTitle ("Sound version");
    soundBox.setTooltip ("Sound: which version of Infinite Bow this project plays like. Every project keeps the sound it was made with, "
                         "so updating the plugin never changes a finished song. Choose the newest to bring an older project up to date.");
    soundBox.setSelectedId (processor.getSoundVersion() + 1, juce::dontSendNotification);
    soundBox.onChange = [this] { processor.setSoundVersion (soundBox.getSelectedId() - 1); };
    addAndMakeVisible (soundBox);

    setSize (editorWidth, editorHeight);
    timerCallback();
    startTimerHz (30);
}

InfiniteBowEditor::~InfiniteBowEditor()
{
    stopTimer();
    tooltipWindow.reset();
    setLookAndFeel (nullptr);
}

InfiniteBowEditor::Fader* InfiniteBowEditor::addFader (const juce::String& paramId, const juce::String& title)
{
    auto* fader = faders.add (new Fader());

    fader->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, textBoxHeight);
    fader->slider.setTooltip (tooltipFor (paramId));
    fader->slider.setPopupDisplayEnabled (false, false, nullptr);
    fader->attachment = std::make_unique<APVTS::SliderAttachment> (processor.apvts, paramId, fader->slider);

    // Double-click goes back to the default value.
    if (auto* param = processor.apvts.getParameter (paramId))
        fader->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    fader->label.setText (title, juce::dontSendNotification);
    fader->label.setJustificationType (juce::Justification::centred);
    fader->label.setColour (juce::Label::textColourId, textColour);
    fader->label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    fader->label.setTooltip (tooltipFor (paramId));

    addAndMakeVisible (fader->slider);
    addAndMakeVisible (fader->label);
    return fader;
}

juce::String InfiniteBowEditor::tooltipFor (const juce::String& paramId)
{
    if (paramId == "placement")
        return "Where the bow sits along the string. Bridge: bright, thin and edgy, with strong upper "
               "harmonics. Neck: warm and round, the fundamental takes over, close to a flute or cello. "
               "Most players start over the neck pickup.";
    if (paramId == "intensity")
        return "How hard the bow drives the string. Low: a gentle, pure tone. High: a stronger, richer and "
               "slightly gritty tone that comes out louder than the plucked note.";
    if (paramId == "harmonic")
        return "Blends in the string's octave harmonic instead of its fundamental, like the harmonic mode "
               "of a magnetic bow. 100% plays only the note an octave up.";
    if (paramId == "swell")
        return "How long each note takes to fade in. Short values sound like a quick bow stroke, long values "
               "like a slow violin swell. A note picked again during its release swells on from where it is.";
    if (paramId == "glide")
        return "How long the pitch takes to slide to a new note. 0 jumps straight there; longer times give a "
               "smooth slide, as when sliding the fretting finger with the bow on the string.";
    if (paramId == "sensitivity")
        return "How quiet the guitar can get before the note stops. Lower values keep notes going for longer "
               "as the strings ring out; raise it if noise or hum keeps notes alive. Mute the strings to stop a note.";
    if (paramId == "release")
        return "How long the note takes to fade away after the strings are muted.";
    if (paramId == "strings")
        return "Steel: a magnetic bow on steel strings (electric or steel-string acoustic). "
               "Nylon: for classical guitars, where a magnetic bow can't work - an acoustic driver "
               "sustains the string through the guitar's body instead. Darker and softer, with the "
               "body's resonances and a gently breathing level.";
    if (paramId == "output")
        return "Overall level after the Wet/Dry mix.";
    if (paramId == "mix")
        return "Balance between the guitar as played (dry, 0%) and the bowed string (wet, 100%). Around "
               "80-100% hides the pick attack, as the real device does.";
    return {};
}

void InfiniteBowEditor::updateTooltipWindow()
{
    if (tooltipsButton.getToggleState())
    {
        // A child of the editor, so tooltips also work inside a host's plugin window.
        if (tooltipWindow == nullptr)
            tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 600);
    }
    else
    {
        tooltipWindow.reset();
    }
}

void InfiniteBowEditor::setStrings (bool nylon)
{
    if (auto* param = processor.apvts.getParameter ("strings"))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (nylon ? 1.0f : 0.0f);
        param->endChangeGesture();
    }
    timerCallback();
}

void InfiniteBowEditor::timerCallback()
{
    // Follows the parameter, so host automation and loaded projects show too.
    const bool nylon = processor.apvts.getRawParameterValue ("strings")->load() > 0.5f;
    steelButton.setToggleState (! nylon, juce::dontSendNotification);
    nylonButton.setToggleState (nylon, juce::dontSendNotification);
    soundBox.setSelectedId (processor.getSoundVersion() + 1, juce::dontSendNotification);

    stringView.refresh();

    if (nylon != shownNylon)
    {
        shownNylon = nylon;
        repaint();    // the subtitle
    }
}

void InfiniteBowEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    auto header = getLocalBounds().reduced (margin, 0).removeFromTop (headerHeight + margin).withTrimmedTop (margin);
    g.setColour (textColour);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (PluginConfig::displayName, header, juce::Justification::centredLeft);

    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String ("v") + JucePlugin_VersionString, header.withTrimmedLeft (130).withWidth (80), juce::Justification::centredLeft);

    for (const auto& group : groups)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (group.bounds.toFloat(), 6.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (group.bounds.toFloat().reduced (0.5f), 6.0f, 1.0f);

        g.setColour (dimText);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (group.title, group.bounds.withHeight (groupTitleHeight).reduced (12, 0), juce::Justification::centredLeft);
    }
}

void InfiniteBowEditor::resized()
{
    auto area = getLocalBounds().reduced (margin);

    auto header = area.removeFromTop (headerHeight);
    tooltipsButton.setBounds (header.removeFromRight (100).withSizeKeepingCentre (100, 26));
    header.removeFromRight (24);
    nylonButton.setBounds (header.removeFromRight (72).withSizeKeepingCentre (72, 28));
    steelButton.setBounds (header.removeFromRight (72).withSizeKeepingCentre (72, 28));
    stringsLabel.setBounds (header.removeFromRight (62).withSizeKeepingCentre (62, 28));
    header.removeFromRight (12);
    soundBox.setBounds (header.removeFromRight (190).withSizeKeepingCentre (190, 28));
    soundLabel.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 28));

    stringView.setBounds (area.removeFromTop (displayHeight));
    area.removeFromTop (12);

    int total = 0;
    for (const auto& group : groups)
        total += (int) group.faders.size();

    const int available = area.getWidth() - groupGap * ((int) groups.size() - 1);
    const int columnWidth = available / juce::jmax (1, total);

    for (auto& group : groups)
    {
        group.bounds = area.removeFromLeft (columnWidth * (int) group.faders.size());
        area.removeFromLeft (groupGap);

        auto inner = group.bounds.withTrimmedTop (groupTitleHeight).reduced (0, 6);
        for (auto* fader : group.faders)
        {
            auto column = inner.removeFromLeft (columnWidth);
            fader->label.setBounds (column.removeFromTop (labelHeight));
            fader->slider.setBounds (column.reduced (4, 2));
        }
    }
}
