#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace dm;

// =============================================================================
//  Chord memory MIDI core.
//  Audio passes through untouched; only the MIDI stream is rewritten.
// =============================================================================

static void addBool (juce::AudioProcessorValueTreeState::ParameterLayout& l,
                     const juce::String& id, const juce::String& name, bool def)
{
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
}

juce::AudioProcessorValueTreeState::ParameterLayout DiscordMemoryProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    addBool (l, ids::editMode,   "Edit Mode", false);
    addBool (l, ids::polyphonic, "Polyphonic Input", true);
    l.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ids::releaseMode, 1 },
        "On Slot Release", releaseModeLabels(), 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ids::slotMode, 1 },
        "Slot Mode", slotModeLabels(), 0));
    addBool (l, ids::bypass, "Bypass", false);
    return l;
}

DiscordMemoryProcessor::DiscordMemoryProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    pEditMode    = apvts.getRawParameterValue (ids::editMode);
    pPolyphonic  = apvts.getRawParameterValue (ids::polyphonic);
    pReleaseMode = apvts.getRawParameterValue (ids::releaseMode);
    pSlotMode    = apvts.getRawParameterValue (ids::slotMode);
    pBypass      = apvts.getRawParameterValue (ids::bypass);
}

bool DiscordMemoryProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == in || in.isDisabled();
}

void DiscordMemoryProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    uiCollector.reset (sampleRate > 0.0 ? sampleRate : 44100.0);
    uiCollector.ensureStorageAllocated (8192);
    resetRequested.store (true);
}

// -----------------------------------------------------------------------------
//  On-screen keyboard
// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::uiNoteOn (int note, float velocity)
{
    if (note < 0 || note > 127) return;
    const int vel = juce::jlimit (1, 127, juce::roundToInt (velocity * 127.0f));
    uiCollector.addMessageToQueue (juce::MidiMessage::noteOn (1, note, (juce::uint8) vel));
}

void DiscordMemoryProcessor::uiNoteOff (int note)
{
    if (note < 0 || note > 127) return;
    uiCollector.addMessageToQueue (juce::MidiMessage::noteOff (1, note));
}

void DiscordMemoryProcessor::uiAllNotesOff()
{
    for (int n = 0; n < 128; ++n)
        uiCollector.addMessageToQueue (juce::MidiMessage::noteOff (1, n));
}

// -----------------------------------------------------------------------------
//  Voices
// -----------------------------------------------------------------------------
int DiscordMemoryProcessor::findVoice (int channel, int note) const noexcept
{
    for (int i = 0; i < kMaxVoices; ++i)
        if (voices[(size_t) i].active
            && voices[(size_t) i].channel == channel
            && voices[(size_t) i].note == note)
            return i;
    return -1;
}

int DiscordMemoryProcessor::allocVoice (juce::MidiBuffer& out, int pos)
{
    for (int i = 0; i < kMaxVoices; ++i)
        if (! voices[(size_t) i].active)
        {
            voices[(size_t) i].age = ++voiceClock;
            return i;
        }

    // All voices are busy. Take the slot of the oldest allocation and send
    // note-offs for what it was still sounding, otherwise its notes hang in
    // the host and outNote stops matching what the instrument is playing.
    int oldest = 0;
    for (int i = 1; i < kMaxVoices; ++i)
        if (voices[(size_t) i].age < voices[(size_t) oldest].age)
            oldest = i;

    releaseVoice (oldest, out, pos);
    voices[(size_t) oldest].age = ++voiceClock;
    return oldest;
}

void DiscordMemoryProcessor::releaseVoice (int index, juce::MidiBuffer& out, int pos)
{
    if (index < 0 || index >= kMaxVoices) return;
    auto& v = voices[(size_t) index];
    if (! v.active) return;

    for (int k = 0; k < v.outCount; ++k)
        out.addEvent (juce::MidiMessage::noteOff (v.channel, v.outNote[(size_t) k]), pos);

    v.active = false;
    v.outCount = 0;
}

void DiscordMemoryProcessor::releaseAll (juce::MidiBuffer& out, int pos)
{
    for (int i = 0; i < kMaxVoices; ++i)
        releaseVoice (i, out, pos);

    stackSize = 0;
    slotOfActive = -1;
    activeChordValid = false;
    activeChord.clear();
    latchedChordWasValid = false;
    recBuffer.clear();
    recordSlot = -1;
}

// -----------------------------------------------------------------------------
//  Held F-keys
// -----------------------------------------------------------------------------
bool DiscordMemoryProcessor::isHeld (int note) const noexcept
{
    for (int i = 0; i < stackSize; ++i)
        if (held[(size_t) i] == note) return true;
    return false;
}

