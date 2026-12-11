#pragma once

#include "PluginProcessor.h"
#include "ThemeCompat.h"
#include <SurgeUI/SurgeLookAndFeel.h>
#include <SurgeUI/DiceButton.h>
#include <SurgeUI/CardOverlay.h>
#include <SurgeUI/PianoKeyboard.h>
#include <SurgeUI/SurgeHeader.h>
#include <SurgeUI/AboutCard.h>
#include <SurgeUI/Presets.h>
#include <SurgeUI/PresetBar.h>
#include <SurgeUI/PresetCard.h>

// =============================================================================
//  Discord Memory user interface.
//
//  Header:  SurgeUI strip — mandala + wordmark, preset bar, help / dice / reset.
//  Left:    88-key keyboard at real piano proportions with prev/next octave.
//  Right:   saved slots — one row per F-key, edited as text.
//  Bottom:  labelled settings: edit mode, polyphonic input, releases, slots.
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
        void paintRows (juce::Graphics&);

    public:
        std::function<void (int, const juce::String&, const juce::String&,
                            std::function<void (bool)>)> onConfirmRequest;

    private:
        void flash (int note);

        DiscordMemoryProcessor& proc;
        juce::OwnedArray<Row> rows;
        int  selected = -1;
        /** The row whose note is being held by a click: a list choice is a
            chord that sounds and stays, so its note is kept down until
            another row is chosen. */
        int  clickedNote = -1;
        int  flashed = -1;
        juce::Viewport viewport;
        // The rows live inside a viewport, which paints over anything the list
        // draws behind it. Row backgrounds and the selection therefore belong
        // to this component, not to SlotList::paint().
        struct RowHolder final : public juce::Component
        {
            std::function<void (juce::Graphics&)> onPaint;
            void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
        };
        RowHolder rowHolder;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlotList)
    };

    // Red wash for EDIT MODE. It has to be a component: the header paints
    // itself, so a wash drawn in the editor's paint() never reaches it, which
    // is why the strip stopped turning red.
    class Veil final : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
    };

    class IconButton final : public juce::Button
    {
    public:
        IconButton (const juce::String& name, const juce::String& glyph);
        void paintButton (juce::Graphics&, bool over, bool down) override;
    private:
        juce::String glyph;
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

    // --- Actions -------------------------------------------------------------
    void refreshColours();
    void updateModeState();
    void rollRandom();
    void clearAll();
    void shiftOctave (int delta);
    void showHelp();
    void toggleAbout();
    static juce::Image makeMandalaImage();
    void applyChordPreset (int index);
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

    surge::SurgeHeader header;
    surge::DiceButton  diceButton;
    juce::TextButton   clearButton, helpButton;

    // EDIT MODE used to sit in the header between the title and the buttons;
    // it is a setting, so it now lives in the SETTINGS plate.
    juce::ToggleButton editToggle;
    juce::Label  editLabel;
    juce::Label  editCaption { {}, "EDIT MODE" };
    juce::Label  editNote;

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

    Veil editVeil;
    juce::TooltipWindow tooltip { this, 1200 };
    std::unique_ptr<surge::PresetManager> presets;
    std::unique_ptr<surge::PresetBar>     presetBar;
    std::unique_ptr<surge::PresetCard>    presetCard;
    std::unique_ptr<surge::AboutCard>     aboutCard;
    ConfirmCard confirmCard;
    HelpCard helpCard;

    juce::Rectangle<int> headerArea, keyboardArea, listArea, settingsArea;

    int      lastPresetIndex = -1;
    uint32_t lastBankRevision = 0xFFFFFFFFu;
    int      lastActiveSlot = -2;
    int      lastRecordSlot = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DiscordMemoryEditor)
};
