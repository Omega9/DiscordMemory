#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel.h"

// =============================================================================
//  Discord Memory user interface.
//
//  Header:  mandala + wordmark, dice, EDIT switch, CLEAR ALL.
//  Left:    88-key keyboard at real piano proportions with prev/next octave.
//  Right:   saved slots — one row per F-key, edited as text.
//  Bottom:  labelled settings: polyphonic input, on slot release.
// =============================================================================
class DiscordMemoryEditor final : public juce::AudioProcessorEditor,
                                  private juce::ValueTree::Listener,
                                  private juce::Timer
{
public:
    explicit DiscordMemoryEditor (DiscordMemoryProcessor&);
    ~DiscordMemoryEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool keyPressed (const juce::KeyPress&) override;

private:
    // --- Keyboard ------------------------------------------------------------
    class PianoKeyboard final : public juce::Component
    {
    public:
        explicit PianoKeyboard (DiscordMemoryProcessor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

        void setLowestKey (int note);
        int  getLowestKey() const noexcept { return lowestKey; }

        int  noteAt (juce::Point<float>) const;
        juce::Rectangle<float> whiteKeyArea (int note) const;
        juce::Rectangle<float> blackKeyArea (int note) const;

        std::function<bool (int)> confirmRemove;

    private:
        int     whiteKeyCount() const;
        int     whiteKeyIndex (int note) const;
        void    toggleFunctional (int note);

        DiscordMemoryProcessor& proc;
        int  lowestKey = dm::kDefaultLowestKey;
        int  hoveredNote = -1;
        int  mouseNote = -1;
    };

    // --- Slot list: one editable text row per F-key --------------------------
    class SlotList final : public juce::Component
    {
    public:
        explicit SlotList (DiscordMemoryProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

        void refresh();
        void setSelected (int note);
        int  getSelected() const noexcept { return selected; }

    private:
        struct Row
        {
            int note = -1;
            dm::Chord chord;
            juce::Label noteLabel;
            juce::Label chordLabel;
            juce::Rectangle<int> area;
        };

        void rebuildRows();
        void commitText (int note, const juce::String& text);
        void showMenu (int note);

    public:
        std::function<void (int, const juce::String&, const juce::String&,
                            std::function<void (bool)>)> onConfirmRequest;

    private:
        void flash (int note);

        DiscordMemoryProcessor& proc;
        juce::OwnedArray<Row> rows;
        int  selected = -1;
        int  flashed = -1;
        juce::Viewport viewport;
        juce::Component rowHolder;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlotList)
    };

    class IconButton final : public juce::Button
    {
    public:
        IconButton (const juce::String& name, const juce::String& glyph);
        void paintButton (juce::Graphics&, bool over, bool down) override;
    private:
        juce::String glyph;
    };

    class DiceButton final : public juce::Button
    {
    public:
        DiceButton() : juce::Button ("dice") { setTooltip ("Random chord into the selected slot"); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void roll() { face = 1 + juce::Random::getSystemRandom().nextInt (6); repaint(); }
    private:
        int face = 6;
    };

    class TitleButton final : public juce::Button
    {
    public:
        TitleButton() : juce::Button ("about") { setTooltip ("About Discord Memory"); }
        void paintButton (juce::Graphics&, bool over, bool) override;
    };

    // A text that opens a link on click, styled like every other label.
    class LinkText final : public juce::Component
    {
    public:
        LinkText (const juce::String& t, juce::URL u) : text (t), url (std::move (u))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { hover = true;  repaint(); }
        void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseUp (const juce::MouseEvent&) override { url.launchInDefaultBrowser(); }
        void setStyle (juce::Font f, juce::Colour c) { font = f; colour = c; repaint(); }

    private:
        juce::String text;
        juce::URL url;
        juce::Font font { juce::FontOptions (13.0f) };
        juce::Colour colour = juce::Colours::white;
        bool hover = false;
    };

    // --- Small controls ------------------------------------------------------
    class PlatedButton final : public juce::Button
    {
    public:
        PlatedButton (const juce::String& componentName, const juce::String& caption)
            : juce::Button (componentName), text (caption) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void setCaption (const juce::String& newText) { text = newText; repaint(); }
    private:
        juce::String text;
    };

    // Modal confirmation, drawn in the plugin palette instead of the host's.
    class ConfirmCard final : public juce::Component
    {
    public:
        ConfirmCard();
        void paint (juce::Graphics&) override;
        void resized() override;
        void show (const juce::String& title, const juce::String& message,
                   const juce::String& ok, const juce::String& cancel,
                   std::function<void (bool)> cb);
        void mouseDown (const juce::MouseEvent&) override;
        std::function<void()> onCancel;

    private:
        juce::Label titleLabel, messageLabel;
        PlatedButton okButton { "ok", "OK" }, cancelButton { "cancel", "Cancel" };
        std::function<void (bool)> callback;
    };

    // Help: the whole algorithm in one plate.
    class HelpCard final : public juce::Component
    {
    public:
        explicit HelpCard (DiscordMemoryProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        std::function<void()> onClose;
    private:
        juce::Label body;
    };

    class AboutCard final : public juce::Component
    {
    public:
        AboutCard();
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

        std::function<void()> onClose;
        std::function<void()> onSchemeToggle;
        void applyScheme();

    private:
        juce::Label  info, prefix;
        LinkText     link { "https://omega9.web.app", juce::URL ("https://omega9.web.app") };
    };

    // --- Actions -------------------------------------------------------------
    void refreshColours();
    void updateModeState();
    void rollRandom();
    void clearAll();
    void shiftOctave (int delta);
    void showHelp();
    void confirm (const juce::String& title, const juce::String& message,
                  const juce::String& ok, const juce::String& cancel,
                  std::function<void (bool)> cb);
    void setVisibleLowest (int note);
    void refreshOctaveLabel();
    void timerCallback() override;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;

    DiscordMemoryProcessor& processor;
    TMLookAndFeel lnf;

    PianoKeyboard keyboard;
    SlotList      slotList;

    TitleButton  titleButton;
    DiceButton   diceButton;
    PlatedButton clearButton { "clear", "Clear All" };
    PlatedButton helpButton  { "help",  "Help" };
    juce::ToggleButton editToggle;
    juce::Label  editLabel;

    IconButton   octaveDown { "octaveDown", "<" };
    IconButton   octaveUp   { "octaveUp",   ">" };
    juce::Label  octaveLabel;

    juce::ToggleButton polyToggle;
    juce::Label        polyLabel;
    juce::Label        polyCaption { {}, "POLYPHONIC INPUT" };
    juce::Label        polyNote;
    juce::Label        releaseNote;
    juce::Label        slotCaption { {}, "SLOT SELECTION" };
    juce::ComboBox     slotBox;
    juce::Label        slotNote;
    juce::ComboBox     releaseBox;
    juce::Label        releaseCaption { {}, "ON SLOT RELEASE" };
    juce::Label        hintLabel;

    juce::TooltipWindow tooltip { this, 1200 };
    AboutCard aboutCard;
    ConfirmCard confirmCard;
    HelpCard helpCard;

    juce::Rectangle<int> headerArea, keyboardArea, listArea, settingsArea;

    uint32_t lastBankRevision = 0xFFFFFFFFu;
    int      lastActiveSlot = -2;
    int      lastRecordSlot = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DiscordMemoryEditor)
};