void DiscordMemoryProcessor::unholdKey (int note) noexcept
{
    int w = 0;
    for (int r = 0; r < stackSize; ++r)
        if (held[(size_t) r] != note)
            held[(size_t) w++] = held[(size_t) r];
    stackSize = w;
}

void DiscordMemoryProcessor::refreshSlot()
{
    if (slotMode != 1 || editOn)
    {
        const int top = stackSize > 0 ? held[(size_t) (stackSize - 1)] : -1;

        if (top != slotOfActive)
        {
            slotOfActive = top;
            activeChordValid = false;
            activeChord.clear();
        }
    }

    if (slotOfActive < 0) return;

    const auto c = slots.getChord (slotOfActive);
    if (c.count > 0)
    {
        activeChord = c;
        activeChordValid = true;
    }
}

// -----------------------------------------------------------------------------
//  Recording
// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::addToRecording (int note, int velocity)
{
    if (recBuffer.count >= kMaxChordNotes) return;
    for (int i = 0; i < recBuffer.count; ++i)
        if (recBuffer.note[(size_t) i] == note) return;
    recBuffer.note[(size_t) recBuffer.count] = note;
    recBuffer.vel[(size_t) recBuffer.count] = velocity;
    ++recBuffer.count;
}

void DiscordMemoryProcessor::commitRecording (int slotNote)
{
    if (slotNote < 0 || slotNote > 127 || recBuffer.isEmpty()) return;

    std::array<int, kMaxChordNotes> n = recBuffer.note;
    std::array<int, kMaxChordNotes> v = recBuffer.vel;

    // Sort by pitch: the lowest recorded note becomes interval 0.
    for (int i = 1; i < recBuffer.count; ++i)
        for (int j = i; j > 0 && n[(size_t) j - 1] > n[(size_t) j]; --j)
        {
            std::swap (n[(size_t) j - 1], n[(size_t) j]);
            std::swap (v[(size_t) j - 1], v[(size_t) j]);
        }

    Chord c;
    const int rootNote = n[0];
    const int rootVel  = juce::jmax (1, v[0]);
    int lastPitch = -1000;

    for (int i = 0; i < recBuffer.count && c.count < kMaxChordNotes; ++i)
    {
        if (n[(size_t) i] == lastPitch) continue;
        const int iv = n[(size_t) i] - rootNote;
        if (iv < 0 || iv > 127) continue;
        lastPitch = n[(size_t) i];
        c.interval[(size_t) c.count] = (int8_t) iv;
        c.velocity[(size_t) c.count] = juce::jlimit (0.2f, 1.0f,
                                                     (float) v[(size_t) i] / (float) rootVel);
        ++c.count;
    }

    if (c.count == 0) return;

    slots.setChord (slotNote, c);
    activeChord = c;
    activeChordValid = true;
    recBuffer.clear();
    recordSlot = -1;
}

// -----------------------------------------------------------------------------
//  Key press / release
// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::pressKey (int note)
{
    // A new key becomes the active one; whatever the previous key recorded is
    // committed first so two recordings never mix in one slot.
    if (editOn && recBuffer.count > 0 && recordSlot >= 0 && recordSlot != note)
        commitRecording (recordSlot);

    unholdKey (note);
    if (stackSize < kMaxStack)
        held[(size_t) stackSize++] = note;

    slotOfActive = note;
    activeChordValid = false;
    activeChord.clear();
    refreshSlot();
    // In toggle mode the key press sticks: the slot stays selected after the
    // key is released, until another F-key is pressed.
    if (slotMode == 1 && ! editOn)
        latchedChordWasValid = activeChordValid;

    recBuffer.clear();
    recordSlot = editOn ? note : -1;
}

void DiscordMemoryProcessor::releaseKey (int note, juce::MidiBuffer& out, int pos)
{
    if (! isHeld (note)) return;

    const bool wasActive = (note == slotOfActive);
    unholdKey (note);

    if (! wasActive)
    {
        publishMasks();
        return;
    }

    if (editOn && recordSlot == note)
    {
        if (recBuffer.count > 0)
            commitRecording (note);
        else
            recBuffer.clear();
        recordSlot = -1;
    }

    if (slotMode == 1 && ! editOn)
    {
        // The latched slot survives the release; the held stack is bookkeeping
        // only. An empty latched slot keeps the keyboard on plain notes.
        activeChordValid = latchedChordWasValid;
    }
    else if (stackSize > 0)
    {
        const int next = held[(size_t) (stackSize - 1)];
        slotOfActive = next;
        activeChordValid = false;
        activeChord.clear();
        refreshSlot();
    }
    else
    {
        slotOfActive = -1;
        activeChordValid = false;
        activeChord.clear();
    }

    if (slotMode == 1 && ! editOn)
    {
        // Toggle: the press latched this slot and the release keeps it selected.
        // Held notes of this slot follow the release-mode setting, as before;
        // the latch itself is restored afterwards so new notes keep the chord.
        if (releaseMode != 0)
        {
            const dm::Chord savedChord = activeChord;
            const bool savedValid = activeChordValid;
            activeChordValid = latchedChordWasValid;
            applyReleaseMode (note, releaseMode, out, pos);
            activeChord = savedChord;
            activeChordValid = savedValid;
        }
        return;
    }

    if (releaseMode != 0)
        applyReleaseMode (note, releaseMode, out, pos);
}

