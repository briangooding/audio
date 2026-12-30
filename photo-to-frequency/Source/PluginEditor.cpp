#include "PluginEditor.h"

namespace
{
    // Photo Freq is monochrome: neutral greys with white as the only accent, and
    // brighter secondary text, so nothing relies on telling colours apart. The
    // other two plugins keep their original blue-grey and amber.
    constexpr bool mono = PluginConfig::isFreq;

    const juce::Colour background   { mono ? 0xff101010 : 0xff15171c };
    const juce::Colour panel        { mono ? 0xff1c1c1c : 0xff1f232b };
    const juce::Colour outline      { mono ? 0xff4a4a4a : 0xff343a46 };
    const juce::Colour accent       { mono ? 0xffffffff : 0xffffb454 };
    const juce::Colour textColour   { mono ? 0xfff2f2f2 : 0xffe6e8ec };
    const juce::Colour dimText      { mono ? 0xffc4c4c4 : 0xff9aa1ad };
    const juce::Colour knobThumb    { mono ? 0xffffffff : 0xffe6e8ec };

    constexpr int margin = 16;
    constexpr int headerHeight = 44;
    constexpr int choiceRowHeight = 46;
    constexpr int knobRowHeight = 104;
    constexpr int groupTitleHeight = 22;

    constexpr float minRegionSize = 0.02f;
    constexpr float grabDistance = 8.0f;
    constexpr float keyStep = 0.02f;
    constexpr int designWidth = 1240;          // Photo Freq 3's narrowest full-size layout
    constexpr float minUiScale = 0.6f;

    /** False when every pixel is grey, so placing sound by colour can't do anything. */
    bool hasColour (const juce::Image& image)
    {
        if (! image.isValid())
            return false;

        const int stepX = juce::jmax (1, image.getWidth() / 128), stepY = juce::jmax (1, image.getHeight() / 128);

        for (int y = 0; y < image.getHeight(); y += stepY)
            for (int x = 0; x < image.getWidth(); x += stepX)
            {
                const auto c = image.getPixelAt (x, y);

                if (std::abs ((int) c.getRed() - (int) c.getBlue()) > 6)
                    return true;
            }

        return false;
    }

    bool isImageFile (const juce::String& path)
    {
        return juce::File (path).hasFileExtension ("jpg;jpeg;jpe;png;gif");
    }

    bool isPatchFile (const juce::String& path)
    {
        return PluginConfig::isFreq2 && juce::File (path).hasFileExtension (PluginConfig::patchExtension);
    }

