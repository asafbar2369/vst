// The user's 40 programs on disk: several instances recording at once, interrupted and failing saves.
// Part of plugin_tests.cpp. Needs P5_DATA_DIR, like library_tests.h. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../plugin/ProgramFile.h"

// A program that shows by itself whether it is whole, and which mark belongs to it.
static void stamp (ProgramFile::Bank& b, int slot, int who, int count)
{
    auto* d = b.data.data() + slot * 24;
    for (int i = 0; i < 23; ++i) d[i] = uint8_t (who * 31 + count * (i + 1));
    d[0] = uint8_t (who); d[1] = uint8_t (count & 255); d[2] = uint8_t (count >> 8);
    int s = 7; for (int i = 0; i < 23; ++i) s = s * 5 + d[i]; d[23] = uint8_t (s);
    b.heard = (b.heard & ~(uint64_t (1) << slot)) | uint64_t (count & 1) << slot;
}
static int countIn (const ProgramFile::Bank& b, int slot, int who) // -1: not what one save wrote
{
    const auto* d = b.data.data() + slot * 24; const int count = d[1] | d[2] << 8;
    ProgramFile::Bank x = b; stamp (x, slot, who, count);
    return d[0] == who && std::equal (d, d + 24, x.data.data() + slot * 24) && x.heard == b.heard ? count : -1;
}
constexpr int kRecorders = 6;
static void recorder (int who, int count, int from)
{
    // Like an instance that was opened before all the others saved: its other slots are out of date.
    ProgramFile::Bank mine, start; mine.data.fill (0xee); start.data.fill (0xee);
    for (int i = from + 1; i <= from + count; ++i)
    {
        const int slot = who + kRecorders * (i % 6); stamp (mine, slot, who, i);
        if (ProgramFile::merge (mine, uint64_t (1) << slot, start, 20000).isNotEmpty()) std::exit (3);
    }
}

