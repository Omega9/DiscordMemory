#pragma once

#include "PluginProcessor.h"
#include "ThemeCompat.h"
#include <SurgeUI/SurgeLookAndFeel.h>
#include <SurgeUI/DiceButton.h>
#include <SurgeUI/CardOverlay.h>
#include <SurgeUI/PianoKeyboard.h>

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
    // The keyboard itself is SurgeUI's; this is only the plugin's wiring:
    // clicks play through the processor, right-click marks an F-key, and the
    // per-key state comes from the processor's published masks. SurgeUI draws
    // a centred fixed-width key zone, so the subclass below only overrides
    // the geometry to fill the plate edge to edge as before.
    class Keys final : public surge::PianoKeyboard
    {
    public:
        void paint (juce::Graphics&) override;

        // Hit testing must use the same geometry as paint(): the library's
        // noteAt() assumes its own centred, narrower key zone.
        int noteAt (juce::Point<float>) const override;

        juce::Rectangle<float> whiteRect (int note) const;
        juce::Rectangle<float> blackRect (int note) const;

    private:
        float whiteW() const;
        int whiteCount() const;
        int whiteIndex (int note) const;
    };

    class Keyboard final : public juce::Component
    {
    public:
        explicit Keyboard (DiscordMemoryProcessor&);

        void setLowestKey (int note);
        int  getLowestKey() const;

        // The keys must cover the whole wrapper; without this they stay 0x0.
        void resized() override;

        Keys keys;

        /** Asks before removing a mark from a key that holds a chord. */
        std::function<bool (int)> confirmRemove;

    private:
        void toggleFunctional (int note);
        surge::PianoKeyboard::KeyState stateFor (int note) const;

        DiscordMemoryProcessor& proc;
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
        PlatedButton (const juce::String& caption)
            : juce::Button (caption), text (caption) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void setCaption (const juce::String& newText) { text = newText; repaint(); }
    private:
        juce::String text;
    };

    // Modal confirmation: the frame, insets and click rules come from
    // surge::CardOverlay, only the content is this plugin's.
    class ConfirmCard final : public surge::CardOverlay
    {
    public:
        ConfirmCard();
        void ask (const juce::String& title, const juce::String& message,
                  const juce::String& ok, const juce::String& cancel,
                  std::function<void (bool)> cb);
        juce::Component& backdrop() noexcept { return shade; }

        /** The card was closed without an answer: report "cancel" to the host
            dialog that is waiting for it. Safe when no dialog is pending. */
        void cancelPending()
        {
            auto cb = callback;
            callback = {};
            if (cb) cb (false);
        }

    protected:
        void layoutContent (juce::Rectangle<int>) override;
        void paintContent (juce::Graphics&) override;
        bool handleClick (const juce::Point<int>&) override;

    private:
        // Full-size darkening layer behind the card, kept out of the card's
        // own bounds so the tunnel still reaches it.
        struct Shade final : public juce::Component
        {
            void paint (juce::Graphics&) override {}
        };
        Shade shade;
        juce::Label titleLabel, messageLabel;
        PlatedButton okButton { "OK" }, cancelButton { "Cancel" };
        std::function<void (bool)> callback;
    };

    // Help: the whole algorithm in one plate.
    class HelpCard final : public surge::CardOverlay
    {
    public:
        explicit HelpCard (DiscordMemoryProcessor&);
    protected:
        void layoutContent (juce::Rectangle<int>) override;
        void paintContent (juce::Graphics&) override;
    private:
        juce::Label body;
    };

    class AboutCard final : public surge::CardOverlay
    {
    public:
        AboutCard();
        std::function<void()> onSchemeToggle;
        void applyScheme();

    protected:
        void layoutContent (juce::Rectangle<int>) override;
        void paintContent (juce::Graphics&) override;
        bool handleClick (const juce::Point<int>&) override;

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
    surge::SurgeLookAndFeel lnf;

    Keyboard keyboard;
    SlotList      slotList;

    TitleButton  titleButton;
    surge::DiceButton diceButton;
    PlatedButton clearButton { "Clear All" };
    PlatedButton helpButton  { "Help" };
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