    juce::Font uiFont (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
/** Photo Freq 3 uses US spelling on screen. The older plugins keep the text they shipped with. */
static juce::String onScreen (const juce::String& text)
{
    return PluginConfig::isFreq3 ? text.replace ("Colour", "Color").replace ("colour", "color").replace ("eighbour", "eighbor")
                                 : text;
}

juce::String PhotoToFrequencyEditor::tooltipFor (const juce::String& id)
{
    // Photo Freq 2 changes or adds these; everything else is shared.
    static const std::pair<const char*, const char*> freq2Tips[] =
    {
        { "width",           "Stereo Width: how far apart in the speakers the partials are spread. 0% is mono; 100% uses the full width. Stereo Source decides which side each partial goes to." },
        { "stereoSource",    "Stereo Source: what places each partial left or right. Colour: red parts of the picture lean left and blue parts lean right, so a black-and-white or single-colour picture stays in the centre. Alternate: neighbouring rows go to opposite sides, giving a wide sound from any picture. Pitch: low rows on the left rising to high rows on the right." },
        { "reverse",         "Reverse: scans the picture from right to left instead of left to right. Works with every Scan Mode; in Ping-Pong the first pass goes right to left." },
        { "subFollow",       "Sub Follow: how much the picture under the scan head controls the sub oscillator's volume. 0% keeps the sub steady; 100% makes it swell in bright parts of the picture and go quiet in dark ones, so the bass plays the picture's rhythm. Works even with Osc On switched off." },
        { "filterEnvAmount", "Env Amount: how far the filter envelope moves the cutoff. +100% sweeps it up across the whole audible range (10 octaves), +50% about 5 octaves, +10% about one octave. Negative amounts sweep it down instead; 0 leaves the cutoff where it is." },
    };

    if (PluginConfig::isFreq2)
        for (auto& tip : freq2Tips)
            if (id == tip.first)
                return onScreen (tip.second);

    static const std::pair<const char*, const char*> tips[] =
    {
        { "scan",            "Scan Time: how long the scan head takes to cross the selected part of the picture. Short times turn the picture into a rhythm or a texture; long times into a slow evolving tone." },
        { "loop",            "Scan Mode: Loop starts again from the left, Ping-Pong goes back and forth, One-Shot crosses once and then releases the note." },
        { "tuning",          "Tuning: how rows of the picture become pitches. Harmonic = one pitched tone whose timbre follows the picture. Free = an even spread, like a spectrogram. Chromatic, Major, Minor and Pentatonic snap every row to a note of that scale." },
        { "range",           "Range: how many octaves the picture spans above the played note, from its bottom edge to its top. Not used by the Harmonic tuning." },
        { "partials",        "Partials: how many rows of the picture are played, each as one sine wave. More gives finer detail and a denser sound, and uses more CPU." },
        { "contrast",        "Contrast: higher values keep only the brightest parts of the picture, turning a wash of sound into distinct shapes." },
        { "threshold",       "Threshold: anything darker than this is silent. Raise it to cut out haze and backgrounds." },
        { "invert",          "Invert: dark areas play and bright areas are silent." },
        { "tilt",            "Tilt: how much quieter the higher partials are. 0 is bright and buzzy; higher values are softer and warmer." },
        { "width",           "Colour Width: how far colour moves the sound between the speakers. Red leans left, blue leans right. 0 is mono." },
        { "gain",            "Gain: overall output volume. Turn it down if the sound distorts when you play chords." },
        { "attack",          "Oscillator Attack: how long a note takes to fade in." },
        { "decay",           "Oscillator Decay: how long a note takes to fall from its peak to the Sustain level." },
        { "sustain",         "Oscillator Sustain: the volume a note settles at while the key is held. At 0 the note dies away like a pluck." },
        { "release",         "Oscillator Release: how long a note takes to fade out after the key is let go." },
        { "filterType",      "Filter Type: Low-Pass removes partials above the cutoff, High-Pass removes those below it, Band-Pass keeps only those around it." },
        { "cutoff",          "Cutoff: the frequency where the filter starts to act. With a Low-Pass, turn it down for a darker sound." },
        { "resonance",       "Resonance: boosts partials right at the cutoff, giving the filter a ringing, vocal edge." },
        { "filterEnvAmount", "Env Amount: how far the filter envelope moves the cutoff, in octaves. Positive opens the filter at the start of a note; negative closes it." },
        { "filterAttack",    "Filter Attack: how long the filter envelope takes to reach its peak." },
        { "filterDecay",     "Filter Decay: how long the filter envelope takes to fall from its peak to its Sustain level." },
        { "filterSustain",   "Filter Sustain: where the filter envelope settles while the key is held. 0 returns to the Cutoff setting; 1 stays at the full Env Amount." },
        { "filterRelease",   "Filter Release: how long the filter envelope takes to return to the Cutoff setting after the key is let go." },
        { "oscOn",           "Osc On: switches the picture oscillator (all the partials made from the picture) on or off. Turn it off to hear the sub oscillator on its own." },
        { "subOn",           "Sub Oscillator: switches on a simple wave below the played note for sub-bass weight. It follows the oscillator envelope but ignores the picture and the filter." },
        { "subWave",         "Sub Wave: the shape of the sub oscillator. Sine is pure and round, Triangle a little brighter, Saw buzzy and Square hollow. Each is matched in loudness." },
        { "subOctave",       "Sub Octave: whether the sub oscillator plays one, two or three octaves below the played note." },
        { "subFine",         "Sub Fine: detunes the sub oscillator by up to a semitone either way, in cents. Small amounts make it beat slowly against the picture." },
        { "subDrive",        "Sub Drive: saturates the sub oscillator, adding harmonics so it cuts through on small speakers. 0 is clean." },
        { "subLevel",        "Sub Level: volume of the sub oscillator." },
    };

    for (auto& tip : tips)
        if (id == tip.first)
            return onScreen (tip.second);

    return {};
}

//==============================================================================
PictureView::PictureView (PhotoToFrequencyProcessor& p) : processor (p)
{
    if (PluginConfig::isFreq3)
    {
        setTitle ("Picture: selected part");
        setDescription ("Arrow keys move the selected part, Shift and arrow keys resize it, Home selects the whole picture.");
        setWantsKeyboardFocus (true);
        setTooltip ("The picture. Left to right is time (right to left with Reverse), bottom to top is pitch and brightness is loudness. "
                    "Drag on it to choose the part that plays: drag inside the box to move it, an edge or corner to resize it, "
                    "outside it to draw a new one, and double-click to select everything. Or click it and use the arrow keys "
                    "(Shift resizes, Home selects everything). The box is saved in patches.");
    }
    else if (PluginConfig::isFreq2)
        setTooltip ("The picture. Left to right is time (right to left with Reverse), bottom to top is pitch and brightness is loudness. "
                    "Drag a box to choose the part that plays: drag inside it to move it, an edge or corner to resize it, "
                    "outside it to draw a new one, and double-click to select everything. The box is saved in patches.");
    else if (PluginConfig::isFreq)
        setTooltip ("The picture. Left to right is time, bottom to top is pitch, brightness is loudness, and colour is left/right position. "
                    "Drag a box to choose the part that plays: drag inside it to move it, an edge or corner to resize it, "
                    "outside it to draw a new one, and double-click to select everything.");

    if (PluginConfig::isSplit)
    {
        const char* ids[] = { "regionLeft", "regionRight", "regionBottom", "regionTop" };

        for (size_t i = 0; i < 4; ++i)
            regionParams[i] = processor.apvts.getParameter (ids[i]);

        shownRegion = readRegion();
    }

    scanPosition = processor.getScanPosition();
}

void PictureView::setImage (const juce::Image& newImage)
{
    image = newImage;
    repaint();
}

void PictureView::setDragHighlight (bool shouldHighlight)
{
    if (dragHighlight != shouldHighlight)
    {
        dragHighlight = shouldHighlight;
        repaint();
    }
}

void PictureView::refresh()
{
    const float newPosition = processor.getScanPosition();
    const auto newRegion = readRegion();
    const bool newReversed = PluginConfig::isFreq2 && processor.apvts.getRawParameterValue ("reverse")->load() > 0.5f;

    if (! juce::approximatelyEqual (newPosition, scanPosition) || ! (newRegion == shownRegion) || newReversed != reversed)
    {
        scanPosition = newPosition;
        shownRegion = newRegion;
        reversed = newReversed;
        repaint();
    }
}

PictureView::Region PictureView::readRegion() const
{
    Region r;

    if (regionParams[0] == nullptr)
        return r;

    r.left   = regionParams[0]->getValue();
    r.right  = regionParams[1]->getValue();
    r.bottom = regionParams[2]->getValue();
    r.top    = regionParams[3]->getValue();

    if (r.right < r.left)  std::swap (r.left, r.right);
    if (r.top < r.bottom)  std::swap (r.bottom, r.top);

    return r;
}

void PictureView::writeRegion (const Region& r)
{
    const float values[] = { r.left, r.right, r.bottom, r.top };

    for (size_t i = 0; i < 4; ++i)
        if (regionParams[i] != nullptr && ! juce::exactlyEqual (regionParams[i]->getValue(), values[i]))
            regionParams[i]->setValueNotifyingHost (values[i]);

    shownRegion = r;
    repaint();
}

void PictureView::setGesture (bool active)
{
    if (gestureActive == active)
        return;

    gestureActive = active;

    for (auto* param : regionParams)
    {
        if (param != nullptr)
        {
            if (active)  param->beginChangeGesture();
            else         param->endChangeGesture();
        }
    }
}

juce::Rectangle<float> PictureView::regionToBounds (const Region& r) const
{
    const auto w = (float) getWidth(), h = (float) getHeight();
    return { r.left * w, (1.0f - r.top) * h, (r.right - r.left) * w, (r.top - r.bottom) * h };
}

int PictureView::edgesAt (juce::Point<float> point) const
{
    const auto box = regionToBounds (shownRegion);

    if (! box.expanded (grabDistance).contains (point))
        return noEdge;

    int edges = noEdge;

    if (std::abs (point.x - box.getX()) <= grabDistance)            edges |= leftEdge;
    else if (std::abs (point.x - box.getRight()) <= grabDistance)   edges |= rightEdge;

    if (std::abs (point.y - box.getY()) <= grabDistance)            edges |= topEdge;
    else if (std::abs (point.y - box.getBottom()) <= grabDistance)  edges |= bottomEdge;

    if (edges != noEdge)
        return edges;

    // A box that fills the picture can't move, so in Photo Freq 3 a drag inside it draws a new one.
    return PluginConfig::isFreq3 && shownRegion == Region() ? noEdge : moveAll;
}

void PictureView::mouseMove (const juce::MouseEvent& e)
{
    if (! PluginConfig::isSplit)
        return;

    const int edges = edgesAt (e.position);
    const bool horizontal = (edges & (leftEdge | rightEdge)) != 0;
    const bool vertical = (edges & (topEdge | bottomEdge)) != 0;

    if (edges == moveAll)                 setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else if (horizontal && vertical)      setMouseCursor (((edges & leftEdge) != 0) == ((edges & topEdge) != 0)
                                                            ? juce::MouseCursor::TopLeftCornerResizeCursor
                                                            : juce::MouseCursor::TopRightCornerResizeCursor);
    else if (horizontal)                  setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (vertical)                    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    else                                  setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void PictureView::mouseDown (const juce::MouseEvent& e)
{
    if (! PluginConfig::isSplit || getWidth() <= 0 || getHeight() <= 0)
        return;

    dragEdges = edgesAt (e.position);
    dragStartRegion = shownRegion;
    setGesture (true);

    if (dragEdges == noEdge)
    {
        // Clicked outside the region: start drawing a new one from here.
        const float x = juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - e.position.y / (float) getHeight());
        dragStartRegion = { x, x, y, y };
        dragEdges = rightEdge | bottomEdge;
    }
}

void PictureView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragEdges == noEdge)
        return;

