#include "PluginEditor.h"

namespace
{
    constexpr float dimmed = 0.55f;   // switched-off controls stay readable

    juce::Font uiFont (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 4); }

#if WM_VARIANT >= 3
    /** Note names as players write ranges: Bb and Eb rather than A# and D#. */
    juce::String rangeNoteName (int note)
    {
        static const char* names[] { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (names[((note % 12) + 12) % 12]) + juce::String (note / 12 - 1);
    }

    juce::String rangeText (const wm::NoteRange& r) { return rangeNoteName (r.low) + " to " + rangeNoteName (r.high); }

    /** The on-screen keyboard, with the keys outside the playable range greyed
        out and a marker where the range starts and ends. */
    class RangeKeyboard final : public juce::MidiKeyboardComponent
    {
    public:
        using juce::MidiKeyboardComponent::MidiKeyboardComponent;

        void setRange (const wm::NoteRange& r, bool limited)
        {
            if (r.low == range.low && r.high == range.high && limited == isLimited)
                return;
            range = r;
            isLimited = limited;
            repaint();
        }

        void setMarkerColour (juce::Colour c)   { marker = c; repaint(); }

        bool isSilent (int note) const noexcept { return isLimited && ! range.contains (note); }

        void paint (juce::Graphics& g) override
        {
            juce::MidiKeyboardComponent::paint (g);
            if (! isLimited)
                return;

            // A bar at each end of the range, with the note's name, so the cut-off is easy to find.
            const auto drawMarker = [&] (int note, bool lowEnd)
            {
                if (note < getRangeStart() || note > getRangeEnd())
                    return;
                const auto key = getRectangleForKey (note);
                const float x = lowEnd ? key.getX() : key.getRight();
                g.setColour (marker);
                g.fillRect (juce::Rectangle<float> (x - 1.5f, 0.0f, 3.0f, (float) getHeight()));
                const auto name = rangeNoteName (note);
                g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
                const float w = 30.0f;
                const juce::Rectangle<float> tag (lowEnd ? x + 2.0f : x - 2.0f - w, (float) getHeight() - 16.0f, w, 14.0f);
                g.setColour (marker);
                g.fillRoundedRectangle (tag, 3.0f);
                g.setColour (juce::Colours::black);
                g.drawText (name, tag, juce::Justification::centred);
            };
            drawMarker (range.low, true);
            drawMarker (range.high, false);
        }

    protected:
        void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                            juce::Colour lineColour, juce::Colour textColour) override
        {
            juce::MidiKeyboardComponent::drawWhiteNote (note, g, area, isDown, isOver, lineColour, textColour);
            if (isSilent (note))
            {
                g.setColour (juce::Colour (0xff7a7a7a).withAlpha (0.55f));
                g.fillRect (area.reduced (0.5f, 0.0f));
            }
        }

        void drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                            juce::Colour fill) override
        {
            juce::MidiKeyboardComponent::drawBlackNote (note, g, area, isDown, isOver, fill);
            if (isSilent (note))
            {
                g.setColour (juce::Colour (0xff9a9a9a).withAlpha (0.55f));
                g.fillRect (area);
            }
        }

    private:
        wm::NoteRange range;
        bool isLimited = false;
        juce::Colour marker { 0xffff7a00 };
    };
#endif

    const char* exciterName (int e) { return e == 0 ? "Jet" : e == 1 ? "Reed" : "Lips"; }

    void styleCaption (juce::Label& l, float size, bool bold)
    {
        l.setFont (uiFont (size, bold));
        l.setJustificationType (juce::Justification::centredLeft);
        l.setInterceptsMouseClicks (false, false);
    }

    void fillInstrumentMenu (juce::ComboBox& box)
    {
        const auto& lib = wm::instrumentLibrary();
        box.addSectionHeading ("Eastern");
        for (size_t i = 0; i < lib.size(); ++i)
            if (lib[i].region == wm::Region::eastern)
                box.addItem (lib[i].name, (int) i + 1);
        box.addSectionHeading ("Western");
        for (size_t i = 0; i < lib.size(); ++i)
            if (lib[i].region == wm::Region::western)
                box.addItem (lib[i].name, (int) i + 1);
    }
}

//==============================================================================
Theme Theme::creamsicle()
{
    Theme t;
    t.background = juce::Colour (0xfffbf5ee);
    t.header     = juce::Colour (0xfffffaf4);
    t.panel      = juce::Colour (0xfffffdfa);
    t.panelEdge  = juce::Colour (0xffeadbca);
    t.accent     = juce::Colour (0xffff7a00);
    t.accentSoft = juce::Colour (0xffffc48a);
    t.text       = juce::Colours::black;
    t.dimText    = juce::Colour (0xff2e2116);
    t.knobBody   = juce::Colour (0xfffffdf8);
    t.knobTrack  = juce::Colour (0xffefe0d0);
    t.field      = juce::Colours::white;
    t.fieldText  = juce::Colours::black;
    t.scopeLine  = juce::Colour (0xffe56500);
    t.scopeFill  = juce::Colour (0x33ff7a00);
    t.whiteKey   = juce::Colour (0xfffffdf8);
    t.blackKey   = juce::Colour (0xff1a1a1a);
    return t;
}

Theme Theme::dark()
{
    Theme t;
    t.background = juce::Colour (0xff121010);
    t.header     = juce::Colour (0xff171413);
    t.panel      = juce::Colour (0xff1c1918);
    t.panelEdge  = juce::Colour (0xff332d29);
    t.accent     = juce::Colour (0xffff8a1f);
    t.accentSoft = juce::Colour (0xff7a4a20);
    t.text       = juce::Colour (0xfffff0e0);
    t.dimText    = juce::Colour (0xffd8c2aa);
    t.knobBody   = juce::Colour (0xff292421);
    t.knobTrack  = juce::Colour (0xff38312c);
    t.field      = juce::Colour (0xff25211e);
    t.fieldText  = juce::Colour (0xfffff0e0);
    t.scopeLine  = juce::Colour (0xffff9a3d);
    t.scopeFill  = juce::Colour (0x33ff8a1f);
    t.whiteKey   = juce::Colour (0xffeadccd);
    t.blackKey   = juce::Colour (0xff0b0908);
    return t;
}

//==============================================================================
void WindLookAndFeel::apply (const Theme& th)
{
    t = th;
    setColourScheme ({ t.background, t.panel, t.field, t.panelEdge, t.text, t.accent, t.fieldText, t.accentSoft, t.text });

    setColour (juce::ResizableWindow::backgroundColourId, t.background);
    setColour (juce::Label::textColourId, t.text);
    setColour (juce::Slider::textBoxTextColourId, t.text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, t.accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, t.knobTrack);
    setColour (juce::Slider::thumbColourId, t.accent);
    setColour (juce::ComboBox::backgroundColourId, t.field);
    setColour (juce::ComboBox::textColourId, t.fieldText);
    setColour (juce::ComboBox::outlineColourId, t.text.withAlpha (0.18f));
    setColour (juce::ComboBox::arrowColourId, t.text);
    setColour (juce::PopupMenu::backgroundColourId, t.field);
    setColour (juce::PopupMenu::textColourId, t.fieldText);
    setColour (juce::PopupMenu::headerTextColourId, t.accent);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextButton::buttonColourId, t.field);
    setColour (juce::TextButton::buttonOnColourId, t.accent);
    setColour (juce::TextButton::textColourOffId, t.fieldText);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ToggleButton::textColourId, t.text);
    setColour (juce::ToggleButton::tickColourId, t.text);
    setColour (juce::ToggleButton::tickDisabledColourId, t.text.withAlpha (0.6f));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colours::black);
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::MidiKeyboardComponent::whiteNoteColourId, t.whiteKey);
    setColour (juce::MidiKeyboardComponent::blackNoteColourId, t.blackKey);
    setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, t.text.withAlpha (0.18f));
    setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, t.accent.withAlpha (0.35f));
    setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, t.accent);
    setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colours::black);
    setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, t.panel);
    setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, t.text);
    setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    setColour (juce::FileBrowserComponent::currentPathBoxBackgroundColourId, t.field);
    setColour (juce::FileBrowserComponent::filenameBoxBackgroundColourId, t.field);
}

void WindLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcRadius = radius - 3.0f;
    const float angle = start + pos * (end - start);

    // Track and value arcs. Bipolar knobs (gain, body) fill from the centre.
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, start, end, true);
    g.setColour (t.knobTrack);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;
    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (s.isEnabled() ? t.accent : t.knobTrack);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // A domed cap: a side wall, a top face lit from the upper left, and a soft shadow.
    const float bodyR = radius * 0.68f;
    const auto cap = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        g.fillEllipse (cap.translated (1.0f, 3.0f).expanded ((float) i));
    }
    g.setColour (t.knobBody.darker (0.22f));
    g.fillEllipse (cap.translated (0.0f, 2.0f));
    g.setGradientFill (juce::ColourGradient (t.knobBody.brighter (0.25f), cap.getX() + bodyR * 0.6f, cap.getY() + bodyR * 0.45f,
                                             t.knobBody.darker (0.14f), cap.getRight(), cap.getBottom(), true));
    g.fillEllipse (cap);
    g.setColour (t.text.withAlpha (0.10f));
    g.drawEllipse (cap, 0.8f);

    g.setColour (t.text);
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.4f, -bodyR + 3.0f, 2.8f, bodyR * 0.46f, 1.4f);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void WindLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                        juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
        return;
    }

    // The morph bar: a groove from A to B, filled to the knob.
    const float cy = (float) y + (float) h * 0.5f;
    const auto groove = juce::Rectangle<float> ((float) x, cy - 3.0f, (float) w, 6.0f);
    g.setColour (t.knobTrack);
    g.fillRoundedRectangle (groove, 3.0f);
    g.setColour (t.accent);
    g.fillRoundedRectangle (groove.withRight (pos), 3.0f);

    g.setColour (t.text.withAlpha (0.3f));
    for (int i = 1; i < 4; ++i)   // quarter marks
        g.fillEllipse ((float) x + (float) w * (float) i / 4.0f - 1.5f, cy + 8.0f, 3.0f, 3.0f);

    const float r = 11.0f;
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillEllipse (pos - r, cy - r + 1.5f, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (pos - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (t.accent);
    g.drawEllipse (pos - r, cy - r, r * 2.0f, r * 2.0f, 2.5f);
}

void WindLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& fill, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float radius = juce::jmin (10.0f, r.getHeight() * 0.5f);
    g.setColour (down ? fill.interpolatedWith (t.accent, 0.3f) : over ? fill.interpolatedWith (t.accent, 0.12f) : fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (over ? t.accent : t.text.withAlpha (0.18f));
    g.drawRoundedRectangle (r, radius, 1.0f);
}

void WindLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float alpha = b.isEnabled() ? 1.0f : 0.6f;
    const bool on = b.getToggleState();
    const auto track = juce::Rectangle<float> (2.0f, ((float) b.getHeight() - 15.0f) * 0.5f, 27.0f, 15.0f);
    g.setColour ((on ? t.accent : t.text.withAlpha (over ? 0.36f : 0.26f)).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (track, 7.5f);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.fillEllipse (on ? track.getRight() - 13.0f : track.getX() + 2.0f, track.getY() + 2.0f, 11.0f, 11.0f);

    g.setColour (t.text.withMultipliedAlpha (alpha));
    g.setFont (uiFont (13.0f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (35), juce::Justification::centredLeft, 1, 0.85f);
}

void WindLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    if (! box.getProperties()["big"] || box.isMouseOver (true))
    {
        if (! box.getProperties()["big"])
        {
            g.setColour (t.field);
            g.fillRoundedRectangle (r, 9.0f);
        }
        g.setColour (box.isMouseOver (true) ? t.text.withAlpha (0.45f) : t.text.withAlpha (0.18f));
        g.drawRoundedRectangle (r, 9.0f, 1.0f);
    }

    const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (t.text.withAlpha (0.7f));
    g.strokePath (chevron, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void WindLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

juce::Font WindLookAndFeel::getLabelFont (juce::Label& l)                 { return l.getFont(); }
juce::Font WindLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return uiFont (box.getProperties()["big"] ? 52.0f : 14.0f);
}
juce::Font WindLookAndFeel::getTextButtonFont (juce::TextButton&, int)   { return uiFont (14.0f, true); }
juce::Font WindLookAndFeel::getPopupMenuFont()                           { return uiFont (15.0f); }

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text, const juce::String& tooltip)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setTooltip (tooltip);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setFont (uiFont (13.0f, true));
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    slider.setDoubleClickReturnValue (true, (double) state.getParameterRange (paramId)
                                                .convertFrom0to1 (state.getParameter (paramId)->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

//==============================================================================
void Scope::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (! bare)
    {
        g.setColour (theme.field);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (theme.text.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    }

    processor.copyScope (samples.data(), (int) samples.size());

    // Start on an upward zero crossing so the wave stands still.
    size_t start = 0;
    for (size_t i = 1; i < samples.size() / 3; ++i)
        if (samples[i - 1] < 0.0f && samples[i] >= 0.0f) { start = i; break; }

    const size_t count = samples.size() - samples.size() / 3;
    float peak = 0.05f;
    for (size_t i = 0; i < count; ++i)
        peak = juce::jmax (peak, std::abs (samples[start + i]));

    const auto area = r.reduced (8.0f, 8.0f).withTrimmedTop (10.0f);
    juce::Path wave;
    for (size_t i = 0; i < count; ++i)
    {
        const float px = area.getX() + area.getWidth() * (float) i / (float) (count - 1);
        const float py = area.getCentreY() - samples[start + i] / peak * area.getHeight() * 0.46f;
        if (i == 0) wave.startNewSubPath (px, py);
        else        wave.lineTo (px, py);
    }

    juce::Path fill (wave);
    fill.lineTo (area.getRight(), area.getCentreY());
    fill.lineTo (area.getX(), area.getCentreY());
    fill.closeSubPath();
    if (! bare)
    {
        g.setColour (theme.scopeFill);
        g.fillPath (fill);
    }
    g.setColour (bare ? theme.text.withAlpha (0.55f) : theme.scopeLine);
    g.strokePath (wave, juce::PathStrokeType (1.6f));

    g.setColour (theme.dimText);
    g.setFont (uiFont (12.0f));
    if (! bare)
        g.drawText ("Output", r.reduced (10.0f, 4.0f), juce::Justification::topLeft);
}

//==============================================================================
SlotPanel::SlotPanel (WindMorphProcessor& p, int s) : processor (p), slot (s)
{
    const auto prefix = WindMorphProcessor::slotPrefix (slot);
    const auto& specs = WindMorphProcessor::slotParams();

    exciterLabel.setText ("Exciter", juce::dontSendNotification);
    styleCaption (exciterLabel, 13.0f, true);
    addAndMakeVisible (exciterLabel);

    exciter.addItemList ({ "Jet", "Reed", "Lips" }, 1);
    exciter.setTooltip (specs[0].tooltip);
    addAndMakeVisible (exciter);
    exciterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, prefix + "exciter", exciter);

    // Rows: breath & bore, tone & body, expression.
    for (const char* suffix : { "breath", "bore", "embouchure", "brightness", "damping", "noise",
                                "chiff", "buzz", "bodyFreq", "bodyGain", "level",
                                "vibDepth", "vibRate", "scoop", "attack", "release" })
        for (const auto& spec : specs)
            if (juce::String (spec.suffix) == suffix)
                addAndMakeVisible (knobs.add (new Knob (processor.apvts, prefix + spec.suffix, spec.name, spec.tooltip)));

#if WM_VARIANT >= 1
    const juce::String who = slot == 0 ? "A" : "B";
    onToggle.setButtonText ("Instrument on");
    onToggle.setTooltip ("Instrument on: switch this instrument off to hear the other one on its own, at full fidelity, with the morph out of the way. "
                         "At least one instrument stays on.");
    onToggle.onClick = [this] { processor.setSlotOn (slot, onToggle.getToggleState()); };
    addAndMakeVisible (onToggle);

    refToggle.setButtonText ("Reference");
    refToggle.setTooltip ("Reference: plays recordings of the real instrument (from the Wind Morph Samples folder) instead of, or blended with, the physical model. "
                          "Turn it off to hear the model alone.");
    addAndMakeVisible (refToggle);
    refToggleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, prefix + "refOn", refToggle);

#if WM_VARIANT >= 5
    refAttackToggle.setButtonText ("Model attacks");
    refAttackToggle.setTooltip ("Model attacks: the physical model plays the attacks, slurs and slides, and the recording comes in on held notes, "
                                "so a re-pitched recording never smears an ornament. Off, Ref Mix stays the same throughout.");
    addAndMakeVisible (refAttackToggle);
    refAttackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, prefix + "refAttack", refAttackToggle);
#endif

    refMix.setSliderStyle (juce::Slider::LinearHorizontal);
    refMix.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
    refMix.setTooltip ("Ref Mix: the blend between the physical model (left) and the recordings (right). In the middle you hear both together, "
                       "kept in tune and in step with each other.");
    addAndMakeVisible (refMix);
    refMixLabel.setText ("Ref Mix", juce::dontSendNotification);
    styleCaption (refMixLabel, 13.0f, true);
    addAndMakeVisible (refMixLabel);
    refMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, prefix + "refMix", refMix);

    samplesButton.setButtonText ("Samples...");
    samplesButton.setTooltip ("Samples: choose a different folder of recordings, open the samples folder, or reload after adding files.");
    samplesButton.onClick = [this] { if (onSamplesMenu) onSamplesMenu (slot); };
    addAndMakeVisible (samplesButton);

    styleCaption (refStatus, 12.5f, false);
    addAndMakeVisible (refStatus);
    juce::ignoreUnused (who);
#endif
}