void DiscordMemoryProcessor::applyReleaseMode (int releasedSlot, int mode, juce::MidiBuffer& out, int pos)
{
    for (auto& v : voices)
    {
        // Only voices that belong to the slot being released change behaviour.
        if (! v.active || v.slot != releasedSlot) continue;

        if (mode == 1)
        {
            // Hold the chord: nothing to do, the sounding notes keep playing.
            continue;
        }
        else if (mode == 2)
        {
            // Fallback: drop the chord voices above the played note, keep the
            // one on the played pitch so there is no repeated attack.
            int keep = -1;
            for (int k = 0; k < v.outCount; ++k)
                if (v.outNote[(size_t) k] == v.note) { keep = k; break; }

            if (keep >= 0)
            {
                const int keepNote = v.outNote[(size_t) keep];
                for (int k = 0; k < v.outCount; ++k)
                    if (v.outNote[(size_t) k] != keepNote)
                        out.addEvent (juce::MidiMessage::noteOff (v.channel, v.outNote[(size_t) k]), pos);
                v.outNote[0] = keepNote;
                v.outCount = 1;
            }
            else
            {
                for (int k = 0; k < v.outCount; ++k)
                    out.addEvent (juce::MidiMessage::noteOff (v.channel, v.outNote[(size_t) k]), pos);
                out.addEvent (juce::MidiMessage::noteOn (v.channel, v.note,
                                                         (juce::uint8) juce::jlimit (1, 127, v.velocity)),
                              pos);
                v.outNote[0] = v.note;
                v.outCount = 1;
            }
        }
        else
        {
            // Latch: keep everything until the note itself is released.
            continue;
        }
    }
}

// -----------------------------------------------------------------------------
//  Note handling
// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::handleNoteOn (const juce::MidiMessage& msg, int pos, juce::MidiBuffer& out)
{
    const int note = msg.getNoteNumber();
    const int ch   = msg.getChannel();
    const int vel  = juce::jmax (1, (int) msg.getVelocity());

    if (slots.isFunctional (note))
    {
        pressKey (note);
        return;                       // F-keys are never passed through
    }

    if (! polyOn)
    {
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[(size_t) i].active)
                releaseVoice (i, out, pos);
    }

    refreshSlot();

    const bool recording = editOn && recordSlot >= 0 && recordSlot == slotOfActive;
    if (recording)
        addToRecording (note, vel);

    const int vi = allocVoice (out, pos);
    if (vi < 0) return;

    auto& v = voices[(size_t) vi];
    v.active = true;
    v.channel = ch;
    v.note = note;
    v.slot = recording ? -1 : slotOfActive;
    v.velocity = vel;
    v.outCount = 0;

    if (! activeChordValid)
    {
        out.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel), pos);
        v.outNote[0] = note;
        v.outCount = 1;
        return;
    }

    // Chord root sits on the played note, so interval 0 lands exactly on it.
    for (int k = 0; k < activeChord.count && v.outCount < kMaxOutPerVoice; ++k)
    {
        const int target = juce::jlimit (0, 127, note + (int) activeChord.interval[(size_t) k]);
        bool dup = false;
        for (int j = 0; j < v.outCount; ++j)
            if (v.outNote[(size_t) j] == target) { dup = true; break; }
        if (dup) continue;

        const int outVel = juce::jlimit (1, 127, juce::roundToInt ((float) vel * activeChord.velocity[(size_t) k]));
        out.addEvent (juce::MidiMessage::noteOn (ch, target, (juce::uint8) outVel), pos);
        v.outNote[(size_t) v.outCount++] = target;
    }

    if (v.outCount == 0) v.active = false;
}