    const float dx = (float) e.getDistanceFromDragStartX() / (float) getWidth();
    const float dy = (float) -e.getDistanceFromDragStartY() / (float) getHeight();
    auto r = dragStartRegion;

    if (dragEdges == moveAll)
    {
        const float moveX = juce::jlimit (-r.left, 1.0f - r.right, dx);
        const float moveY = juce::jlimit (-r.bottom, 1.0f - r.top, dy);
        r.left += moveX;    r.right += moveX;
        r.bottom += moveY;  r.top += moveY;
    }
    else
    {
        if ((dragEdges & leftEdge) != 0)    r.left   = juce::jlimit (0.0f, 1.0f, r.left + dx);
        if ((dragEdges & rightEdge) != 0)   r.right  = juce::jlimit (0.0f, 1.0f, r.right + dx);
        if ((dragEdges & bottomEdge) != 0)  r.bottom = juce::jlimit (0.0f, 1.0f, r.bottom + dy);
        if ((dragEdges & topEdge) != 0)     r.top    = juce::jlimit (0.0f, 1.0f, r.top + dy);

        // Dragging an edge past its opposite simply flips the box.
        if (r.right < r.left)  std::swap (r.left, r.right);
        if (r.top < r.bottom)  std::swap (r.bottom, r.top);

        auto widen = [] (float& low, float& high)
        {
            if (high - low < minRegionSize)
            {
                const float centre = juce::jlimit (minRegionSize * 0.5f, 1.0f - minRegionSize * 0.5f, 0.5f * (low + high));
                low = centre - minRegionSize * 0.5f;
                high = centre + minRegionSize * 0.5f;
            }
        };

        widen (r.left, r.right);
        widen (r.bottom, r.top);
    }

    writeRegion (r);
}

void PictureView::mouseUp (const juce::MouseEvent&)
{
    dragEdges = noEdge;
    setGesture (false);
}

void PictureView::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! PluginConfig::isSplit)
        return;

    setGesture (true);
    writeRegion ({});
    setGesture (false);
}

bool PictureView::keyPressed (const juce::KeyPress& key)
{
    if (! PluginConfig::isFreq3)
        return false;

    auto r = readRegion();

    if (key.isKeyCode (juce::KeyPress::homeKey))
        r = {};
    else
    {
        const float dx = key.isKeyCode (juce::KeyPress::rightKey) ? keyStep : key.isKeyCode (juce::KeyPress::leftKey) ? -keyStep : 0.0f;
        const float dy = key.isKeyCode (juce::KeyPress::upKey) ? keyStep : key.isKeyCode (juce::KeyPress::downKey) ? -keyStep : 0.0f;

        if (juce::exactlyEqual (dx, 0.0f) && juce::exactlyEqual (dy, 0.0f))
            return false;

        if (key.getModifiers().isShiftDown())
        {
            // Right and Up grow the box, Left and Down shrink it, from whichever side has room.
            auto resize = [] (float& low, float& high, float amount)
            {
                const float size = juce::jlimit (minRegionSize, 1.0f, high - low + amount);
                low = juce::jlimit (0.0f, 1.0f - size, low);
                high = low + size;
            };

            resize (r.left, r.right, dx);
            resize (r.bottom, r.top, dy);
        }
        else
        {
            const float moveX = juce::jlimit (-r.left, 1.0f - r.right, dx);
            const float moveY = juce::jlimit (-r.bottom, 1.0f - r.top, dy);
            r.left += moveX;    r.right += moveX;
            r.bottom += moveY;  r.top += moveY;
        }
    }

    setGesture (true);
    writeRegion (r);
    setGesture (false);
    return true;
}