#if WM_VARIANT >= 1
void SlotPanel::refreshState()
{
    const bool on = processor.isSlotOn (slot);
    onToggle.setToggleState (on, juce::dontSendNotification);

    const float alpha = on ? 1.0f : dimmed;
    exciter.setAlpha (alpha);
    exciterLabel.setAlpha (alpha);
    for (auto* k : knobs)
        k->setAlpha (alpha);
    refToggle.setAlpha (alpha);
    refMix.setAlpha (alpha);
    refMixLabel.setAlpha (alpha);
    samplesButton.setAlpha (alpha);
    refStatus.setAlpha (alpha);

    const bool hasExtras = processor.getSoundVersion() >= 1;   // on/off and recordings came with sound 1.1
    for (auto* c : std::initializer_list<juce::Component*> { &onToggle, &refToggle, &refMix, &refMixLabel, &samplesButton })
    {
        c->setEnabled (hasExtras);
        if (! hasExtras)
            c->setAlpha (dimmed);
    }

#if WM_VARIANT >= 5
    const bool hasRefAttack = processor.getSoundVersion() >= 6;   // came with sound 1.6
    refAttackToggle.setEnabled (hasRefAttack);
    refAttackToggle.setAlpha (hasRefAttack ? alpha : dimmed);
#endif

    const auto info = processor.getReferenceInfo (slot);
    const auto name = processor.getSlotName (slot);
    juce::String text;
    if (! hasExtras)
        text = "Instrument on/off and reference recordings start with sound 1.1.";
    else if (info.loading)
        text = "Loading recordings...";
    else if (info.numSamples == 0)
        text = "No recordings in the " + (info.folder.isNotEmpty() ? info.folder : name) + " folder yet. Press Samples...";
    else
        text = juce::String (info.numSamples) + (info.numSamples == 1 ? " recording" : " recordings") + " loaded from the "
               + info.folder + " folder" + (info.customFolder ? " (custom)" : "");
    if (info.numSamples == 0 && ! info.loading && refToggle.getToggleState())
        text += "  (model only)";
    refStatus.setText (text, juce::dontSendNotification);
    refStatus.setColour (juce::Label::textColourId, theme.text);
    refMixLabel.setColour (juce::Label::textColourId, theme.text);
}
#endif

void SlotPanel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (theme.panel);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (theme.panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);

    // Row captions.
    g.setColour (theme.text);
    g.setFont (uiFont (13.0f, true));
    const auto title = juce::String ("INSTRUMENT ") + (slot == 0 ? "A" : "B");
    g.drawText (title, 16, 10, 200, 22, juce::Justification::centredLeft);

    g.setFont (uiFont (12.0f, true));
    g.setColour (theme.dimText);
#if WM_VARIANT >= 1
    const int rows[] = { 44, 152, 260, 368 };
    const char* captions[] = { "BREATH & BORE", "TONE & BODY", "EXPRESSION", "REFERENCE" };
    const int numRows = 4;
#else
    const int rows[] = { 44, 152, 260 };
    const char* captions[] = { "BREATH & BORE", "TONE & BODY", "EXPRESSION" };
    const int numRows = 3;
#endif
    for (int i = 0; i < numRows; ++i)
    {
        g.drawText (captions[i], 16, rows[i], 200, 14, juce::Justification::centredLeft);
        g.setColour (theme.panelEdge.withAlpha (0.8f));
        g.fillRect (130, rows[i] + 7, getWidth() - 146, 1);
        g.setColour (theme.dimText);
    }
}

void SlotPanel::resized()
{
    exciterLabel.setBounds (getWidth() - 236, 10, 60, 24);
    exciter.setBounds (getWidth() - 176, 10, 160, 26);

    // Row 1: Breath Bore Embouchure Brightness Damping Noise
    // Row 2: Chiff Buzz BodyFreq Body Level
    // Row 3: Vibrato VibRate Scoop Attack Release
    const int perRow[] = { 6, 5, 5 };
    const int rowTop[] = { 62, 170, 278 };
    const int knobW = (getWidth() - 24) / 6, knobH = 88;
    int index = 0;
    for (int row = 0; row < 3; ++row)
    {
        const int rowWidth = perRow[row] * knobW;
        const int x0 = (getWidth() - rowWidth) / 2;
        for (int k = 0; k < perRow[row] && index < knobs.size(); ++k, ++index)
            knobs[index]->setBounds (x0 + k * knobW, rowTop[row], knobW, knobH);
    }

#if WM_VARIANT >= 1
    onToggle.setBounds (16, 386, 140, 26);
    refToggle.setBounds (166, 386, 110, 26);
#if WM_VARIANT >= 5
    refAttackToggle.setBounds (286, 386, 140, 26);
#endif
    samplesButton.setBounds (getWidth() - 126, 386, 110, 26);
    refMixLabel.setBounds (16, 414, 64, 26);
    refMix.setBounds (80, 414, getWidth() - 96, 26);
    refStatus.setBounds (16, 444, getWidth() - 32, 20);
#endif
}

#if WM_VARIANT >= 5
//==============================================================================
/** The playing surface: drag the puck left and right to morph from A to B, and
    up and down to blow both instruments harder or softer. */
class MorphPad final : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    explicit MorphPad (WindMorphProcessor& p)
        : processor (p),
          morph (*p.apvts.getParameter ("morph"), [this] (float v) { position = v; repaint(); })
    {
        breath = { p.apvts.getParameter ("a_breath"), p.apvts.getParameter ("b_breath") };
        setTooltip ("Drag left or right to morph from A to B. Drag up or down to blow both instruments harder or softer (the Breath knobs on the Shape page). At the very top a flute jumps to its octave.");
        morph.sendInitialUpdate();
    }

    void setTheme (const Theme& th)  { theme = th; repaint(); }

    bool canMorph() const            { return processor.isSlotOn (0) && processor.isSlotOn (1); }

    void paint (juce::Graphics& g) override
    {
        const auto area = travel();
        g.setColour (theme.text.withAlpha (0.25f));
        const float dashes[] { 2.0f, 6.0f };
        g.drawDashedLine ({ area.getCentreX(), area.getY(), area.getCentreX(), area.getBottom() }, dashes, 2);
        g.drawDashedLine ({ area.getX(), area.getCentreY(), area.getRight(), area.getCentreY() }, dashes, 2);
        g.setColour (theme.text);
        g.setFont (uiFont (13.0f, true));
        g.drawText ("More breath", getLocalBounds().withHeight (40), juce::Justification::centred);
        g.drawText ("Less breath", getLocalBounds().removeFromBottom (40), juce::Justification::centred);

        const auto puck = juce::Rectangle<float> (96.0f, 96.0f).withCentre (puckCentre());
        for (int i = 6; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.035f));
            g.fillEllipse (puck.translated (0.0f, 8.0f).expanded ((float) i));
        }
        g.setGradientFill (juce::ColourGradient (theme.knobBody.brighter (0.2f), puck.getX() + 30.0f, puck.getY() + 24.0f,
                                                 theme.knobBody.darker (0.14f), puck.getRight(), puck.getBottom(), true));
        g.fillEllipse (puck);
        g.setColour (theme.text);
        const int b = juce::roundToInt (position * 100.0f);
        g.setFont (uiFont (22.0f, true));
        g.drawText (juce::String (100 - b) + " : " + juce::String (b), puck.translated (0.0f, -7.0f), juce::Justification::centred);
        g.setFont (uiFont (12.0f, true));
        g.drawText ("Morph", puck.translated (0.0f, 17.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& ev) override
    {
        startY = ev.position.y;
        for (size_t i = 0; i < 2; ++i)
        {
            startBreath[i] = breath[i]->getValue();
            breath[i]->beginChangeGesture();
        }
        morph.beginGesture();
        mouseDrag (ev);
    }

    void mouseDrag (const juce::MouseEvent& ev) override
    {
        const auto area = travel();
        if (canMorph())
            morph.setValueAsPartOfGesture (juce::jlimit (0.0f, 1.0f, (ev.position.x - area.getX()) / area.getWidth()));
        const float up = (startY - ev.position.y) / area.getHeight();
        for (size_t i = 0; i < 2; ++i)
            breath[i]->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startBreath[i] + up));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        morph.endGesture();
        for (auto* v : breath)
            v->endChangeGesture();
    }

private:
    juce::Rectangle<float> travel() const   { return getLocalBounds().toFloat().reduced (60.0f, 52.0f); }

    juce::Point<float> puckCentre() const
    {
        const auto area = travel();
        const float v = 0.5f * (breath[0]->getValue() + breath[1]->getValue());
        return { area.getX() + area.getWidth() * position, area.getBottom() - area.getHeight() * v };
    }

    WindMorphProcessor& processor;
    Theme theme = Theme::creamsicle();
    float position = 0.0f, startY = 0.0f;
    std::array<juce::RangedAudioParameter*, 2> breath {};
    std::array<float, 2> startBreath {};
    juce::ParameterAttachment morph;
};
#endif

