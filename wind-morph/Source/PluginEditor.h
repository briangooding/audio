#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

/** The two skins. Creamsicle: orange and cream with black text. Dark: warm
    near-black with the same orange and cream text. */
struct Theme
{
    juce::Colour background, panel, panelEdge, header, accent, accentSoft, text, dimText,
                 knobBody, knobTrack, field, fieldText, scopeLine, scopeFill, whiteKey, blackKey;

    static Theme creamsicle();
    static Theme dark();
};

class WindLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void apply (const Theme&);
    const Theme& theme() const noexcept { return t; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;

private:
    Theme t = Theme::creamsicle();
};

/** A knob with its name above and its value below. */
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, const juce::String& tooltip);
    void resized() override;
    juce::Slider slider;

private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** The output waveform, so the shape of the tone can be seen changing as it morphs. */
class Scope final : public juce::Component
{
public:
    explicit Scope (WindMorphProcessor& p) : processor (p) {}
    void paint (juce::Graphics&) override;
    void setTheme (const Theme& th) { theme = th; repaint(); }

    /** Draws the wave alone, with no box. */
    bool bare = false;

private:
    WindMorphProcessor& processor;
    Theme theme = Theme::creamsicle();
    std::array<float, 1536> samples {};
};

/** Everything for one instrument slot. */
class SlotPanel final : public juce::Component
{
public:
    SlotPanel (WindMorphProcessor&, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setTheme (const Theme& th) { theme = th; repaint(); }

#if WM_VARIANT >= 1
    /** Keeps the on/off state, dimming and recordings status up to date. */
    void refreshState();

    /** Called when the Samples button is pressed. */
    std::function<void (int)> onSamplesMenu;

    juce::ToggleButton onToggle, refToggle, refAttackToggle;
    juce::Slider refMix;
    juce::TextButton samplesButton;
    juce::Label refStatus, refMixLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> refToggleAttachment, refAttackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> refMixAttachment;
#endif

private:
    WindMorphProcessor& processor;
    int slot;
    Theme theme = Theme::creamsicle();
    juce::Label exciterLabel;
    juce::ComboBox exciter;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> exciterAttachment;
    juce::OwnedArray<Knob> knobs;   // the slot parameters after the exciter, in order
};

class WindMorphEditor final : public juce::AudioProcessorEditor,
                              public juce::FileDragAndDropTarget,
                              private juce::ChangeListener,
                              private juce::Timer
{
public:
    explicit WindMorphEditor (WindMorphProcessor&);
    ~WindMorphEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    static constexpr int baseWidth = 1180, baseHeight = WM_VARIANT >= 5 ? 888 : WM_VARIANT >= 3 ? 1010 : WM_VARIANT >= 2 ? 978 : WM_VARIANT >= 1 ? 886 : 790;

    /** The size a new window opens at, as a fraction of the full size: the one
        last chosen, made smaller if it wouldn't fit in `screen`. */
    static double scaleToFit (double wanted, juce::Rectangle<int> screen);
    static double openingScale();

    /** Which instrument the editor beside the wheel shows: 0 is A, 1 is B. */
    void showSlot (int);

    /** For tests: switch skins without the button. */
    void setDarkMode (bool);

private:
    class Content;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void applyTheme();
    void refreshFromProcessor();
    void showPatchMenu();
    void stepPatch (int delta);
    void chooseSavePatch();
    void chooseLoadPatch();
    void loadPatchFile (const juce::File&);
#if WM_VARIANT >= 1
    void showSamplesMenu (int slot);
#endif
    static juce::File getPatchFolder();
    juce::Array<juce::File> findUserPatches() const;

    WindMorphProcessor& processor;
    WindLookAndFeel lookAndFeel;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::String statusMessage;
    int refreshCounter = 0, openedWidth = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WindMorphEditor)
};
