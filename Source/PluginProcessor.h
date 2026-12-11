#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <array>
#include <atomic>
#include <cstdint>

// =============================================================================
//  Discord Memory — chord memory MIDI effect.
//
//  A note on a "functional" key (F-key) is silent and selects a slot. While an
//  F-key is held, any other note played is expanded into the chord stored in
//  that slot, transposed so that the played note sits at the chord's root.
//  In Edit mode, holding an F-key and playing a chord stores that chord in the
//  slot (the lowest recorded note becomes the root, intervals are relative).
//
//  Intended workflow: a MIDI effect in front of the instrument (Reaper calls
//  that position "Input FX"), so that whole chords land in the piano roll.
// =============================================================================

namespace dm
{
constexpr int kMaxChordNotes    = 12;
// A Voice is about 72 bytes, so 64 of them cost under 5 KB. 48 ran out at 10-12
// held keys with 4-5-note chords under Polyphonic Input; 64 leaves room for the
// usual two-handed chord work without a steal on every note.
constexpr int kMaxVoices        = 64;
constexpr int kMaxOutPerVoice   = kMaxChordNotes;
constexpr int kMaxStack         = 8;
constexpr int kVisibleKeys      = 88;
constexpr int kDefaultLowestKey = 21;      // A0
constexpr int kMinLowestKey     = 0;
constexpr int kMaxLowestKey     = 40;      // 40..127

// One stored chord. Intervals are semitones above the lowest note (0 = root),
// velocities are relative to the root's velocity (1.0 = same as the played key).
struct Chord
{
    int count = 0;
    std::array<int8_t, kMaxChordNotes> interval {};
    std::array<float,  kMaxChordNotes> velocity {};

    bool isEmpty() const noexcept { return count == 0; }
    void clear() noexcept         { count = 0; }
};

inline bool isBlackKey (int note) noexcept
{
    const int n = ((note % 12) + 12) % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

inline juce::String noteName (int note)
{
    static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (note < 0 || note > 127) return "--";
    return juce::String (names[note % 12]) + juce::String (note / 12 - 1);
}

// -----------------------------------------------------------------------------
//  Slot bank shared by the message thread and the audio thread.
//  The audio thread only ever copies small POD structures out of it.
// -----------------------------------------------------------------------------
class SlotBank
{
public:
    struct Snapshot
    {
        std::array<bool, 128>      functional {};
        std::array<dm::Chord, 128> chords {};
    };

    bool isFunctional (int note) const noexcept
    {
        if (note < 0 || note > 127) return false;
        const juce::SpinLock::ScopedLockType sl (lock);
        return functional[(size_t) note];
    }

    dm::Chord getChord (int note) const noexcept
    {
        if (note < 0 || note > 127) return {};
        const juce::SpinLock::ScopedLockType sl (lock);
        return chords[(size_t) note];
    }

    void setFunctional (int note, bool on) noexcept
    {
        if (note < 0 || note > 127) return;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            functional[(size_t) note] = on;
        }
        bump();
    }

    void setChord (int note, const dm::Chord& c) noexcept
    {
        if (note < 0 || note > 127) return;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            chords[(size_t) note] = c;
        }
        bump();
    }

    void clearChord (int note) noexcept
    {
        if (note < 0 || note > 127) return;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            chords[(size_t) note].clear();
        }
        bump();
    }

    void clearAllChords() noexcept
    {
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            for (auto& c : chords) c.clear();
        }
        bump();
    }

    void clearAllFunctional() noexcept
    {
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            functional.fill (false);
        }
        bump();
    }

    int countFunctional() const noexcept
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        int n = 0;
        for (auto f : functional) if (f) ++n;
        return n;
    }

    Snapshot takeSnapshot() const noexcept
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        Snapshot s;
        s.functional = functional;
        s.chords = chords;
        return s;
    }

    void replaceAll (const Snapshot& s) noexcept
    {
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            functional = s.functional;
            chords = s.chords;
        }
        bump();
    }

    uint32_t revision() const noexcept { return rev.load (std::memory_order_relaxed); }

private:
    void bump() noexcept { rev.fetch_add (1, std::memory_order_relaxed); }

    mutable juce::SpinLock       lock;
    std::array<bool, 128>        functional {};
    std::array<dm::Chord, 128>   chords {};
    std::atomic<uint32_t>        rev { 0 };
};

// -----------------------------------------------------------------------------
namespace ids
{
inline const juce::String editMode    = "editMode";
inline const juce::String polyphonic  = "polyphonic";
inline const juce::String releaseMode = "releaseMode";
inline const juce::String slotMode    = "slotMode";
inline const juce::String bypass      = "bypass";
}

inline juce::StringArray releaseModeLabels()
{
    return { "Latch (chord holds)", "Fallback to note", "Silence" };
}

// How an F-key selects its slot.
//   Hold   — the slot is active only while the key is down (old behaviour).
//   Toggle — one press latches the slot until another F-key is pressed.
inline juce::StringArray slotModeLabels()
{
    return { "Hold (while pressed)", "Toggle (latched)" };
}

} // namespace dm