//==============================================================================
/** The interface at its design size; the editor scales it to the window. */
class WindMorphEditor::Content final : public juce::Component
{
public:
    explicit Content (WindMorphEditor& e)
        : editor (e), processor (e.processor),
          scope (processor),
          slotA (processor, 0), slotB (processor, 1),
          wheel (processor.apvts, "morphWheel", "Mod Wheel", "Mod Wheel: how far the mod wheel moves the morph, added to the Morph slider. Negative values move it back towards A."),
          glide (processor.apvts, "glide", "Glide", "Glide: how long a legato slide between notes takes (Mono mode)."),
          velocity (processor.apvts, "velocitySens", "Velocity", "Velocity: how much key velocity changes the breath, when Breath Source is Velocity."),
          bend (processor.apvts, "bendRange", "Bend", "Bend: pitch-bend range in semitones."),
          reverbMix (processor.apvts, "reverbMix", "Reverb", "Reverb: how much room is heard around the instrument."),
          reverbSize (processor.apvts, "reverbSize", "Room", "Room: the size of the room."),
          gain (processor.apvts, "gain", "Gain", "Gain: overall output level."),
#if WM_VARIANT >= 2
          tradition (processor.apvts, "tradition", "Tradition",
                     "Tradition: how much of each Eastern instrument's traditional playing you hear: its grace notes, slurs (enbai, meend), "
                     "the shakuhachi's quickening yuri vibrato, breath vibrato, and the veiled sound of half-holed notes outside its natural scale. "
                     "0% plays the instrument plainly. Western instruments are not affected."),
          drone (processor.apvts, "drone", "Drone",
                 "Drone: level of the hulusi's drone pipe, which sounds the key note for as long as you play (Mono mode)."),
#endif
#if WM_VARIANT >= 5
          dimoTension (processor.apvts, "dimoTension", "Dimo",
                       "Dimo tension: how tightly the dizi's membrane is stretched. Looser buzzes more and lower, tighter is "
                       "cleaner and sweeter; 50% is the tension fitted to recordings. How much you hear of it is the Buzz knob on the Shape page. "
                       "It works with sound 1.10 and an instrument that has a dimo (the dizi)."),
#endif
          keyboard (processor.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        // Header.
        title.setText (juce::String (PluginConfig::displayName).toUpperCase(), juce::dontSendNotification);
        styleCaption (title, 26.0f, true);
        subtitle.setText (PluginConfig::updatesInPlace ? juce::String ("physical-model winds, east & west   v") + JucePlugin_VersionString
                                                       : juce::String ("physical-model winds, east & west"), juce::dontSendNotification);
        styleCaption (subtitle, 13.0f, false);
        addAndMakeVisible (title);
        addAndMakeVisible (subtitle);

        prevPatch.setButtonText ("<");
        nextPatch.setButtonText (">");
        prevPatch.setTooltip ("Previous patch");
        nextPatch.setTooltip ("Next patch");
        patchButton.setTooltip ("Patch: choose a factory patch (Eastern, Western, Morphs) or one you saved. You can also drag a .wmpatch file onto the window.");
        savePatch.setButtonText ("Save Patch...");
        savePatch.setTooltip ("Save Patch: saves both instruments, the morph and the performance settings to a .wmpatch file.");
        loadPatch.setButtonText ("Load Patch...");
        loadPatch.setTooltip ("Load Patch: opens a .wmpatch file.");
        darkMode.setButtonText ("Dark mode");
        darkMode.setTooltip ("Dark mode: switches between the creamsicle skin and the dark skin. New instances open in the last skin you chose.");
        tooltips.setButtonText ("Tooltips");
        tooltips.setTooltip ("Tooltips: show an explanation when hovering over a control.");
        for (auto* c : std::initializer_list<juce::Component*> { &prevPatch, &patchButton, &nextPatch, &savePatch, &loadPatch, &darkMode, &tooltips })
            addAndMakeVisible (c);

        prevPatch.onClick  = [this] { editor.stepPatch (-1); };
        nextPatch.onClick  = [this] { editor.stepPatch (1); };
        patchButton.onClick = [this] { editor.showPatchMenu(); };
        savePatch.onClick  = [this] { editor.chooseSavePatch(); };
        loadPatch.onClick  = [this] { editor.chooseLoadPatch(); };
        darkMode.onClick   = [this] { editor.setDarkMode (darkMode.getToggleState()); };
        tooltips.onClick   = [this]
        {
            processor.setTooltipsEnabled (tooltips.getToggleState());
            editor.applyTheme();
        };

#if WM_VARIANT >= 5
        // Which version's sound the project plays with.
        soundLabel.setText ("Sound", juce::dontSendNotification);
        styleCaption (soundLabel, 12.5f, true);
        soundLabel.setJustificationType (juce::Justification::centredRight);
        const char* what[] { "the original", "realism, references", "Eastern playing", "traditional ranges",
                             "measured western", "measured Eastern", "living Eastern", "quicker attacks", "steadier starts", "breath dynamics, fuller reeds",
                             "open-pipe flutes, living dimo" };
        for (int v = PluginConfig::latestSound; v >= 0; --v)
            soundBox.addItem (juce::String (PluginConfig::soundNames[v]) + ": " + what[v]
                                  + (v == PluginConfig::latestSound ? "  (newest)" : ""), v + 1);
        soundBox.setTooltip ("Sound: which version of Wind Morph this project plays like. Every project keeps the sound it was made with, "
                             "so updating the plugin never changes a saved song; new instances start on the newest. "
                             "Choose a newer one to bring this project up to date (controls the chosen sound doesn't use are dimmed).");
        soundBox.onChange = [this]
        {
            const int id = soundBox.getSelectedId();
            if (id > 0 && id - 1 != processor.getSoundVersion())
                processor.setSoundVersion (id - 1);
        };
        addAndMakeVisible (soundLabel);
        addAndMakeVisible (soundBox);
#endif

        // Instrument cards.
        for (int s = 0; s < 2; ++s)
        {
            auto& box = instrumentBox[s];
            fillInstrumentMenu (box);
            box.setTooltip (juce::String ("Instrument ") + (s == 0 ? "A" : "B")
                            + ": loads a built-in instrument into this slot. Every knob below can then be changed.");
            box.onChange = [this, s]
            {
                const int id = instrumentBox[s].getSelectedId();
                if (id > 0)
                    processor.loadInstrument (s, id - 1);
            };
            addAndMakeVisible (box);

            styleCaption (instrumentInfo[s], 12.5f, false);
            instrumentInfo[s].setJustificationType (juce::Justification::topLeft);
            instrumentInfo[s].setMinimumHorizontalScale (1.0f);
            addAndMakeVisible (instrumentInfo[s]);

            styleCaption (instrumentFacts[s], 12.5f, true);
            addAndMakeVisible (instrumentFacts[s]);
        }

        addAndMakeVisible (scope);

        morph.setSliderStyle (juce::Slider::LinearHorizontal);
        morph.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        morph.setTooltip ("Morph: blends from instrument A to instrument B. Between two instruments of the same kind (say dizi and xiao) the "
                          "physical model itself changes shape; between different kinds both models play, kept in phase, while their shared "
                          "character crossfades. Automatable, and the mod wheel can move it too.");
        addAndMakeVisible (morph);
        morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, "morph", morph);

        styleCaption (morphReadout, 15.0f, true);
        morphReadout.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (morphReadout);
        styleCaption (morphLabelA, 13.0f, true);
        styleCaption (morphLabelB, 13.0f, true);
        morphLabelB.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (morphLabelA);
        addAndMakeVisible (morphLabelB);

        addAndMakeVisible (slotA);
        addAndMakeVisible (slotB);
#if WM_VARIANT >= 1
        slotA.onSamplesMenu = slotB.onSamplesMenu = [this] (int s) { editor.showSamplesMenu (s); };
#endif

        // Performance.
        playModeLabel.setText ("Play Mode", juce::dontSendNotification);
        breathLabel.setText ("Breath Source", juce::dontSendNotification);
        for (auto* l : { &playModeLabel, &breathLabel })
        {
            styleCaption (*l, 13.0f, true);
            l->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (*l);
        }
        playMode.addItemList ({ "Mono (legato)", "Poly" }, 1);
        playMode.setTooltip ("Play Mode: Mono plays one note at a time like a real wind instrument; overlapping notes slur without a new attack. Poly plays chords (sheng).");
        breathSource.addItemList ({ "Velocity", "Breath (CC2)", "Expression (CC11)", "Aftertouch" }, 1);
        breathSource.setTooltip ("Breath Source: what controls how hard each note is blown. Velocity uses the key velocity; a breath controller (CC2), expression pedal (CC11) or aftertouch shape the breath continuously, the most expressive way to play.");
        addAndMakeVisible (playMode);
        addAndMakeVisible (breathSource);
        playModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "playMode", playMode);
        breathAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "breathSource", breathSource);

        for (auto* k : { &wheel, &glide, &velocity, &bend, &reverbMix, &reverbSize, &gain })
            addAndMakeVisible (*k);

#if WM_VARIANT >= 2
        // Eastern playing.
        tuningLabel.setText ("Tuning", juce::dontSendNotification);
        tonicLabel.setText ("Tonic", juce::dontSendNotification);
        for (auto* l : { &tuningLabel, &tonicLabel })
        {
            styleCaption (*l, 13.0f, true);
            l->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (*l);
        }
        tuning.addItemList ({ "Equal", "Traditional" }, 1);
        tuning.setTooltip ("Tuning: Equal plays every note in equal temperament, in tune with other instruments. Traditional bends each "
                           "scale degree of an Eastern instrument to its tradition's intonation: Chinese pure fifths, Hindustani just "
                           "intonation, the ney's makam (neutral 3rd and 7th), Armenian and Japanese tunings. Measured from the Tonic.");
        tonic.addItemList ({ "Instrument's key", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
        tonic.setTooltip ("Tonic: the home note of the music. It decides which notes are open (natural) fingerings and which are "
                          "half-holed, where traditional intonation is measured from, and the drone's pitch. Instrument's key uses each "
                          "instrument's own (shakuhachi D, duduk A, ...).");
        addAndMakeVisible (tuning);
        addAndMakeVisible (tonic);
        tuningAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "tuning", tuning);
        tonicAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "tonic", tonic);
        addAndMakeVisible (tradition);
        addAndMakeVisible (drone);

        styleCaption (traditionInfo, 12.5f, false);
        traditionInfo.setJustificationType (juce::Justification::topLeft);
        traditionInfo.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (traditionInfo);
