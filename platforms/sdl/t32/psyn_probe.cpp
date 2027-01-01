// Loads every .psyn synth plugin the way the app does, plays a note on its Init patch and on each factory patch,
// and fails when a plugin is missing, silent or unstable. Runs under qemu-arm in CI and on the device over SSH.
//   psyn_probe <folder with *.psyn, Patches/ and Samples/> <engine ...>
#include "PolySynth/Instrument.h"
#include "PolySynth/MidiSource.h"
#include "PolySynth/Patch.h"
#include "PolySynth/PatchStore.h"
#include "PolySynth/SampleStore.h"
#include "PolySynth/Synth.h"
#include "PolySynth/FileSystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <sys/stat.h>

using namespace polysynth;

// Platform hooks of the library (synth/config, PolyUtil)
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}
void _debuglog(char* m) { fprintf(stderr, "%s\n", m); }
void _debuglog(const char* format, ...) { fprintf(stderr, "%s\n", format); }

struct Files : FileSystem   // the library's StdFileSystem is compiled for its unit tests only
{
    explicit Files(std::string p) : prefix(std::move(p)) {}
    std::vector<std::string_view> listFiles(const std::string& path, std::function<bool(const std::string&)> matcher, tiny_optional<int>) override
    {
        names.clear();
        if (DIR* d = opendir((prefix + path).c_str()))
        {
            while (dirent* e = readdir(d))
                if (e->d_name[0] != '.' && (!matcher || matcher(e->d_name))) names.emplace_back(e->d_name);
            closedir(d);
        }
        std::sort(names.begin(), names.end());
        return { names.begin(), names.end() };
    }
    std::optional<FileHandle> open(const std::string& path, OpenOptions o) override
    {
        struct stat st;
        const std::string full = prefix + path;
        if (o != OpenOptions::kNone || stat(full.c_str(), &st) || !S_ISREG(st.st_mode)) return std::nullopt;
        FILE* f = fopen(full.c_str(), "rb");
        return f ? std::optional<FileHandle>(f) : std::nullopt;
    }
    void close(FileHandle f) override { fclose((FILE*)f); }
    bool write(FileHandle, std::span<const uint8_t>) override { return false; }
    int32_t read(FileHandle f, std::span<uint8_t> b) override { return (int32_t)fread(b.data(), 1, b.size(), (FILE*)f); }
    bool seek(FileHandle f, int offset) override { return !fseek((FILE*)f, offset, SEEK_CUR); }
    void createFolder(const std::string&) override {}
    std::string prefix;
    std::vector<std::string> names;
};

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
static char g_step[160] = "start";   // what was running, for the crash line
static void step(const char* a, const char* b = "") { snprintf(g_step, sizeof g_step, "%s %s", a, b); }
static void onCrash(int sig, siginfo_t* si, void* ctx)
{
    const mcontext_t& m = static_cast<ucontext_t*>(ctx)->uc_mcontext;
    char b[400];
    int n = snprintf(b, sizeof b, "CRASH signal %d at [%s] addr %p pc %08lx lr %08lx sp %08lx\nSTACK", sig, g_step, si->si_addr,
                     (unsigned long)m.arm_pc, (unsigned long)m.arm_lr, (unsigned long)m.arm_sp);
    if (write(1, b, n) < 0) {}
    const unsigned long* sp = (const unsigned long*)m.arm_sp;   // return addresses for addr2line, good enough for a probe
    for (int i = 0; i < 400; i++)
        if ((sp[i] & 1) && sp[i] > 0x10000 && sp[i] < 0x400000) { n = snprintf(b, sizeof b, " %lx", sp[i]); if (write(1, b, n) < 0) {} }
    if (write(1, "\n", 1) < 0) {}
    _exit(3);
}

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
    struct sigaction sa{};
    sa.sa_sigaction = onCrash;
    sa.sa_flags = SA_SIGINFO;
    for (int sig : { SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE }) sigaction(sig, &sa, nullptr);
    const std::string root = argv[1];
    auto synth = Synth::createSynth([](size_t n) -> void* { return aligned_alloc(32, (n + 31) & ~(size_t)31); });
    step("load plugins");
    synth->addFileSystem(Synth::FileSystemId::kSynths, std::make_unique<Files>(root + "/"));
    Files look(root + "/");
    printf("%zu .psyn files, %zu instrument types\n", look.listFiles("", [](const std::string& n) { return n.size() > 5 && !n.compare(n.size() - 5, 5, ".psyn"); }, std::nullopt).size(),
           synth->getInstrumentTypeIds().size());
    step("patch and sample folders");
    synth->addFileSystem(Synth::FileSystemId::kPatches, std::make_unique<Files>(root + "/Patches/"));
    synth->addFileSystem(Synth::FileSystemId::kSamples, std::make_unique<Files>(root + "/Samples/"));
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
        // The registry also has types that are no synths (MIDI out, effects): play the expected engines only.
        if (std::none_of(argv + 2, argv + argc, [&](const char* e) { return name == e; })) { printf("%-6s type %3d: skipped\n", name.c_str(), id); continue; }
        seen.push_back(name);
        std::vector<std::string> patches = { "" };
        for (auto p : store->listPatchesByType(id)) patches.emplace_back(p);
        int silent = 0, bad = 0, unread = 0;
        double load = 0;
        for (const auto& p : patches)
        {
            step(name.c_str(), p.empty() ? "Init" : p.c_str());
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