// -----------------------------------------------------------------------------
class DiscordMemoryProcessor final : public juce::AudioProcessor
{
public:
    DiscordMemoryProcessor();
    ~DiscordMemoryProcessor() override = default;

    // --- AudioProcessor -----------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                  { return true; }

    const juce::String getName() const override      { return JucePlugin_Name; }
    bool acceptsMidi() const override                { return true; }
    bool producesMidi() const override               { return true; }
    bool isMidiEffect() const override               { return true; }
    double getTailLengthSeconds() const override     { return 0.0; }

    int getNumPrograms() override                    { return 1; }
    int getCurrentProgram() override                 { return 0; }
    void setCurrentProgram (int) override            {}
    const juce::String getProgramName (int) override { return JucePlugin_Name; }
    void changeProgramName (int, const juce::String&) override {}

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Shared with the editor ---------------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    dm::SlotBank slots;

    // Input from the on-screen keyboard.
    void uiNoteOn   (int note, float velocity);
    void uiNoteOff  (int note);
    void uiAllNotesOff();

    bool isEditMode() const noexcept   { return editOn; }
    bool isPolyphonic() const noexcept { return polyOn; }
    bool isToggleMode() const noexcept { return slotMode == 1; }

    // Display state written by the audio thread.
    struct ViewMasks
    {
        uint32_t held[2]   {};   // F-keys currently held
        uint32_t output[2] {};   // notes being emitted right now
        uint32_t record[2] {};   // notes in the pending recording
    };
    std::atomic<uint64_t> viewHeld[2]   {};
    std::atomic<uint64_t> viewOutput[2] {};
    std::atomic<uint64_t> viewRecord[2] {};
    std::atomic<int>      viewActiveSlot { -1 };

    /** A row was clicked in the slot list: make that slot active the way a
        latched F-key does. The audio thread applies it on the next block, so
        the slot bank is never touched from the message thread. */
    void activateSlotFromList (int note) noexcept { pendingSlot.store (note); }
    std::atomic<int> pendingSlot { -1 };
    int uiHeldSlot = -1;                 // slot the list is holding, audio thread only
    std::atomic<int>      viewRecordSlot { -1 };

private:
    struct Voice
    {
        bool active = false;
        int  channel = 0;
        int  note = 0;
        int  slot = -1;          // F-key that produced it, -1 when played as is
        int  velocity = 100;
        int  outCount = 0;
        uint64_t age = 0;        // allocation order, for stealing the oldest
        std::array<int, dm::kMaxOutPerVoice> outNote {};
    };

    struct RecBuffer
    {
        int count = 0;
        std::array<int, dm::kMaxChordNotes> note {};
        std::array<int, dm::kMaxChordNotes> vel {};
        void clear() noexcept        { count = 0; }
        bool isEmpty() const noexcept { return count == 0; }
    };

    void handleNoteOn  (const juce::MidiMessage&, int pos, juce::MidiBuffer& out);
    void handleNoteOff (const juce::MidiMessage&, int pos, juce::MidiBuffer& out);

    void pressKey   (int note);
    void releaseKey (int note, juce::MidiBuffer& out, int pos);
    void commitRecording (int slotNote);
    void addToRecording (int note, int velocity);
    void applyReleaseMode (int releasedSlot, int mode, juce::MidiBuffer& out, int pos);

    int  findVoice (int channel, int note) const noexcept;
    int  allocVoice (juce::MidiBuffer& out, int pos);
    void releaseVoice (int index, juce::MidiBuffer& out, int pos);
    void releaseAll (juce::MidiBuffer& out, int pos);
    void publishMasks();

    bool isHeld (int note) const noexcept;
    void unholdKey (int note) noexcept;
    void refreshSlot();

    std::atomic<float>* pEditMode    = nullptr;
    std::atomic<float>* pPolyphonic  = nullptr;
    std::atomic<float>* pReleaseMode = nullptr;
    std::atomic<float>* pSlotMode    = nullptr;
    std::atomic<float>* pBypass      = nullptr;

    bool editOn = false, polyOn = true, bypassOn = false;
    bool editPrev = false, bypassPrev = false;
    int  releaseMode = 0;
    int  slotMode = 0;
    bool latchedChordWasValid = false;

    std::array<Voice, dm::kMaxVoices> voices {};
    uint64_t voiceClock = 0;             // allocation counter, orders the voices
    std::array<int, dm::kMaxStack> held {};
    int stackSize = 0;

    int       slotOfActive = -1;
    dm::Chord activeChord;
    bool      activeChordValid = false;

    int       recordSlot = -1;
    RecBuffer recBuffer;

    std::atomic<bool>          resetRequested { false };
    juce::MidiMessageCollector uiCollector;
    juce::MidiBuffer           uiBuffer;

    bool   wasPlaying = false;
    double lastPpq = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DiscordMemoryProcessor)
};