#endif

#if WM_VARIANT >= 3
        keyboard.setAvailableRange (33, 108);   // A1 to C8: every instrument's whole range fits
        rangeLabel.setText ("RANGE", juce::dontSendNotification);
        styleCaption (rangeLabel, 12.5f, true);
        addAndMakeVisible (rangeLabel);
        rangeMode.addItemList ({ "Traditional", "Any note" }, 1);
        rangeMode.setTooltip ("Range: Traditional plays only the notes the real instrument can play (sounding pitch); "
                              "keys outside are greyed out and silent. While morphing, the range moves from A's to B's. "
                              "Any note plays the whole keyboard.");
        rangeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "range", rangeMode);
        addAndMakeVisible (rangeMode);
        styleCaption (rangeInfo, 12.5f, false);
        rangeInfo.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (rangeInfo);
#else
        keyboard.setAvailableRange (36, 96);
#endif
        keyboard.setOctaveForMiddleC (4);   // same note names as the instrument ranges
        keyboard.setScrollButtonsVisible (false);
        keyboard.setWantsKeyboardFocus (false);
        addAndMakeVisible (keyboard);

        styleCaption (status, 13.0f, true);
        status.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (status);

#if WM_VARIANT >= 5
        setUpModern();
#endif
        setSize (baseWidth, baseHeight);
    }

    void applyTheme (const Theme& th)
    {
        theme = th;
#if WM_VARIANT >= 5
        soundLabel.setColour (juce::Label::textColourId, th.text);
#endif
        for (auto* l : { &title, &subtitle, &morphReadout, &morphLabelA, &morphLabelB, &playModeLabel, &breathLabel, &status,
                         &instrumentInfo[0], &instrumentInfo[1], &instrumentFacts[0], &instrumentFacts[1] })
            l->setColour (juce::Label::textColourId, th.text);
#if WM_VARIANT >= 2
        for (auto* l : { &tuningLabel, &tonicLabel, &traditionInfo })
            l->setColour (juce::Label::textColourId, th.text);
#endif
#if WM_VARIANT >= 3
        for (auto* l : { &rangeLabel, &rangeInfo })
            l->setColour (juce::Label::textColourId, th.text);
        keyboard.setMarkerColour (th.accent);
#endif
        title.setColour (juce::Label::textColourId, th.text);
        subtitle.setColour (juce::Label::textColourId, th.dimText);
        scope.setTheme (th);
        slotA.setTheme (th);
        slotB.setTheme (th);
        keyboard.repaint();
        repaint();
    }

    void refresh()
    {
        darkMode.setToggleState (processor.isDarkMode(), juce::dontSendNotification);
        tooltips.setToggleState (processor.areTooltipsEnabled(), juce::dontSendNotification);
        const int sound = processor.getSoundVersion();
        juce::ignoreUnused (sound);
#if WM_VARIANT >= 5
        soundBox.setSelectedId (sound + 1, juce::dontSendNotification);
#endif

        const auto patchName = processor.getPatchName();
        patchButton.setButtonText ((patchName.isNotEmpty() ? patchName : juce::String ("Untitled")) + juce::String::fromUTF8 ("  \xe2\x96\xbe"));

        for (int s = 0; s < 2; ++s)
        {
            const auto name = processor.getSlotName (s);
            const int index = wm::findInstrument (name.toStdString());
            instrumentBox[s].setSelectedId (index + 1, juce::dontSendNotification);
            if (index < 0)
                instrumentBox[s].setText (name.isNotEmpty() ? name : juce::String ("Custom"), juce::dontSendNotification);

            const auto p = processor.getSlot (s);
            juce::String facts = exciterName (p.exciter);
            if (p.exciter == 1)
                facts << (p.bore > 0.66f ? ", cylindrical" : p.bore < 0.33f ? ", conical" : ", mixed bore");
            if (index >= 0)
            {
                const auto& def = wm::instrumentLibrary()[(size_t) index];
#if WM_VARIANT >= 3
                wm::NoteRange r;
                if (processor.getSlotRange (s, r))
                    facts << "   |   " << rangeText (r);
#else
                facts << "   |   " << noteName (def.lowNote) << " to " << noteName (def.highNote);
#endif
                instrumentInfo[s].setText (def.description, juce::dontSendNotification);
            }
            else
                instrumentInfo[s].setText ({}, juce::dontSendNotification);
#if WM_VARIANT >= 4
            if (const auto* r = wm::findRadiation (name.toStdString(), processor.getSoundVersion()))
                facts << (r->voiced ? "   |   voiced" : "   |   measured");
#endif
            if (processor.isSlotEdited (s))
                facts << "   |   edited";
            instrumentFacts[s].setText (facts, juce::dontSendNotification);
        }
        morphLabelA.setText ("A: " + processor.getSlotName (0), juce::dontSendNotification);
        morphLabelB.setText ("B: " + processor.getSlotName (1), juce::dontSendNotification);
        status.setText (editor.statusMessage, juce::dontSendNotification);
#if WM_VARIANT >= 1
        slotA.refreshState();
        slotB.refreshState();
        morph.setEnabled (processor.isSlotOn (0) && processor.isSlotOn (1));
        morph.setAlpha (morph.isEnabled() ? 1.0f : dimmed);
#endif
#if WM_VARIANT >= 2
        {
            juce::String info;
            for (int s = 0; s < 2; ++s)
            {
                const auto name = processor.getSlotName (s);
                const juce::String notes (wm::traditionNotes (name.toStdString()));
                info << (s == 0 ? "A  " : "B  ") << name << ": "
                     << (notes.isNotEmpty() ? notes : juce::String ("western instrument, played as in Wind Morph 2")) << "\n";
            }
            if (sound < 2)
                info = "Eastern playing starts with sound 1.2: this project plays every instrument as Wind Morph 1.0/1.1 did. "
                       "Choose a newer Sound at the top to use it.";
            traditionInfo.setText (info.trimEnd(), juce::dontSendNotification);
            for (auto* c : std::initializer_list<juce::Component*> { &tradition, &drone, &tuning, &tonic, &tuningLabel, &tonicLabel })
            {
                c->setEnabled (sound >= 2);
                c->setAlpha (sound >= 2 ? 1.0f : dimmed);
            }
        }
#endif
#if WM_VARIANT >= 5
        refreshModern();
#endif
        updateMorphReadout();
    }

#if WM_VARIANT >= 3
    /** Greys out the keys the instrument can't play, and says where the range is. */
    void forgetSkippedNotes()
    {
        int note = -1;
        seenSkips = processor.getSkippedNotes (note);
        skippedUntil = 0;
    }

    void updateRange()
    {
        const bool limited = processor.isRangeLimited();
        const auto r = processor.getPlayableRange();
        keyboard.setRange (r, limited);

        juce::String text;
        const bool hasRanges = processor.getSoundVersion() >= 3;
        rangeMode.setEnabled (hasRanges);
        rangeMode.setAlpha (hasRanges ? 1.0f : dimmed);
        if (! hasRanges)
            text = "Ranges start with sound 1.3: this project plays every note, as it always did. Choose a newer Sound at the top to use them.";
        else if (! limited)
            text = "Any note: the whole keyboard plays, beyond what the real instruments can reach.";
        else
        {
            wm::NoteRange a, b;
            const bool hasA = processor.getSlotRange (0, a), hasB = processor.getSlotRange (1, b);
            const bool onA = processor.isSlotOn (0) && hasA, onB = processor.isSlotOn (1) && hasB;
            const auto nameA = processor.getSlotName (0), nameB = processor.getSlotName (1);
            if (onA && onB)
                text << "Plays " << rangeText (r) << " at this morph   (A " << nameA << ": " << rangeText (a)
                     << ",  B " << nameB << ": " << rangeText (b) << ").   Greyed keys are silent.";
            else if (onA || onB)
            {
                const auto& one = onA ? a : b;
                text << "Plays " << rangeText (r) << ", like a real " << (onA ? nameA : nameB).toLowerCase()
                     << " (" << one.basis << ").   Greyed keys are silent.";
            }
            else
                text = "No traditional range for a custom instrument: every note plays.";
        }
        // Say why a key was silent, for a few seconds after it was played.
        int skipped = -1;
        const int count = processor.getSkippedNotes (skipped);
        if (count != seenSkips)
        {
            seenSkips = count;
            skippedUntil = juce::Time::getMillisecondCounter() + 4000;
        }
        const bool warn = hasRanges && limited && skipped >= 0 && ! r.contains (skipped)
                           && juce::Time::getMillisecondCounter() < skippedUntil;
        if (warn)
            text = noteName (skipped) + " is outside the range, so it made no sound. Play " + rangeText (r)
                   + ", or set Range to Any note.";
        rangeInfo.setFont (uiFont (13.0f, warn));
        rangeInfo.setText (text, juce::dontSendNotification);
    }
#endif

    void updateMorphReadout()
    {
#if WM_VARIANT >= 5
        tickModern();
#endif
#if WM_VARIANT >= 3
        updateRange();
#endif
        const float m = processor.getHeardMorph();
        const int b = juce::roundToInt (m * 100.0f);
        const auto a = processor.getSlotName (0), bn = processor.getSlotName (1);
#if WM_VARIANT >= 1
        if (! processor.isSlotOn (1))
        {
            morphReadout.setText (a + " on its own", juce::dontSendNotification);
            scope.repaint();
            return;
        }
        if (! processor.isSlotOn (0))
        {
            morphReadout.setText (bn + " on its own", juce::dontSendNotification);
            scope.repaint();
            return;
        }
#endif
        morphReadout.setText ("MORPH   " + a + " " + juce::String (100 - b) + "%   " + bn + " " + juce::String (b) + "%",
                              juce::dontSendNotification);
        scope.repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme.background);