void DiscordMemoryProcessor::handleNoteOff (const juce::MidiMessage& msg, int pos, juce::MidiBuffer& out)
{
    const int note = msg.getNoteNumber();
    const int ch   = msg.getChannel();

    if (slots.isFunctional (note))
    {
        releaseKey (note, out, pos);
        return;
    }

    const int vi = findVoice (ch, note);
    if (vi >= 0)
        releaseVoice (vi, out, pos);
}

// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::publishMasks()
{
    uint64_t hld[2] {}, outp[2] {}, rec[2] {};

    auto set = [] (uint64_t* m, int n)
    {
        if (n < 0 || n > 127) return;
        m[(size_t) (n >> 6)] |= (uint64_t) 1 << (n & 63);
    };

    for (int i = 0; i < stackSize; ++i) set (hld, held[(size_t) i]);
    for (const auto& v : voices)
        if (v.active)
            for (int k = 0; k < v.outCount; ++k)
                set (outp, v.outNote[(size_t) k]);
    for (int i = 0; i < recBuffer.count; ++i) set (rec, recBuffer.note[(size_t) i]);

    viewHeld[0].store (hld[0]);
    viewHeld[1].store (hld[1]);
    viewOutput[0].store (outp[0]);
    viewOutput[1].store (outp[1]);
    viewRecord[0].store (rec[0]);
    viewRecord[1].store (rec[1]);
    viewActiveSlot.store (slotOfActive);
    viewRecordSlot.store (recordSlot);
}

// -----------------------------------------------------------------------------
//  processBlock
// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // MIDI-only effect: audio is untouched, clear nothing.
    const int numSamples = juce::jmax (1, buffer.getNumSamples());

    const bool wantEdit    = *pEditMode > 0.5f;
    const bool wantPoly    = *pPolyphonic > 0.5f;
    const bool wantBypass  = *pBypass > 0.5f;
    const int  wantRelease = juce::jlimit (0, 2, (int) pReleaseMode->load());
    const int  wantSlot    = juce::jlimit (0, 1, (int) pSlotMode->load());

    juce::MidiBuffer out;

    if (resetRequested.exchange (false))
        releaseAll (out, 0);

    // A click in the slot list is a deliberate latch: the row's chord becomes
    // the active one and stays until another row or F-key is chosen, whatever
    // Slot Selection says. Applied here, so the bank is read on this thread.
    if (const int requested = pendingSlot.exchange (-1); requested >= 0)
    {
        // Release what the previous click was holding, so two choices never
        // sound at once.
        if (uiHeldSlot >= 0 && uiHeldSlot != requested)
        {
            const auto prev = slots.getChord (uiHeldSlot);
            for (int k = 0; k < prev.count; ++k)
                out.addEvent (juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, uiHeldSlot
                                                       + prev.interval[(size_t) k])), 0);
        }

        slotOfActive = requested;
        activeChordValid = false;
        activeChord.clear();

        const auto c = slots.getChord (requested);
        if (c.count > 0)
        {
            activeChord = c;
            activeChordValid = true;

            // The chord is emitted here, not by a synthetic note: the list is
            // the source of the sound for this choice, the way the key press
            // is for a played key.
            for (int k = 0; k < c.count; ++k)
                out.addEvent (juce::MidiMessage::noteOn (
                                  1,
                                  juce::jlimit (0, 127, requested + c.interval[(size_t) k]),
                                  (juce::uint8) juce::jlimit (1, 127,
                                      juce::roundToInt (c.velocity[(size_t) k] * 127.0f))),
                              0);
        }

        uiHeldSlot = requested;
        latchedChordWasValid = activeChordValid;
        viewActiveSlot.store (requested);
        publishMasks();
    }

    if (wantEdit != editPrev)
    {
        if (! wantEdit)
        {
            recBuffer.clear();
            recordSlot = -1;
            // Returning from edit mode re-reads the latched slot.
            if (slotMode == 1 && slotOfActive >= 0)
            {
                activeChordValid = false;
                activeChord.clear();
                refreshSlot();
                latchedChordWasValid = activeChordValid;
            }
        }
        editPrev = wantEdit;
    }

    if (wantBypass != bypassPrev)
    {
        releaseAll (out, 0);
        bypassPrev = wantBypass;
    }

    editOn = wantEdit;
    polyOn = wantPoly;
    bypassOn = wantBypass;
    releaseMode = wantRelease;
    slotMode = wantSlot;

    // Editor keyboard input arrives at block start.
    uiBuffer.clear();
    uiCollector.removeNextBlockOfMessages (uiBuffer, numSamples);

    juce::MidiBuffer merged;
    merged.addEvents (midi, 0, -1, 0);
    merged.addEvents (uiBuffer, 0, -1, 0);
    midi.clear();

    for (const auto meta : merged)
    {
        const auto msg = meta.getMessage();
        const int pos = juce::jlimit (0, numSamples - 1, meta.samplePosition);

        if (bypassOn)
        {
            // Pass everything through; the internal state stays idle.
            out.addEvent (msg, pos);
            continue;
        }

        if (msg.isNoteOn())
            handleNoteOn (msg, pos, out);
        else if (msg.isNoteOff())
            handleNoteOff (msg, pos, out);
        else
            out.addEvent (msg, pos);
    }

    // Transport jumps (stop, loop wrap) are a classic source of stuck notes.
    if (! bypassOn)
    {
        if (auto* ph = getPlayHead())
        {
            if (const auto info = ph->getPosition())
            {
                const bool playing = info->getIsPlaying();
                if (const auto ppq = info->getPpqPosition())
                {
                    if (wasPlaying && playing && *ppq < lastPpq - 1.0e-6)
                        releaseAll (out, 0);
                    lastPpq = *ppq;
                }
                if (wasPlaying && ! playing)
                    releaseAll (out, 0);
                wasPlaying = playing;
            }
        }
    }

    publishMasks();
    midi.swapWith (out);
}

