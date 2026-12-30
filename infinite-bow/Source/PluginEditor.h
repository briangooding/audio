#pragma once

#include "PluginProcessor.h"

/** Draws part of a guitar (bridge, two pickups, six strings) with the bow
    device at the Placement position, glowing while it plays, and the note it
    is sustaining. */
class StringView final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    explicit StringView (InfiniteBowProcessor&);

    /** Called from the editor's timer; repaints when something changed. */
    void refresh();

    void paint (juce::Graphics&) override;

private:
    InfiniteBowProcessor& processor;
    float placement = 0.65f, envelope = 0.0f, frequency = 0.0f, harmonic = 0.0f;
    bool sounding = false, nylon = false;
    float phase = 0.0f;
};

//==============================================================================
class InfiniteBowEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit InfiniteBowEditor (InfiniteBowProcessor&);
    ~InfiniteBowEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Fader
    {
        juce::Slider slider { juce::Slider::LinearVertical, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    struct Group
    {
        juce::String title;
        std::vector<Fader*> faders;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    Fader* addFader (const juce::String& paramId, const juce::String& title);
    void updateTooltipWindow();
    void setStrings (bool nylon);

    static juce::String tooltipFor (const juce::String& paramId);

    InfiniteBowProcessor& processor;
    juce::LookAndFeel_V4 lookAndFeel;

    StringView stringView;
    juce::ToggleButton tooltipsButton { "Tooltips" };
    juce::Label stringsLabel;
    juce::Label soundLabel;
    juce::ComboBox soundBox;
    juce::TextButton steelButton { "Steel" }, nylonButton { "Nylon" };
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    juce::OwnedArray<Fader> faders;
    std::vector<Group> groups;
    bool shownNylon = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InfiniteBowEditor)
};