#if WM_VARIANT >= 5
        paintModern (g);
        return;
#endif

        // Header band: flat, with a fine accent line under it.
        auto header = getLocalBounds().removeFromTop (64).toFloat();
        g.setColour (theme.header);
        g.fillRect (header);
        g.setColour (theme.accent);
        g.fillRect (header.removeFromBottom (2.0f));

        // Instrument cards and performance panel.
        for (const auto& card : { cardA, cardB, perfArea })
        {
            g.setColour (theme.panel);
            g.fillRoundedRectangle (card.toFloat(), 12.0f);
            g.setColour (theme.panelEdge);
            g.drawRoundedRectangle (card.toFloat().reduced (0.5f), 12.0f, 1.0f);
        }

        // A and B badges.
        for (int s = 0; s < 2; ++s)
        {
            const auto card = s == 0 ? cardA : cardB;
            const auto badge = juce::Rectangle<float> ((float) card.getX() + 14.0f, (float) card.getY() + 12.0f, 30.0f, 30.0f);
            g.setColour (theme.accent);
            g.fillEllipse (badge);
            g.setColour (juce::Colours::black);
            g.setFont (uiFont (17.0f, true));
            g.drawText (s == 0 ? "A" : "B", badge, juce::Justification::centred);
        }

        g.setColour (theme.text);
        g.setFont (uiFont (13.0f, true));
        g.drawText ("PERFORMANCE", perfArea.getX() + 16, perfArea.getY() + 8, 200, 16, juce::Justification::centredLeft);
#if WM_VARIANT >= 2
        g.drawText ("EASTERN PLAYING", perfArea.getX() + 16, perfArea.getY() + 104, 200, 16, juce::Justification::centredLeft);
        g.setColour (theme.panelEdge);
        g.drawHorizontalLine (perfArea.getY() + 96, (float) perfArea.getX() + 12.0f, (float) perfArea.getRight() - 12.0f);
#endif
    }

    void resized() override
    {
#if WM_VARIANT >= 5
        resizedModern();
        return;
#endif
        // Header.
        title.setBounds (20, 6, 230, 32);
        subtitle.setBounds (22, 36, 260, 18);
        prevPatch.setBounds (300, 16, 32, 32);
        patchButton.setBounds (336, 16, 250, 32);
        nextPatch.setBounds (590, 16, 32, 32);
        savePatch.setBounds (636, 16, 118, 32);
        loadPatch.setBounds (760, 16, 118, 32);
#if WM_VARIANT >= 5
        // Two rows inside the header bar: the switches, then the sound version.
        darkMode.setBounds (946, 5, 104, 24);
        tooltips.setBounds (1056, 5, 104, 24);
        soundLabel.setBounds (884, 33, 58, 24);
        soundBox.setBounds (946, 33, 214, 24);
#else
        darkMode.setBounds (930, 18, 110, 28);
        tooltips.setBounds (1050, 18, 110, 28);
#endif

        // Morph strip.
        cardA = { 16, 76, 300, 168 };
        cardB = { baseWidth - 316, 76, 300, 168 };
        for (int s = 0; s < 2; ++s)
        {
            const auto card = s == 0 ? cardA : cardB;
            instrumentBox[s].setBounds (card.getX() + 54, card.getY() + 12, card.getWidth() - 68, 30);
            instrumentFacts[s].setBounds (card.getX() + 14, card.getY() + 50, card.getWidth() - 28, 20);
            instrumentInfo[s].setBounds (card.getX() + 14, card.getY() + 72, card.getWidth() - 28, 88);
        }

        const int mx = cardA.getRight() + 16, mw = cardB.getX() - 16 - mx;
        scope.setBounds (mx, 76, mw, 82);
        morphLabelA.setBounds (mx, 162, mw / 2, 18);
        morphLabelB.setBounds (mx + mw / 2, 162, mw / 2, 18);
        morph.setBounds (mx + 4, 180, mw - 8, 36);
        morphReadout.setBounds (mx, 218, mw, 24);

        // Instrument panels.
        const int panelW = (baseWidth - 48) / 2;
        constexpr int eastRow = WM_VARIANT >= 2 ? 92 : 0;          // Eastern playing in Wind Morph 3
        constexpr int rangeRow = WM_VARIANT >= 3 ? 32 : 0;         // the Range row in Wind Morph 4
        constexpr int extra = baseHeight - 790 - eastRow - rangeRow;   // the reference row in Wind Morph 2
        slotA.setBounds (16, 254, panelW, 374 + extra);
        slotB.setBounds (32 + panelW, 254, panelW, 374 + extra);

        // Performance.
        perfArea = { 16, 638 + extra, baseWidth - 32, 96 + eastRow };
        const int y = perfArea.getY() + 8, h = 88;
        int x = perfArea.getX() + 150;
        playModeLabel.setBounds (x, y + 6, 140, 16);
        playMode.setBounds (x, y + 30, 140, 28);
        x += 156;
        breathLabel.setBounds (x, y + 6, 160, 16);
        breathSource.setBounds (x, y + 30, 160, 28);
        x += 176;
        for (auto* k : { &velocity, &glide, &bend, &wheel, &reverbMix, &reverbSize, &gain })
        {
            k->setBounds (x, y, 86, h);
            x += 88;
        }
        status.setBounds (perfArea.getX() + 16, perfArea.getY() + 96 - 26, 130, 20);

#if WM_VARIANT >= 2
        {
            const int ey = perfArea.getY() + 96;
            int ex = perfArea.getX() + 150;
            tradition.setBounds (ex, ey + 4, 86, 86);
            ex += 88;
            drone.setBounds (ex, ey + 4, 86, 86);
            ex += 100;
            tuningLabel.setBounds (ex, ey + 10, 130, 16);
            tuning.setBounds (ex, ey + 34, 130, 28);
            ex += 146;
            tonicLabel.setBounds (ex, ey + 10, 160, 16);
            tonic.setBounds (ex, ey + 34, 160, 28);
            ex += 180;
            traditionInfo.setBounds (ex, ey + 10, perfArea.getRight() - 16 - ex, 72);
        }
#endif

#if WM_VARIANT >= 3
        {
            const int ry = 742 + extra + eastRow;
            rangeLabel.setBounds (18, ry + 4, 60, 22);
            rangeMode.setBounds (80, ry + 2, 130, 26);
            rangeInfo.setBounds (224, ry + 4, baseWidth - 32 - 224, 22);
            keyboard.setBounds (16, ry + rangeRow, baseWidth - 32, 42);
            keyboard.setKeyWidth ((float) keyboard.getWidth() / 45.0f);   // A1 to C8 fills the width
        }
#else
        keyboard.setBounds (16, 742 + extra + eastRow, baseWidth - 32, 42);
        keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);   // C2 to C7 fills the width
#endif
    }

#if WM_VARIANT >= 5
    /** Performance knobs, a row of menus, the range line and the keyboard. */
    void layoutBottom (int top)
    {
        juce::Component* knobRow[] { &velocity, &glide, &bend, &wheel, &reverbMix, &reverbSize, &gain, &tradition, &drone, &dimoTension };
        constexpr int knobs = 10, step = (baseWidth - 32) / knobs;
        for (int i = 0; i < knobs; ++i)
            knobRow[i]->setBounds (16 + i * step + (step - 86) / 2, top, 86, 90);

        const int y = top + 98;
        playModeLabel.setBounds (16, y, 40, 28);
        playMode.setBounds (60, y, 140, 28);
        breathLabel.setBounds (212, y, 52, 28);
        breathSource.setBounds (268, y, 160, 28);
        tuningLabel.setBounds (440, y, 52, 28);
        tuning.setBounds (496, y, 130, 28);
        tonicLabel.setBounds (638, y, 44, 28);
        tonic.setBounds (686, y, 160, 28);
        rangeLabel.setBounds (962, y, 54, 28);
        rangeMode.setBounds (1022, y, 142, 28);
        rangeInfo.setBounds (16, y + 34, baseWidth - 180, 20);
        status.setBounds (baseWidth - 160, y + 34, 144, 20);
        keyboard.setBounds (16, y + 58, baseWidth - 32, 52);
        keyboard.setKeyWidth ((float) keyboard.getWidth() / 45.0f);
    }

    void setUpBottom()
    {
        playModeLabel.setText ("Play", juce::dontSendNotification);
        breathLabel.setText ("Breath", juce::dontSendNotification);
        rangeLabel.setText ("Range", juce::dontSendNotification);
        for (auto* l : { &playModeLabel, &breathLabel, &tuningLabel, &tonicLabel, &rangeLabel })
        {
            styleCaption (*l, 13.0f, false);
            l->setJustificationType (juce::Justification::centredRight);
        }
        for (auto* c : std::initializer_list<juce::Component*> { &title, &subtitle, &morphReadout, &morphLabelA, &morphLabelB, &traditionInfo, &soundLabel })
            c->setVisible (false);
        savePatch.setButtonText ("Save");
        loadPatch.setButtonText ("Load");
        darkMode.setButtonText ("Dark");
        tooltips.setButtonText ("Tips");
    }

    /** The header both new layouts share, to the right of `left`. */
    void layoutHeader (int left)
    {
        prevPatch.setBounds (left, 16, 30, 32);
        patchButton.setBounds (left + 34, 16, 200, 32);
        nextPatch.setBounds (left + 238, 16, 30, 32);
        savePatch.setBounds (left + 280, 16, 62, 32);
        loadPatch.setBounds (left + 348, 16, 62, 32);
        soundBox.setBounds (874, 16, 190, 32);
        darkMode.setBounds (1076, 8, 92, 24);
        tooltips.setBounds (1076, 34, 92, 24);
    }

    void paintTitle (juce::Graphics& g)
    {
        g.setColour (theme.accent);
        g.fillEllipse (20.0f, 27.0f, 10.0f, 10.0f);
        g.setColour (theme.text);
        g.setFont (uiFont (19.0f, true));
        g.drawText ("WIND MORPH", 38, 14, 150, 24, juce::Justification::centredLeft);
        g.setColour (theme.dimText);
        g.setFont (uiFont (11.0f));
        g.drawText ("v" JucePlugin_VersionString, 38, 37, 150, 14, juce::Justification::centredLeft);
    }