void PictureView::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds();
    g.fillAll (juce::Colours::black);

    // Stretched to fill, because x is time and y is pitch.
    if (image.isValid())
        g.drawImage (image, area.toFloat(), juce::RectanglePlacement::stretchToFit);

    const auto box = regionToBounds (shownRegion);
    const bool regionIsWholePicture = shownRegion == Region();

    if (PluginConfig::isSplit && ! regionIsWholePicture)
    {
        // Dim everything that isn't played.
        juce::RectangleList<float> outside (area.toFloat());
        outside.subtract (box);
        g.setColour (juce::Colours::black.withAlpha (0.62f));
        g.fillRectList (outside);
    }

    // Axis hints, with a dark edge so they read over bright pictures too.
    g.setFont (uiFont (11.0f));

    for (const bool shadow : { true, false })
    {
        const auto textArea = area.reduced (6, 4).translated (shadow ? 1 : 0, shadow ? 1 : 0);
        g.setColour (shadow ? juce::Colours::black.withAlpha (0.8f) : textColour);
        g.drawText ("high", textArea, juce::Justification::topLeft);
        g.drawText ("low", textArea, juce::Justification::bottomLeft);
        // Photo Freq explains the box in its tooltip instead, and its panel can be narrow.
        g.drawText (PluginConfig::isSplit && ! PluginConfig::isFreq ? "drag to choose the part that plays - double-click for all"
                                                                    : reversed ? "< time" : "time >",
                    textArea, juce::Justification::bottomRight);
    }

    if (scanPosition >= 0.0f)
    {
        const float x = scanPosition * (float) (getWidth() - 1);
        const float top = PluginConfig::isSplit ? box.getY() : 0.0f;
        const float height = PluginConfig::isSplit ? box.getHeight() : (float) getHeight();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (x - 1.5f, top, 4.0f, height);
        g.setColour (accent);
        g.fillRect (x - 0.5f, top, 2.0f, height);
    }

    if (PluginConfig::isSplit)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRect (box.expanded (1.0f), 1.0f);
        g.setColour (textColour);
        g.drawRect (box, 1.0f);

        // Corner handles
        for (const auto corner : { box.getTopLeft(), box.getTopRight(), box.getBottomLeft(), box.getBottomRight() })
        {
            const auto handle = juce::Rectangle<float> (7.0f, 7.0f).withCentre (corner).constrainedWithin (area.toFloat());
            g.setColour (juce::Colours::black);
            g.fillRect (handle.expanded (1.0f));
            g.setColour (textColour);
            g.fillRect (handle);
        }
    }

    g.setColour (dragHighlight ? accent : outline);
    g.drawRect (area, dragHighlight ? 2 : 1);
}

