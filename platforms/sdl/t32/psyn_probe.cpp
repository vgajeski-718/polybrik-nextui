// Loads every .psyn synth plugin the way the app does, plays a note on its Init patch and on each factory patch,
// and fails when a plugin is missing, silent or unstable. Runs under qemu-arm in CI and on the device over SSH.
//   psyn_probe <folder with *.psyn, Patches/ and Samples/> [expected engine ...]
#include "PolySynth/Instrument.h"
#include "PolySynth/MidiSource.h"
#include "PolySynth/Patch.h"
#include "PolySynth/PatchStore.h"
#include "PolySynth/SampleStore.h"
#include "PolySynth/Synth.h"
#include "StdFileSystem.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace polysynth;

// Platform hooks of the library (synth/config, PolyUtil)
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}
void _debuglog(char* m) { fprintf(stderr, "%s\n", m); }
void _debuglog(const char* format, ...) { fprintf(stderr, "%s\n", format); }

struct Keys : MidiSource
{
    Keys() : MidiSource(Type::kInternalKeyboard) {}
    void subscribeMidiEvents(int, std::weak_ptr<MidiEventCallback> cb) override { callbacks.push_back(cb); }
    void note(uint8_t n, bool on)
    {
        MidiEvent e{};
        e.type = on ? MidiEvent::Type::kNoteOn : MidiEvent::Type::kNoteOff;
        e.channel = 0;
        e.data.note = { n, 100 };
        for (auto& w : callbacks)
            if (auto cb = w.lock()) (*cb)(e, 0);
    }
    std::vector<std::weak_ptr<MidiEventCallback>> callbacks;
};

static constexpr int kSampleRate = 44100;
struct Result { float peak = 0; bool bad = false; double load = 0; };

static Result play(Synth& synth, Keys& keys)
{
    static float l[kAudioBufferSize], r[kAudioBufferSize];
    Result res;
    const int blocks = kSampleRate / kAudioBufferSize;   // one second: 0.7 s held, then released
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; b++)
    {
        if (b == 1) keys.note(48, true);
        if (b == blocks * 7 / 10) keys.note(48, false);
        synth.updateMain();
        synth.updateAudio();
        memset(l, 0, sizeof l);
        memset(r, 0, sizeof r);
        std::span<AudioBufferRef> aux;
        synth.renderAudioBuffer(AudioBufferStereoRef{ AudioBufferRef(l), AudioBufferRef(r) }, aux, 0);
        for (float v : l) { if (!std::isfinite(v)) res.bad = true; res.peak = std::max(res.peak, std::fabs(v)); }
        for (float v : r) { if (!std::isfinite(v)) res.bad = true; res.peak = std::max(res.peak, std::fabs(v)); }
    }
    res.load = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 100;
    return res;
}

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setvbuf(stdout, nullptr, _IOLBF, 0);
    const std::string root = argv[1];
    auto synth = Synth::createSynth([](size_t n) -> void* { return aligned_alloc(32, (n + 31) & ~(size_t)31); });
    synth->addFileSystem(Synth::FileSystemId::kSynths, std::make_unique<StdFileSystem>(root + "/"));
    synth->addFileSystem(Synth::FileSystemId::kPatches, std::make_unique<StdFileSystem>(root + "/Patches/"));
    synth->addFileSystem(Synth::FileSystemId::kSamples, std::make_unique<StdFileSystem>(root + "/Samples/"));
    std::shared_ptr<SampleStore> samples = synth->createSampleStore(Synth::FileSystemId::kSamples);
    synth->initSamplePool(4 * 1024 * 1024, samples);
    auto store = synth->createPatchStore(Synth::FileSystemId::kPatches, true);

    int failures = 0;
    std::vector<std::string> seen;
    Keys keys;
    std::shared_ptr<Instrument> instrument;
    for (int id : synth->getInstrumentTypeIds())
    {
        const std::string name = synth->getInstrumentName(id);
        seen.push_back(name);
        std::vector<std::string> patches = { "" };
        for (auto p : store->listPatchesByType(id)) patches.emplace_back(p);
        int silent = 0, bad = 0, unread = 0;
        double load = 0;
        for (const auto& p : patches)
        {
            std::shared_ptr<Patch> patch = store->createPatch(id);
            if (!patch || (!p.empty() && !store->loadPatch(p, *patch, false))) { unread++; printf("  %s: cannot load %s\n", name.c_str(), p.c_str()); continue; }
            if (!instrument)
            {
                instrument = synth->createInstrument(0);
                instrument->assignPatch(patch);
                instrument->connect(keys);
                instrument->setVoiceCount(1);
                instrument->setMidiChannel(0);
                std::array<std::shared_ptr<Instrument>, 1> list = { instrument };
                synth->setup(list, {}, nullptr, [] { return tiny::optional<float>(120.f); });
            }
            else
            {
                instrument->assignPatch(patch);
                instrument->setVoiceCount(1);
            }
            const Result r = play(*synth, keys);
            load = std::max(load, r.load);
            if (r.bad) { bad++; printf("  %s / %s: not a number\n", name.c_str(), p.empty() ? "Init" : p.c_str()); }
            else if (r.peak < 1e-4f) { silent++; printf("  %s / %s: silent\n", name.c_str(), p.empty() ? "Init" : p.c_str()); }
        }
        const bool ok = !bad && !unread && silent * 4 < (int)patches.size();   // a slow pad or a release-only patch may stay quiet
        if (!ok) failures++;
        printf("%-6s type %3d: %3zu patches, %d silent, %d bad, %d unreadable, worst voice %.1f%% of real time: %s\n", name.c_str(), id,
               patches.size(), silent, bad, unread, load, ok ? "ok" : "FAILED");
    }
    for (int i = 2; i < argc; i++)
    {
        bool found = false;
        for (const auto& s : seen) found |= s == argv[i];
        if (!found) { printf("%s: not loaded\n", argv[i]); failures++; }
    }
    printf(failures ? "psyn_probe: %d FAILED\n" : "psyn_probe: all plugins ok\n", failures);
    return failures ? 1 : 0;
}