// -----------------------------------------------------------------------------
//  State: parameters plus the slot bank in one XML block.
// -----------------------------------------------------------------------------
void DiscordMemoryProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("DISCORDMEMORY");
    root.setProperty ("version", 1, nullptr);

    // EDIT MODE is a state of the hand, not of the sound: it must not come
    // back after a reload, so the saved tree always carries it as off.
    auto params = apvts.copyState();
    for (int i = 0; i < params.getNumChildren(); ++i)
    {
        auto child = params.getChild (i);
        if (child.hasType ("PARAM") && child.getProperty ("id").toString() == ids::editMode)
            child.setProperty ("value", 0.0, nullptr);
    }
    root.addChild (params, -1, nullptr);

    const auto snap = slots.takeSnapshot();

    juce::StringArray functional, chords;
    for (int n = 0; n < 128; ++n)
    {
        if (snap.functional[(size_t) n])
            functional.add (juce::String (n));

        const auto& c = snap.chords[(size_t) n];
        if (c.isEmpty()) continue;

        juce::String s (n);
        for (int k = 0; k < c.count; ++k)
            s << "," << (int) c.interval[(size_t) k] << ","
              << juce::String (c.velocity[(size_t) k], 3);
        chords.add (s);
    }

    root.setProperty ("functional", functional.joinIntoString (";"), nullptr);
    root.setProperty ("chords",     chords.joinIntoString (";"), nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void DiscordMemoryProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName ("DISCORDMEMORY")) return;

    const auto root = juce::ValueTree::fromXml (*xml);
    if (! root.isValid()) return;

    SlotBank::Snapshot snap;
    {
        for (const auto& tok : juce::StringArray::fromTokens (
                                    root.getProperty ("functional").toString(), ";", {}))
        {
            const int n = tok.getIntValue();
            if (n >= 0 && n < 128)
                snap.functional[(size_t) n] = true;
        }

        for (const auto& line : juce::StringArray::fromTokens (
                                    root.getProperty ("chords").toString(), ";", {}))
        {
            const auto tok = juce::StringArray::fromTokens (line, ",", {});
            if (tok.isEmpty()) continue;
            const int n = tok[0].getIntValue();
            if (n < 0 || n >= 128) continue;

            dm::Chord c;
            for (int i = 1; i + 1 < tok.size() && c.count < kMaxChordNotes; i += 2)
            {
                c.interval[(size_t) c.count] = (int8_t) juce::jlimit (-128, 127, tok[i].getIntValue());
                c.velocity[(size_t) c.count] = juce::jlimit (0.0f, 2.0f, tok[i + 1].getFloatValue());
                ++c.count;
            }
            if (c.count > 0)
                snap.chords[(size_t) n] = c;
        }
    }

    if (const auto params = root.getChildWithName (apvts.state.getType()); params.isValid())
    {
        apvts.replaceState (params);

        // Whatever the file says: a session that opens in EDIT MODE would
        // record while the player expects to play.
        if (auto* p = apvts.getParameter (ids::editMode))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (0.0f);
            p->endChangeGesture();
        }
    }

    slots.replaceAll (snap);
    activeChordValid = false;
    activeChord.clear();
    latchedChordWasValid = false;
    slotOfActive = -1;
    recBuffer.clear();
    recordSlot = -1;
    resetRequested.store (true);
}

juce::AudioProcessorEditor* DiscordMemoryProcessor::createEditor()
{
    return new DiscordMemoryEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DiscordMemoryProcessor();
}