//==============================================================================
PhotoToFrequencyEditor::PhotoToFrequencyEditor (PhotoToFrequencyProcessor& p)
    : AudioProcessorEditor (&p), processor (p), picture (p)
{
    lookAndFeel.setColourScheme ({ background, panel, panel, outline, textColour, accent, textColour, accent, textColour });
    lookAndFeel.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lookAndFeel.setColour (juce::Slider::rotarySliderOutlineColourId, outline);
    lookAndFeel.setColour (juce::Slider::thumbColourId, knobThumb);
    lookAndFeel.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lookAndFeel.setColour (juce::Slider::textBoxTextColourId, dimText);
    lookAndFeel.setColour (juce::TextButton::buttonOnColourId, accent);
    lookAndFeel.setColour (juce::TextButton::textColourOnId, background);
    lookAndFeel.setColour (juce::ToggleButton::tickColourId, accent);
    lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, juce::Colours::black);
    lookAndFeel.setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff5a5a5a));
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (picture);

    addAndMakeVisible (loadButton);
    loadButton.onClick = [this] { chooseFile(); };

    // Latching, so the picture keeps playing while you turn knobs.
    addAndMakeVisible (playButton);
    playButton.setClickingTogglesState (true);

    if (PluginConfig::isFreq)
    {
        addAndMakeVisible (tooltipsButton);
        tooltipsButton.setTooltip ("Tooltips: show an explanation when you hover over a control. Switch off once you know your way around.");
        tooltipsButton.setToggleState (processor.areTooltipsEnabled(), juce::dontSendNotification);
        tooltipsButton.onClick = [this]
        {
            processor.setTooltipsEnabled (tooltipsButton.getToggleState());
            updateTooltipWindow();
        };
        updateTooltipWindow();

        addAndMakeVisible (oscButton);
        oscButton.setTooltip (tooltipFor ("oscOn"));
        oscAttachment = std::make_unique<APVTS::ButtonAttachment> (processor.apvts, "oscOn", oscButton);

        loadButton.setTooltip ("Load Image: choose a JPG, PNG or GIF to play. You can also drag a file onto the picture. The picture is saved with your project.");
        playButton.setTooltip ("Play: holds a C3 so you can hear the picture without a keyboard. Click again to stop.");
        invertButton.setTooltip (tooltipFor ("invert"));
    }

    if (PluginConfig::isFreq2)
    {
        addAndMakeVisible (reverseButton);
        reverseButton.setTooltip (tooltipFor ("reverse"));
        reverseAttachment = std::make_unique<APVTS::ButtonAttachment> (processor.apvts, "reverse", reverseButton);

        addAndMakeVisible (savePatchButton);
        savePatchButton.setTooltip ("Save Patch: saves every setting, the picture and the part of it you selected to a patch file, so you can come back to this sound in any project.");
        savePatchButton.onClick = [this] { chooseSavePatch(); };

        addAndMakeVisible (loadPatchButton);
        loadPatchButton.setTooltip ("Load Patch: opens a saved patch, bringing back its picture, selected part and settings. You can also drag a .pfpatch file onto the picture.");
        loadPatchButton.onClick = [this] { chooseLoadPatch(); };
    }
    playButton.setToggleState (processor.isPreviewHeld(), juce::dontSendNotification);
    playButton.onClick = [this]
    {
        processor.setPreviewHeld (playButton.getToggleState());
        playButton.setButtonText (playButton.getToggleState() ? "Stop" : "Play");
    };
    playButton.setButtonText (playButton.getToggleState() ? "Stop" : "Play");

    addChoice ("loop", "Scan Mode");
    addChoice ("tuning", "Tuning");
    addChoice ("partials", "Partials");

    if (PluginConfig::isSplit)
        addChoice ("filterType", "Filter Type");

    if (PluginConfig::isFreq2)
        addChoice ("stereoSource", "Stereo Source");

    addAndMakeVisible (invertButton);
    invertAttachment = std::make_unique<APVTS::ButtonAttachment> (processor.apvts, "invert", invertButton);

    mainRow = { addKnob ("scan", "Scan Time"), addKnob ("range", "Range"), addKnob ("contrast", "Contrast"),
                addKnob ("threshold", "Threshold"), addKnob ("tilt", "Tilt"),
                addKnob ("width", PluginConfig::isFreq2 ? "Stereo Width" : "Colour Width") };

    if (PluginConfig::isSplit)
    {
        mainRow.push_back (addKnob ("gain", "Gain"));

        groups.push_back ({ "OSCILLATOR ENVELOPE",
                            { addKnob ("attack", "Attack"), addKnob ("decay", "Decay"),
                              addKnob ("sustain", "Sustain"), addKnob ("release", "Release") }, {} });
        groups.push_back ({ "FILTER",
                            { addKnob ("cutoff", "Cutoff"), addKnob ("resonance", "Resonance"),
                              addKnob ("filterEnvAmount", "Env Amount") }, {} });
        groups.push_back ({ "FILTER ENVELOPE",
                            { addKnob ("filterAttack", "Attack"), addKnob ("filterDecay", "Decay"),
                              addKnob ("filterSustain", "Sustain"), addKnob ("filterRelease", "Release") }, {} });

        if (PluginConfig::isFreq)
        {
            addAndMakeVisible (subButton);
            subButton.setTooltip (tooltipFor ("subOn"));
            subAttachment = std::make_unique<APVTS::ButtonAttachment> (processor.apvts, "subOn", subButton);
            std::vector<Knob*> subKnobs { addKnob ("subWave", "Wave"), addKnob ("subOctave", "Octave"), addKnob ("subFine", "Fine"),
                                          addKnob ("subDrive", "Drive") };

            if (PluginConfig::isFreq3)
                subKnobs.push_back (addKnob ("subFollow", "Follow"));

            subKnobs.push_back (addKnob ("subLevel", "Level"));
            groups.push_back ({ "SUB OSC", subKnobs, {}, &subButton });
        }
    }
    else
    {
        mainRow.push_back (addKnob ("attack", "Attack"));
        mainRow.push_back (addKnob ("release", "Release"));
        mainRow.push_back (addKnob ("gain", "Gain"));
    }

    processor.addChangeListener (this);
    refreshImage();

    setResizable (true, true);

    if (PluginConfig::isFreq)
    {
        if (PluginConfig::isFreq3)
        {
            // Smaller windows shrink the whole interface, so it fits small screens.
            setResizeLimits (juce::roundToInt ((float) designWidth * minUiScale),
                             juce::roundToInt ((float) (getFixedHeight() + 200) * minUiScale),
                             2300, getFixedHeight() + 1100);

            const auto saved = processor.getEditorSize();
            int width = 1320;

            if (saved.width > 0)
                width = saved.width;
            else if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            {
                // First opening: start small enough to fit the screen.
                const float fit = juce::jmin ((float) display->userArea.getWidth() * 0.95f / 1320.0f,
                                              (float) display->userArea.getHeight() * 0.85f / (float) (getFixedHeight() + 400));
                width = juce::roundToInt (1320.0f * juce::jlimit (minUiScale, 1.0f, fit));
            }

            setSize (width, saved.height > 0 ? saved.height
                                             : juce::roundToInt ((float) (getFixedHeight() + 400) * juce::jmin (1.0f, (float) width / 1320.0f)));
        }
        else
        {
            setResizeLimits (1180, getFixedHeight() + 200, 2300, getFixedHeight() + 1100);
            setSize (1280, getFixedHeight() + 400);
        }

        fitWindowToImage();
    }
    else if (PluginConfig::isSplit)
    {
        setResizeLimits (940, 660, 2000, 1500);
        setSize (1020, 780);
    }
    else
    {
        setResizeLimits (760, 520, 1800, 1300);
        setSize (900, 620);
    }

    rememberSize = PluginConfig::isFreq3;
    updateInactiveControls();
    startTimerHz (30);
}

PhotoToFrequencyEditor::~PhotoToFrequencyEditor()
{
    processor.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

PhotoToFrequencyEditor::Knob* PhotoToFrequencyEditor::addKnob (const juce::String& paramId, const juce::String& title)
{
    auto* knob = knobs.add (new Knob());
    knob->paramId = paramId;

    addAndMakeVisible (knob->slider);
    knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    knob->attachment = std::make_unique<APVTS::SliderAttachment> (processor.apvts, paramId, knob->slider);

    if (auto* param = processor.apvts.getParameter (paramId))
        if (param->getLabel().isNotEmpty())
            knob->slider.setTextValueSuffix (" " + param->getLabel());

    // A knob with only a few steps would otherwise need a very long drag to
    // reach the next one, so it feels stuck. Give each step about 40 pixels.
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (paramId)))
        knob->slider.setMouseDragSensitivity (juce::jmax (40, 40 * (choice->choices.size() - 1)));

    addAndMakeVisible (knob->label);
    knob->label.setText (title, juce::dontSendNotification);
    knob->label.setJustificationType (juce::Justification::centred);
    knob->label.setFont (uiFont (13.0f));
    knob->label.setColour (juce::Label::textColourId, textColour);

    if (PluginConfig::isFreq3)
        if (auto* param = processor.apvts.getParameter (paramId))
            knob->slider.setTitle (param->getName (64));   // the full name: "Filter Attack", not just "Attack"

    if (PluginConfig::isFreq)
    {
        knob->slider.setTooltip (tooltipFor (paramId));
        knob->label.setTooltip (tooltipFor (paramId));
    }

    return knob;
}