static void programTests()
{
    section ("Programs: several instances recording at once");
    const auto dir = scratch().getParentDirectory(); const auto file = [&] (const char* n) { return dir.getChildFile (n); };
    const auto clear = [&] { for (const auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false, "Programs*")) f.deleteRecursively(); };
    const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    clear();
    {
        const int each = 120; juce::OwnedArray<juce::ChildProcess> all;
        for (int i = 0; i < kRecorders; ++i) all.add (new juce::ChildProcess())->start (juce::StringArray { self, "recorder", juce::String (i), juce::String (each), "0" });
        int reads = 0, bad = 0, lost = 0; std::array<int, 36> seen {}; bool running = true;
        while (running)
        {
            running = false; for (auto* c : all) running = running || c->isRunning();
            ProgramFile::Bank b; if (ProgramFile::read (b) != ProgramFile::good) continue;
            ++reads;
            for (int s = 0; s < 36; ++s) if (b.data[size_t (s * 24 + 5)] != 0xee || b.data[size_t (s * 24)] != 0xee) { const int n = countIn (b, s, s % kRecorders); bad += n < 0; lost += n < seen[size_t (s)]; seen[size_t (s)] = n; }
        }
        int failures = 0; for (auto* c : all) failures += c->getExitCode() != 0;
        ProgramFile::Bank b; const bool there = ProgramFile::read (b) == ProgramFile::good; int right = 0;
        for (int s = 0; s < 36; ++s) { const int k = s / kRecorders, last = each - ((each - k) % 6 + 6) % 6; right += countIn (b, s, s % kRecorders) == last; }
        check (failures == 0 && there && right == 36, "%d processes stored 120 programs each in slots of their own: the last of every one is there, %d of 36", kRecorders, right);
        check (bad == 0 && lost == 0 && reads > 20, "read %d times meanwhile: %d programs not whole or with another one's tuning mark, %d gone back to an older one", reads, bad, lost);
        check (! file ("Programs.save").exists() && file ("Programs.bin").getSize() == 1024 && dir.findChildFiles (juce::File::findFiles, false, "*.part").isEmpty(), "afterwards Programs.bin and Programs.tuning are complete and nothing else is left");

        int broken = 0, back = 0; std::array<int, kRecorders> from; from.fill (each);
        for (int round = 0; round < 12; ++round)
        {
            juce::OwnedArray<juce::ChildProcess> w; for (int i = 0; i < kRecorders; ++i) w.add (new juce::ChildProcess())->start (juce::StringArray { self, "recorder", juce::String (i), "6000", juce::String (from[size_t (i)]) });
            juce::Thread::sleep (80 + round * 17); for (auto* c : w) c->kill(); for (auto* c : w) c->waitForProcessToFinish (3000);
            ProgramFile::Bank now; if (ProgramFile::read (now) != ProgramFile::good) { ++broken; continue; }
            for (int i = 0; i < kRecorders; ++i) { int top = 0; for (int k = 0; k < 6; ++k) { const int n = countIn (now, i + kRecorders * k, i); broken += n < 0; top = std::max (top, n); } back += top < from[size_t (i)]; from[size_t (i)] = top; }
        }
        check (broken == 0 && back == 0, "72 processes killed while they recorded: every program is whole and has its own tuning mark, none went back (%d saves)", std::accumulate (from.begin(), from.end(), 0));
    }

    section ("Programs: interrupted and failing saves");
    for (const auto& f : dir.findChildFiles (juce::File::findFiles, false, "Programs*.part")) f.deleteFile();
    clear();
    ProgramFile::Bank a, start, b; start.data.fill (3); a = start; stamp (a, 4, 1, 1);
    check (ProgramFile::merge (a, 1 << 4, start, 1000).isEmpty() && ProgramFile::read (b) == ProgramFile::good && countIn (b, 4, 1) == 1 && b.data[0] == 3, "the first save starts from the factory programs");
    const auto old = file ("Programs.bin").loadFileAsString(); juce::MemoryBlock bin, tuning; file ("Programs.bin").loadFileAsData (bin); file ("Programs.tuning").loadFileAsData (tuning);
    // Programs.bin can't be replaced: a folder stands in its way. The save is in Programs.save.
    file ("Programs.bin").deleteFile(); file ("Programs.bin").getChildFile ("x").create(); a = b; stamp (a, 9, 2, 1);
    const auto said = ProgramFile::merge (a, 1 << 9, b, 1000); ProgramFile::Bank c; const auto st = ProgramFile::read (c);
    check (said.isEmpty() && st == ProgramFile::good && file ("Programs.save").existsAsFile() && countIn (c, 9, 2) == 1, "ended after the first step: the save counts, and every reader sees it");
    file ("Programs.bin").deleteRecursively(); file ("Programs.bin").replaceWithData (bin.getData(), bin.getSize()); file ("Programs.tuning").replaceWithData (tuning.getData(), tuning.getSize());
    c = {}; ProgramFile::read (c);
    check (countIn (c, 9, 2) == 1 && countIn (c, 4, 1) == 1 && ! file ("Programs.save").exists(), "the next instance finishes it");
    juce::MemoryBlock whole; file ("Programs.bin").loadFileAsData (whole);
    file ("Programs.save").replaceWithText ("P5SAVE01 cut off"); b = {};
    check (ProgramFile::read (b) == ProgramFile::good && b.data == c.data && b.heard == c.heard && ! file ("Programs.save").exists(), "an incomplete Programs.save is ignored and removed");
    file ("Programs.save").getChildFile ("x").create(); stamp (a = c, 9, 2, 7);
    const auto no = ProgramFile::merge (a, 1 << 9, start, 1000); juce::MemoryBlock after; file ("Programs.bin").loadFileAsData (after);
    check (no.isNotEmpty() && after == whole, "when nothing can be written the save says so, and the stored programs are untouched"); file ("Programs.save").deleteRecursively();
    file ("Programs.bin").replaceWithText ("damaged"); stamp (a, 2, 3, 2);
    check (ProgramFile::merge (a, 1 << 2, start, 1000).isEmpty() && file ("Programs kept.bin").loadFileAsString() == "damaged" && ProgramFile::read (b) == ProgramFile::good && countIn (b, 2, 3) == 2, "a damaged Programs.bin is kept aside, never written over");
    clear();

    section ("RECORD in several instances");
    {
        Host probe; probe.run (0.3);
        if (! probe.p.running()) { std::printf ("  NOT RUN: no ROM files\n"); return; }
    }
    clear();
    const auto record = [] (Host& h, int source, int slot, float cutoff)
    {
        h.p.requestProgram (source); h.run (0.6); h.p.control (12)->setValueNotifyingHost (cutoff); h.run (0.3);
        const auto press = [&] (const juce::String& id) { h.p.params.getParameter (id)->setValueNotifyingHost (1); h.run (0.1); h.p.params.getParameter (id)->setValueNotifyingHost (0); h.run (0.1); };
        press ("swRecord"); press ("swPs" + juce::String (slot % 8 + 1)); h.run (0.1); // the bank stays the source's
        return h.p.slotData (slot);
    };
    const auto tick = [] (int ms = 400) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    juce::MemoryBlock project;
    { Host h; h.run (0.3); h.p.getStateInformation (project); }      // a project from before anything was recorded
    std::array<p5::Board::Program, 40> want; { Host h; for (int i = 0; i < 40; ++i) want[size_t (i)] = h.p.slotData (i); }
    const auto stored = [&] (const char* what) { Host h; int same = 0; for (int i = 0; i < 40; ++i) same += h.p.slotData (i) == want[size_t (i)]; check (same == 40, "%s: a new instance finds %d of 40 programs as they should be", what, same); };
    {
        Host x, y, z; x.run (0.3); y.run (0.3); z.run (0.3);          // all three opened before the first RECORD
        want[1] = record (x, 0, 1, 0.31f); want[12] = record (y, 8, 12, 0.62f); want[38] = record (z, 32, 38, 0.47f); tick();
        const auto other = want[1]; stored ("three instances recorded different slots at the same moment");
        want[2] = record (x, 0, 2, 0.11f); tick(); want[13] = record (y, 8, 13, 0.91f); tick();
        check (other == want[1] && y.p.slotData (1) != want[1], "an open instance keeps the memory it has, like a second instrument");
        stored ("and again one after the other");
        // Two edits of the same slot: the later one counts.
        record (x, 0, 3, 0.2f); tick(); want[3] = record (y, 0, 3, 0.7f); tick(); stored ("the same slot recorded in two instances, the later one counts");
    }
    {
        Host old1; old1.run (0.3); old1.p.setStateInformation (project.getData(), int (project.getSize())); old1.run (0.3); // brings the factory programs back into this instance only
        tick(); stored ("a project with older programs was opened");
        want[21] = record (old1, 16, 21, 0.55f); tick(); stored ("then RECORD in that project");
        want[22] = record (old1, 16, 22, 0.35f); old1.p.setStateInformation (project.getData(), int (project.getSize())); tick(); stored ("RECORD, and another project loaded in the same moment");
    }
    {
        Host h; h.run (0.3); file ("Programs.save").getChildFile ("x").create();
        want[30] = record (h, 24, 30, 0.44f); tick (1600); check (h.p.saveProblem().isNotEmpty(), "the disk refuses: the window can say why (%s)", h.p.saveProblem().substring (0, 11).toRawUTF8());
        file ("Programs.save").deleteRecursively(); tick (4500); check (h.p.saveProblem().isEmpty(), "when it works again the program is saved by itself");
        stored ("afterwards");
        h.p.restoreFactory (12); tick(); { Host f; const auto was = want[12]; want[12] = f.p.slotData (12); check (want[12] != was, "restoring one factory program changes that one"); } stored ("and no other");
    }
    clear();
}