#endif

#if WM_VARIANT >= 5
    static constexpr int pageTop = 72, pageHeight = 470;
    int page = 0;
    std::unique_ptr<MorphPad> pad;
    juce::TextButton playTab, shapeTab;
    juce::ToggleButton playOn[2], playRef[2];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> playRefAttachment[2];
    juce::String traditionTip;

    void setUpModern()
    {
        setUpBottom();
        pad = std::make_unique<MorphPad> (processor);
        addAndMakeVisible (*pad);
        morph.setVisible (false);
        scope.bare = true;
        scope.setInterceptsMouseClicks (false, false);
        scope.toFront (false);
        pad->toFront (false);

        playTab.setButtonText ("Play");
        shapeTab.setButtonText ("Shape A and B");
        int i = 0;
        for (auto* tab : { &playTab, &shapeTab })
        {
            tab->setRadioGroupId (1);
            tab->setClickingTogglesState (true);
            tab->onClick = [this, i] { setPage (i); };
            addAndMakeVisible (*tab);
            ++i;
        }
        playTab.setToggleState (true, juce::dontSendNotification);

        for (int s = 0; s < 2; ++s)
        {
            playOn[s].setButtonText ("On");
            playOn[s].setTooltip ("Switch this instrument off to hear the other one on its own.");
            playOn[s].onClick = [this, s] { processor.setSlotOn (s, playOn[s].getToggleState()); };
            playRef[s].setButtonText ("Reference");
            playRef[s].setTooltip ("Reference: plays recordings of the real instrument, blended with the model. Set the blend and load samples on the Shape page.");
            playRefAttachment[s] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                processor.apvts, WindMorphProcessor::slotPrefix (s) + "refOn", playRef[s]);
            addAndMakeVisible (playOn[s]);
            addAndMakeVisible (playRef[s]);
            instrumentInfo[s].toFront (false);
            instrumentFacts[s].toFront (false);
            instrumentBox[s].toFront (false);
        }
        addAndMakeVisible (dimoTension);
        instrumentBox[1].setJustificationType (juce::Justification::centredRight);
        instrumentFacts[1].setJustificationType (juce::Justification::centredRight);
        instrumentInfo[1].setJustificationType (juce::Justification::topRight);
        for (int s = 0; s < 2; ++s)
        {
            playOn[s].toFront (false);
            playRef[s].toFront (false);
        }
        traditionTip = tradition.slider.getTooltip();
    }

    void setPage (int p)
    {
        page = p;
        (p == 0 ? playTab : shapeTab).setToggleState (true, juce::dontSendNotification);
        resized();
        repaint();
    }

    void resizedModern()
    {
        const bool play = page == 0;
        playTab.setBounds (200, 16, 70, 32);
        shapeTab.setBounds (274, 16, 136, 32);
        layoutHeader (432);

        pad->setBounds (16, pageTop, baseWidth - 32, pageHeight);
        scope.setBounds (16, 280, baseWidth - 32, 140);
        pad->setVisible (play);
        scope.setVisible (play);
        slotA.setVisible (! play);
        slotB.setVisible (! play);
        const int panelW = (baseWidth - 48) / 2;
        slotA.setBounds (16, pageTop, panelW, pageHeight);
        slotB.setBounds (32 + panelW, pageTop, panelW, pageHeight);

        for (int s = 0; s < 2; ++s)
        {
            auto& box = instrumentBox[s];
            box.getProperties().set ("big", play);
            if (play)
                box.setBounds (s == 0 ? 52 : baseWidth - 52 - 340, 100, 340, 68);
            else
                box.setBounds ((s == 0 ? 16 : 32 + panelW) + 130, pageTop + 9, 190, 28);
            box.sendLookAndFeelChange();
            const int x = s == 0 ? 60 : baseWidth - 60 - 320;
            instrumentFacts[s].setBounds (x, 172, 320, 22);
            instrumentInfo[s].setBounds (x, 196, 320, 60);
            instrumentFacts[s].setVisible (play);
            instrumentInfo[s].setVisible (play);
            playOn[s].setBounds (s == 0 ? 56 : baseWidth - 270, 496, 80, 26);
            playRef[s].setBounds (s == 0 ? 144 : baseWidth - 182, 496, 120, 26);
            playOn[s].setVisible (play);
            playRef[s].setVisible (play);
        }
        fitNames();
        layoutBottom (pageTop + pageHeight + 10);
    }

    void paintModern (juce::Graphics& g)
    {
        paintTitle (g);
        if (page != 0)
            return;
        const auto r = juce::Rectangle<float> (16.0f, (float) pageTop, (float) baseWidth - 32.0f, (float) pageHeight);
        const bool dark = editor.processor.isDarkMode();
        const auto left = dark ? theme.accentSoft : theme.accent.interpolatedWith (theme.panel, 0.18f);
        const auto right = dark ? theme.panel : theme.accent.interpolatedWith (theme.panel, 0.88f);
        g.setGradientFill (juce::ColourGradient (left, r.getX(), 0.0f, right, r.getRight(), 0.0f, false));
        g.fillRoundedRectangle (r, 26.0f);
    }

    /** The big names are only as wide as their text, so the arrow sits beside it. */
    void fitNames()
    {
        for (int s = 0; s < 2 && page == 0; ++s)
        {
            const int w = juce::jmin (420, juce::GlyphArrangement::getStringWidthInt (uiFont (52.0f), instrumentBox[s].getText()) + 60);
            instrumentBox[s].setBounds (s == 0 ? 52 : baseWidth - 52 - w, 100, w, 68);
        }
    }

    void refreshModern()
    {
        fitNames();
        const bool hasExtras = processor.getSoundVersion() >= 1;
        for (int s = 0; s < 2; ++s)
        {
            playOn[s].setToggleState (processor.isSlotOn (s), juce::dontSendNotification);
            playOn[s].setEnabled (hasExtras);
            playRef[s].setEnabled (hasExtras);
        }
        bool hasDimo = false;
        for (int s = 0; s < 2; ++s)
            hasDimo = hasDimo || processor.getSlotName (s) == "Dizi";
        hasDimo = hasDimo && processor.getSoundVersion() >= 10;
        dimoTension.setEnabled (hasDimo);
        dimoTension.setAlpha (hasDimo ? 1.0f : dimmed);
        tradition.slider.setTooltip (traditionTip + "\n\n" + traditionInfo.getText());
    }

    void tickModern()
    {
        if (page == 0)
        {
            pad->setTheme (theme);
            pad->repaint();
        }
    }
#endif

    WindMorphEditor& editor;
    WindMorphProcessor& processor;
    Theme theme = Theme::creamsicle();

    juce::Label title, subtitle;
#if WM_VARIANT >= 5
    juce::Label soundLabel;
    juce::ComboBox soundBox;
#endif
    juce::TextButton prevPatch, patchButton, nextPatch, savePatch, loadPatch;
    juce::ToggleButton darkMode, tooltips;

    juce::ComboBox instrumentBox[2];
    juce::Label instrumentInfo[2], instrumentFacts[2];
    juce::Rectangle<int> cardA, cardB, perfArea;

    Scope scope;
    juce::Slider morph;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
    juce::Label morphReadout, morphLabelA, morphLabelB;

    SlotPanel slotA, slotB;

    juce::Label playModeLabel, breathLabel, status;
    juce::ComboBox playMode, breathSource;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> playModeAttachment, breathAttachment;
    Knob wheel, glide, velocity, bend, reverbMix, reverbSize, gain;
#if WM_VARIANT >= 2
    Knob tradition, drone;
#if WM_VARIANT >= 5
    Knob dimoTension;
#endif
    juce::Label tuningLabel, tonicLabel, traditionInfo;
    juce::ComboBox tuning, tonic;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuningAttachment, tonicAttachment;
#endif

#if WM_VARIANT >= 3
    RangeKeyboard keyboard;
    int seenSkips = 0;
    juce::uint32 skippedUntil = 0;
    juce::Label rangeLabel, rangeInfo;
    juce::ComboBox rangeMode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rangeAttachment;