PhotoToFrequencyEditor::Choice* PhotoToFrequencyEditor::addChoice (const juce::String& paramId, const juce::String& title)
{
    auto* choice = choices.add (new Choice());

    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (paramId)))
    {
        // Only the text differs: the parameter stores the position in the list.
        auto items = param->choices;

        for (auto& item : items)
            item = onScreen (item);

        choice->box.addItemList (items, 1);
    }

    addAndMakeVisible (choice->box);
    choice->attachment = std::make_unique<APVTS::ComboBoxAttachment> (processor.apvts, paramId, choice->box);

    addAndMakeVisible (choice->label);
    choice->label.setText (title, juce::dontSendNotification);
    choice->label.setFont (uiFont (13.0f));
    choice->label.setColour (juce::Label::textColourId, dimText);

    if (PluginConfig::isFreq3)
        choice->box.setTitle (title);

    if (PluginConfig::isFreq)
    {
        choice->box.setTooltip (tooltipFor (paramId));
        choice->label.setTooltip (tooltipFor (paramId));
    }

    return choice;
}

//==============================================================================
int PhotoToFrequencyEditor::getControlsHeight() const
{
    int height = 20 + choiceRowHeight + 8 + knobRowHeight;

    if (! groups.empty())
        height += 10 + groupTitleHeight + knobRowHeight;

    return height;
}

int PhotoToFrequencyEditor::getFixedHeight() const
{
    return 2 * margin + (headerHeight - 10) + 10 + margin + getControlsHeight();
}

void PhotoToFrequencyEditor::fitWindowToImage()
{
    if (! PluginConfig::isFreq || getWidth() <= 0)
        return;

    const auto image = processor.getPreviewImage();
    imageAspect = image.isValid() ? (float) image.getWidth() / (float) juce::jmax (1, image.getHeight()) : 2.0f;

    // The window opens at a height that fits a laptop screen; where the picture
    // would need more, the panel is narrower instead. Enlarging the window
    // enlarges the picture.
    const float scale = PluginConfig::isFreq3 ? juce::jmin (1.0f, (float) getWidth() / (float) designWidth) : 1.0f;
    const int pictureWidth = juce::roundToInt ((float) getWidth() / scale) - 2 * margin;
    const int pictureHeight = juce::jlimit (220, 520, juce::roundToInt ((float) pictureWidth / imageAspect));
    const auto saved = PluginConfig::isFreq3 ? processor.getEditorSize() : PhotoToFrequencyProcessor::EditorSize();

    if (saved.height > 0 && std::abs (saved.aspect - imageAspect) < 0.01f)
        setSize (saved.width, saved.height);
    else
        setSize (getWidth(), juce::roundToInt ((float) (getFixedHeight() + pictureHeight) * scale));

    resized();
    repaint();
}

void PhotoToFrequencyEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.addTransform (juce::AffineTransform::scale (uiScale));
    const juce::Rectangle<int> whole (juce::roundToInt ((float) getWidth() / uiScale), juce::roundToInt ((float) getHeight() / uiScale));

    // Header
    auto header = whole.reduced (margin).removeFromTop (headerHeight - 10);
    g.setColour (textColour);
    g.setFont (uiFont (20.0f, true));
    g.drawText (PluginConfig::displayName,
                header.removeFromLeft (PluginConfig::isFreq2 ? 150 : PluginConfig::isFreq ? 130 : PluginConfig::isSplit ? 260 : 210),
                juce::Justification::centredLeft);

    g.setFont (uiFont (13.0f));
    g.setColour (statusMessage.isNotEmpty() ? accent : dimText);
    auto info = statusMessage.isNotEmpty() ? statusMessage
              : imageName.isNotEmpty()     ? imageName
                                           : juce::String ("Built-in picture - drop a JPG here or use Load Image");

    if (statusMessage.isEmpty() && patchName.isNotEmpty())
        info = "Patch: " + patchName + "   |   " + (imageName.isNotEmpty() ? imageName : juce::String ("built-in picture"));

    const auto infoArea = header.withTrimmedRight (PluginConfig::isFreq2 ? 600 : PluginConfig::isFreq ? 350 : 240).reduced (8, 0);

   #if PTF_VARIANT >= 4
    if (statusMessage.isNotEmpty())
    {
        // Errors stand out by shape and weight, not by a slightly different shade.
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (infoArea.toFloat(), 4.0f);
        g.setColour (juce::Colours::black);
        g.setFont (uiFont (13.0f, true));
        g.drawFittedText ("Error: " + statusMessage, infoArea.reduced (6, 0), juce::Justification::centredLeft, 2);
    }
    else
    {
        g.drawText (juce::String ("v") + JucePlugin_VersionString + "   |   " + info, infoArea, juce::Justification::centredLeft, true);
    }
   #else
    g.drawText (info, infoArea, juce::Justification::centredLeft, true);
   #endif

    // Controls panel
    const auto controls = whole.reduced (margin).removeFromBottom (getControlsHeight());
    g.setColour (panel);
    g.fillRoundedRectangle (controls.toFloat(), 6.0f);

    // Group titles, each with a rule across its knobs
    g.setFont (uiFont (11.0f, true));

    for (auto& group : groups)
    {
        auto titleArea = group.bounds.withHeight (groupTitleHeight).reduced (6, 0);

        if (group.toggle != nullptr)
            titleArea.removeFromRight (group.toggle->getWidth());
        g.setColour (outline);
        g.fillRect (titleArea.withTop (titleArea.getBottom() - 4).withHeight (1));
        g.setColour (accent);
        g.drawText (group.title, titleArea.withTrimmedBottom (6), juce::Justification::centredLeft);
    }
}