#else
    juce::MidiKeyboardComponent keyboard;
#endif
};

//==============================================================================
WindMorphEditor::WindMorphEditor (WindMorphProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    content = std::make_unique<Content> (*this);
#if WM_VARIANT >= 3
    content->forgetSkippedNotes();
#endif
    addAndMakeVisible (*content);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    const double scale = openingScale();
    setSize (juce::roundToInt (baseWidth * scale), juce::roundToInt (baseHeight * scale));
    openedWidth = getWidth();

    processor.addChangeListener (this);
    applyTheme();
    refreshFromProcessor();
    startTimerHz (30);
}

double WindMorphEditor::scaleToFit (double wanted, juce::Rectangle<int> screen)
{
    constexpr int hostBars = 100;   // the title and tool bars a DAW puts around the window
    double fits = wanted;
    if (! screen.isEmpty())
        fits = juce::jmin (wanted, (screen.getHeight() - hostBars) / (double) baseHeight,
                           screen.getWidth() / (double) baseWidth);
    return juce::jlimit (0.6, 2.0, fits);
}

double WindMorphEditor::openingScale()
{
    juce::Rectangle<int> screen;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        screen = display->userArea;
    return scaleToFit (WindMorphProcessor::getPreferredWindowScale(), screen);
}

WindMorphEditor::~WindMorphEditor()
{
    // Only a size the user chose is remembered, not one made to fit a screen.
    if (openedWidth > 0 && getWidth() != openedWidth)
        WindMorphProcessor::setPreferredWindowScale (getWidth() / (double) baseWidth);

    stopTimer();
    processor.removeChangeListener (this);
    tooltipWindow.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void WindMorphEditor::showPage (int page)
{
#if WM_VARIANT >= 5
    content->setPage (page);
    refreshFromProcessor();
#else
    juce::ignoreUnused (page);
#endif
}

void WindMorphEditor::setDarkMode (bool dark)
{
    processor.setDarkMode (dark);
    applyTheme();
    refreshFromProcessor();
}

void WindMorphEditor::applyTheme()
{
    lookAndFeel.apply (processor.isDarkMode() ? Theme::dark() : Theme::creamsicle());
    content->applyTheme (lookAndFeel.theme());

    if (processor.areTooltipsEnabled() && tooltipWindow == nullptr)
        tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 600);
    else if (! processor.areTooltipsEnabled())
        tooltipWindow.reset();
    if (tooltipWindow != nullptr)
        tooltipWindow->setLookAndFeel (&lookAndFeel);

    // Child components cache colours from the look and feel.
    content->sendLookAndFeelChange();
    repaint();
}

void WindMorphEditor::paint (juce::Graphics& g)
{
    g.fillAll (lookAndFeel.theme().background);
}

void WindMorphEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content->setTransform (juce::AffineTransform::scale (scale));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void WindMorphEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    applyTheme();
    refreshFromProcessor();
}

void WindMorphEditor::refreshFromProcessor()
{
    content->refresh();
}

void WindMorphEditor::timerCallback()
{
    content->updateMorphReadout();
    if (++refreshCounter % 10 == 0)   // the "edited" marks, three times a second
        content->refresh();
}

//==============================================================================
juce::File WindMorphEditor::getPatchFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Wind Morph Patches");
}

juce::Array<juce::File> WindMorphEditor::findUserPatches() const
{
    auto files = getPatchFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + WindMorphProcessor::patchExtension);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    return files;
}

void WindMorphEditor::showPatchMenu()
{
    const auto& patches = wm::factoryPatches();
    const auto current = processor.getPatchName();
    juce::PopupMenu menu;

    for (const char* category : { "Eastern", "Western", "Morphs" })
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < patches.size(); ++i)
            if (juce::String (patches[i].category) == category)
                sub.addItem ((int) i + 1, patches[i].name, true, current == patches[i].name);
        menu.addSubMenu (category, sub);
    }

    const auto user = findUserPatches();
    menu.addSeparator();
    menu.addSectionHeader ("Your patches");
    if (user.isEmpty())
        menu.addItem (-1, "(none saved yet)", false);
    for (int i = 0; i < user.size(); ++i)
        menu.addItem (10000 + i, user[i].getFileNameWithoutExtension(), true, current == user[i].getFileNameWithoutExtension());

    menu.addSeparator();
    menu.addItem (-2, "Open patches folder");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&content->patchButton),
                        [safeThis = juce::Component::SafePointer<WindMorphEditor> (this), user] (int result)
                        {
                            if (safeThis == nullptr || result == 0)
                                return;
                            if (result == -2)
                            {
                                getPatchFolder().createDirectory();
                                getPatchFolder().startAsProcess();
                            }
                            else if (result >= 10000)
                                safeThis->loadPatchFile (user[result - 10000]);
                            else if (result > 0)
                            {
                                safeThis->statusMessage.clear();
                                safeThis->processor.loadFactoryPatch (result - 1);
                            }
                        });
}

void WindMorphEditor::stepPatch (int delta)
{
    // One list: factory patches, then your own.
    const auto& patches = wm::factoryPatches();
    const auto user = findUserPatches();
    const int total = (int) patches.size() + user.size();
    const auto current = processor.getPatchName();

    int index = -1;
    for (size_t i = 0; i < patches.size(); ++i)
        if (current == patches[i].name) index = (int) i;
    for (int i = 0; i < user.size(); ++i)
        if (current == user[i].getFileNameWithoutExtension()) index = (int) patches.size() + i;

    index = index < 0 ? 0 : (index + delta + total) % total;
    statusMessage.clear();
    if (index < (int) patches.size())
        processor.loadFactoryPatch (index);
    else
        loadPatchFile (user[index - (int) patches.size()]);
}

void WindMorphEditor::chooseSavePatch()
{
    getPatchFolder().createDirectory();
    const auto name = processor.getPatchName().isNotEmpty() ? processor.getPatchName() : juce::String ("New Patch");
    fileChooser = std::make_unique<juce::FileChooser> ("Save patch", getPatchFolder().getChildFile (name + WindMorphProcessor::patchExtension),
                                                       juce::String ("*") + WindMorphProcessor::patchExtension);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safeThis = juce::Component::SafePointer<WindMorphEditor> (this)] (const juce::FileChooser& fc)
                              {
                                  if (safeThis == nullptr)
                                      return;
                                  auto file = fc.getResult();
                                  if (file == juce::File())
                                      return;
                                  file = file.withFileExtension (WindMorphProcessor::patchExtension);
                                  safeThis->statusMessage = safeThis->processor.savePatch (file) ? juce::String ("Saved")
                                                                                                 : juce::String ("Couldn't save");
                                  safeThis->refreshFromProcessor();
                              });
}

void WindMorphEditor::chooseLoadPatch()
{
    getPatchFolder().createDirectory();
    fileChooser = std::make_unique<juce::FileChooser> ("Load patch", getPatchFolder(), juce::String ("*") + WindMorphProcessor::patchExtension);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis = juce::Component::SafePointer<WindMorphEditor> (this)] (const juce::FileChooser& fc)
                              {
                                  if (safeThis != nullptr && fc.getResult() != juce::File())
                                      safeThis->loadPatchFile (fc.getResult());
                              });
}

void WindMorphEditor::loadPatchFile (const juce::File& file)
{
    statusMessage = processor.loadPatch (file) ? juce::String() : juce::String ("Not a Wind Morph patch");
    refreshFromProcessor();
}

bool WindMorphEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension (WindMorphProcessor::patchExtension))
            return true;
    return false;
}

void WindMorphEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension (WindMorphProcessor::patchExtension))
        {
            loadPatchFile (juce::File (f));
            return;
        }
}

#if WM_VARIANT >= 1
void WindMorphEditor::showSamplesMenu (int slot)
{
    juce::PopupMenu menu;
    const auto info = processor.getReferenceInfo (slot);
    menu.addSectionHeader (processor.getSlotName (slot) + " recordings");
    menu.addItem (1, "Choose a folder of recordings...");
    menu.addItem (2, "Use the default folder", info.customFolder);
    menu.addItem (3, "Reload recordings");
    menu.addItem (4, "Open the samples folder");

    menu.showMenuAsync (juce::PopupMenu::Options(),
                        [safeThis = juce::Component::SafePointer<WindMorphEditor> (this), slot] (int result)
                        {
                            if (safeThis == nullptr || result == 0)
                                return;
                            auto& proc = safeThis->processor;
                            if (result == 1)
                            {
                                const auto start = proc.getReferenceFolder (slot);
                                start.createDirectory();
                                safeThis->fileChooser = std::make_unique<juce::FileChooser> ("Choose the folder of recordings", start);
                                safeThis->fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                                                    [safeThis, slot] (const juce::FileChooser& fc)
                                                                    {
                                                                        if (safeThis != nullptr && fc.getResult() != juce::File())
                                                                            safeThis->processor.setReferenceFolder (slot, fc.getResult());
                                                                    });
                            }
                            else if (result == 2)
                                proc.setReferenceFolder (slot, juce::File());
                            else if (result == 3)
                                proc.reloadReference (slot, true);
                            else if (result == 4)
                            {
                                WindMorphProcessor::getSamplesRoot().createDirectory();
                                proc.getReferenceFolder (slot).createDirectory();
                                proc.getReferenceFolder (slot).startAsProcess();
                            }
                        });
}
#endif