void PhotoToFrequencyEditor::resized()
{
    uiScale = PluginConfig::isFreq3 ? juce::jmin (1.0f, (float) getWidth() / (float) designWidth,
                                                  (float) getHeight() / (float) (getFixedHeight() + 200))
                                    : 1.0f;

    if (uiScale <= 0.0f)
        return;

    for (auto* child : getChildren())
        if (dynamic_cast<juce::TooltipWindow*> (child) == nullptr
             && dynamic_cast<juce::ResizableCornerComponent*> (child) == nullptr)
            child->setTransform (juce::AffineTransform::scale (uiScale));

    if (rememberSize)
        processor.setEditorSize ({ getWidth(), getHeight(), imageAspect });

    auto bounds = juce::Rectangle<int> (juce::roundToInt ((float) getWidth() / uiScale),
                                        juce::roundToInt ((float) getHeight() / uiScale)).reduced (margin);

    auto header = bounds.removeFromTop (headerHeight - 10);
    playButton.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    loadButton.setBounds (header.removeFromRight (130));

    if (PluginConfig::isFreq)
    {
        if (PluginConfig::isFreq2)
        {
            header.removeFromRight (12);
            savePatchButton.setBounds (header.removeFromRight (112));
            header.removeFromRight (8);
            loadPatchButton.setBounds (header.removeFromRight (112));
        }

        header.removeFromRight (12);
        tooltipsButton.setBounds (header.removeFromRight (96));
    }

    auto controls = bounds.removeFromBottom (getControlsHeight()).reduced (12, 10);
    bounds.removeFromTop (10);
    bounds.removeFromBottom (margin);

    if (PluginConfig::isFreq && bounds.getWidth() > 0 && bounds.getHeight() > 0)
    {
        // The panel takes the picture's own shape, as large as fits, centred.
        const float areaAspect = (float) bounds.getWidth() / (float) bounds.getHeight();
        const int width  = imageAspect >= areaAspect ? bounds.getWidth()
                                                     : juce::roundToInt ((float) bounds.getHeight() * imageAspect);
        const int height = imageAspect >= areaAspect ? juce::roundToInt ((float) bounds.getWidth() / imageAspect)
                                                     : bounds.getHeight();
        bounds = bounds.withSizeKeepingCentre (juce::jmax (40, width), juce::jmax (40, height));
    }

    picture.setBounds (bounds);

    // Choices
    auto topRow = controls.removeFromTop (choiceRowHeight);
    const int toggleSpace = PluginConfig::isFreq2 ? 310 : PluginConfig::isFreq ? 210 : 110;
    const int choiceWidth = juce::jmin (190, (topRow.getWidth() - toggleSpace) / juce::jmax (1, choices.size()));

    for (auto* choice : choices)
    {
        auto cell = topRow.removeFromLeft (choiceWidth).withTrimmedRight (12);
        choice->label.setBounds (cell.removeFromTop (18));
        choice->box.setBounds (cell.removeFromTop (26));
    }

    invertButton.setBounds (topRow.removeFromLeft (100).withTrimmedTop (18).withHeight (26));

    if (PluginConfig::isFreq2)
        reverseButton.setBounds (topRow.removeFromLeft (100).withTrimmedTop (18).withHeight (26));

    if (PluginConfig::isFreq)
        oscButton.setBounds (topRow.removeFromLeft (100).withTrimmedTop (18).withHeight (26));

    auto layOutKnobs = [] (const std::vector<Knob*>& row, juce::Rectangle<int> area, int knobWidth)
    {
        for (auto* knob : row)
        {
            auto cell = area.removeFromLeft (knobWidth);
            knob->label.setBounds (cell.removeFromTop (18));
            knob->slider.setBounds (cell.reduced (2, 0));
        }
    };

    // Main knob row
    controls.removeFromTop (8);
    auto mainArea = controls.removeFromTop (knobRowHeight);
    layOutKnobs (mainRow, mainArea, mainArea.getWidth() / juce::jmax (1, (int) mainRow.size()));

    // Envelope and filter groups
    if (! groups.empty())
    {
        controls.removeFromTop (10);
        auto groupArea = controls;

        int totalKnobs = 0;
        for (auto& group : groups)
            totalKnobs += (int) group.knobs.size();

        constexpr int gap = 14;
        const int knobWidth = (groupArea.getWidth() - gap * ((int) groups.size() - 1)) / juce::jmax (1, totalKnobs);

        for (auto& group : groups)
        {
            group.bounds = groupArea.removeFromLeft (knobWidth * (int) group.knobs.size());
            groupArea.removeFromLeft (gap);
            layOutKnobs (group.knobs, group.bounds.withTrimmedTop (groupTitleHeight), knobWidth);

            if (group.toggle != nullptr)
                group.toggle->setBounds (group.bounds.withHeight (groupTitleHeight - 4).removeFromRight (58));
        }
    }
}

//==============================================================================
void PhotoToFrequencyEditor::updateTooltipWindow()
{
    if (tooltipsButton.getToggleState())
    {
        // Added as a child of the editor so tooltips also work inside a host's plugin window.
        if (tooltipWindow == nullptr)
            tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 600);
    }
    else
    {
        tooltipWindow.reset();
    }
}

void PhotoToFrequencyEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshImage();
}

void PhotoToFrequencyEditor::refreshImage()
{
    picture.setImage (processor.getPreviewImage());
    imageHasColour = hasColour (processor.getPreviewImage());
    imageName = processor.getImageName();
    patchName = PluginConfig::isFreq2 ? processor.getPatchName() : juce::String();
    fitWindowToImage();
    repaint();
}

void PhotoToFrequencyEditor::timerCallback()
{
    picture.refresh();

    if (PluginConfig::isFreq3)
    {
        if (playButton.getToggleState() != processor.isPreviewHeld())
        {
            playButton.setToggleState (processor.isPreviewHeld(), juce::dontSendNotification);
            playButton.setButtonText (processor.isPreviewHeld() ? "Stop" : "Play");
        }

        updateInactiveControls();
    }
}

float PhotoToFrequencyEditor::getUiScale() const
{
    return uiScale;
}

void PhotoToFrequencyEditor::setKnobState (const juce::String& paramId, const juce::String& title, const juce::String& reason)
{
    for (auto* knob : knobs)
    {
        if (knob->paramId != paramId)
            continue;

        const bool active = reason.isEmpty();

        // Dimmed, not disabled: it can still be set up before it takes effect.
        knob->slider.setAlpha (active ? 1.0f : 0.4f);
        knob->label.setText (title, juce::dontSendNotification);
        knob->slider.setTooltip (active ? tooltipFor (paramId) : reason + "\n\n" + tooltipFor (paramId));
        knob->label.setTooltip (knob->slider.getTooltip());
        knob->slider.setDescription (reason);
    }
}

void PhotoToFrequencyEditor::updateInactiveControls()
{
    if (! PluginConfig::isFreq3)
        return;

    auto value = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load(); };

    const bool harmonic = juce::roundToInt (value ("tuning")) == (int) EngineParams::harmonic;
    setKnobState ("range", harmonic ? "Range: unused" : "Range",
                  harmonic ? "Not used now: Tuning is Harmonic." : "");

    const bool mono = juce::roundToInt (value ("stereoSource")) == 0 && ! imageHasColour;
    setKnobState ("width", mono ? "Width: unused" : "Stereo Width",
                  mono ? "Not used now: the picture has no color. Set Stereo Source to Alternate or Pitch." : "");

    const bool subOff = value ("subOn") < 0.5f;
    const bool noEnv = std::abs (value ("filterEnvAmount")) < 0.5f;

    for (auto& group : groups)
    {
        juce::String title, reason;
        std::vector<Knob*>* row = &group.knobs;

        if (group.title.startsWith ("SUB OSC"))
        {
            title = subOff ? "SUB OSC (off)" : "SUB OSC";
            reason = subOff ? "Not used now: the sub oscillator is off." : "";
        }
        else if (group.title.startsWith ("FILTER ENVELOPE"))
        {
            title = noEnv ? "FILTER ENVELOPE (Env Amount is 0)" : "FILTER ENVELOPE";
            reason = noEnv ? "Not used now: Env Amount is 0." : "";
        }
        else
            continue;

        for (auto* knob : *row)
            setKnobState (knob->paramId, knob->label.getText(), reason);

        if (group.title != title)
        {
            group.title = title;
            repaint();
        }
    }
}

void PhotoToFrequencyEditor::showError (const juce::String& message)
{
    statusMessage = message;

    if (PluginConfig::isFreq3 && message.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement ("Error: " + message,
                                                      juce::AccessibilityHandler::AnnouncementPriority::high);
    repaint();
}

void PhotoToFrequencyEditor::chooseFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Choose a picture",
                                                       juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                       "*.jpg;*.jpeg;*.jpe;*.png;*.gif");

    const juce::Component::SafePointer<PhotoToFrequencyEditor> safeThis (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();

                                  if (safeThis != nullptr && file != juce::File())
                                      safeThis->loadFile (file);
                              });
}

void PhotoToFrequencyEditor::loadFile (const juce::File& file)
{
    showError (processor.loadImageFile (file) ? juce::String()
                                              : "Couldn't read " + file.getFileName() + " as a JPG, PNG or GIF");
}

juce::File PhotoToFrequencyEditor::getPatchFolder()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                    .getChildFile (juce::String (PluginConfig::displayName) + " Patches");
    folder.createDirectory();
    return folder;
}

void PhotoToFrequencyEditor::chooseSavePatch()
{
    auto suggested = patchName.isNotEmpty() ? patchName
                   : imageName.isNotEmpty() ? juce::File::createLegalFileName (juce::File (imageName).getFileNameWithoutExtension())
                                            : juce::String ("New Patch");

    fileChooser = std::make_unique<juce::FileChooser> ("Save patch",
                                                       getPatchFolder().getChildFile (suggested + PluginConfig::patchExtension),
                                                       juce::String ("*") + PluginConfig::patchExtension);

    const juce::Component::SafePointer<PhotoToFrequencyEditor> safeThis (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  auto file = chooser.getResult();

                                  if (safeThis == nullptr || file == juce::File())
                                      return;

                                  file = file.withFileExtension (PluginConfig::patchExtension);
                                  safeThis->showError (safeThis->processor.savePatch (file)
                                                         ? juce::String()
                                                         : "Couldn't save " + file.getFileName() + " in the folder "
                                                             + file.getParentDirectory().getFileName());
                                  safeThis->refreshImage();
                              });
}

void PhotoToFrequencyEditor::chooseLoadPatch()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Load patch", getPatchFolder(),
                                                       juce::String ("*") + PluginConfig::patchExtension);

    const juce::Component::SafePointer<PhotoToFrequencyEditor> safeThis (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();

                                  if (safeThis != nullptr && file != juce::File())
                                      safeThis->loadPatchFile (file);
                              });
}

void PhotoToFrequencyEditor::loadPatchFile (const juce::File& file)
{
    showError (processor.loadPatch (file) ? juce::String()
                                          : "Couldn't read " + file.getFileName() + " as a " + PluginConfig::displayName + " patch");
    refreshImage();
}

bool PhotoToFrequencyEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        // Photo Freq 3 accepts any file, so it can say why one won't load.
        if (PluginConfig::isFreq3 || isImageFile (f) || isPatchFile (f))
            return true;

    return false;
}

void PhotoToFrequencyEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    picture.setDragHighlight (true);
}

void PhotoToFrequencyEditor::fileDragExit (const juce::StringArray&)
{
    picture.setDragHighlight (false);
}

void PhotoToFrequencyEditor::filesDropped (const juce::StringArray& files, int, int)
{
    picture.setDragHighlight (false);

    for (auto& f : files)
    {
        if (isPatchFile (f))
        {
            loadPatchFile (juce::File (f));
            return;
        }

        if (isImageFile (f))
        {
            loadFile (juce::File (f));
            return;
        }
    }

    if (PluginConfig::isFreq3 && ! files.isEmpty())
        showError (juce::File (files[0]).getFileName() + " isn't supported. Use a JPG, PNG, GIF or .pfpatch file.");
}
