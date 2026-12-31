// files_test.cpp - the player's own samples end to end through the VST2 interface, with the real worker thread and folder
// layout (tools/files_test.py): browse, load, play, save, reopen, change program with Keep, broken and missing files.
// Adapted from SampleMorphz' test (MIT).
#include "mpc_vst2_abi.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <map>
#include <string>
#include <thread>
#include <vector>
static int bad;
static void check(bool ok, const char* what) { std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static VstIntPtr host(AEffect* e, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate && e) e->setParameter(e, i, v);
    return 0;
}
struct Rig
{
    AEffect* fx; std::map<std::string, int> id; std::vector<float> L;
    VstIntPtr d(int op, int i = 0, VstIntPtr v = 0, void* p = nullptr, float o = 0) { return fx->dispatcher(fx, op, i, v, p, o); }
    explicit Rig(AEffect* e) : fx(e)
    {
        d(effOpen); d(effSetSampleRate, 0, 0, nullptr, 44100); d(effSetBlockSize, 0, 128); d(effMainsChanged, 0, 1);
        for (int i = 0; i < fx->numParams; ++i) { char b[256] = {}; d(effGetParamName, i, 0, b); id[b] = i; }
    }
    ~Rig() { d(effClose); }
    std::string text(const char* n) { char b[256] = {}; d(effGetParamDisplay, id.at(n), 0, b); return b; }
    void run(double sec) { float l[128], r[128]; float* o[2] = { l, r }; L.clear();
        for (int b = 0; b < sec * 344.5; ++b) { fx->processReplacing(fx, o, o, 128); L.insert(L.end(), l, l + 128); std::this_thread::sleep_for(std::chrono::microseconds(1200)); } }
    void press(const char* n) { const int i = id.at(n); fx->setParameter(fx, i, fx->getParameter(fx, i) > .5f ? 0.f : 1.f); run(.15); }
    void set(const char* n, float v) { fx->setParameter(fx, id.at(n), v); }
    bool load(int slot) { set("Load To", slot / 8.0f); run(.4); return true; }
    void note(int k, bool on) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)(on ? 0x90 : 0x80); m.midiData[1] = (char)k; m.midiData[2] = 100;
        VstEvents e{}; e.numEvents = 1; e.events[0] = (VstEvent*)&m; d(effProcessEvents, 0, 0, &e); }
    int line(const std::string& want) { for (int k = 1; k <= 7; ++k) if (text(("Browse Line " + std::to_string(k)).c_str()).find(want) != std::string::npos) return k; return 0; }
    bool pick(const std::string& want) { const int k = line(want); if (!k) return false; press(("Browse Pick " + std::to_string(k)).c_str()); return true; }
    void show(const char* t) { std::printf("   %s: %s\n", t, text("Browse Path").c_str()); for (int k = 1; k <= 7; ++k) std::printf("      | %s\n", text(("Browse Line " + std::to_string(k)).c_str()).c_str()); std::printf("      status: %s / %s\n", text("Status").c_str(), text("Info 1").c_str()); }
    double peak() { double m = 0; for (float x : L) m = std::fmax(m, std::fabs(x)); return m; }
};
static void settle(Rig& r) { std::this_thread::sleep_for(std::chrono::milliseconds(2100)); r.run(1); }   // keys are ignored for 2 s after a load
int main(int, char** a)
{
    void* h = dlopen(a[1], RTLD_NOW);
    if (!h) { std::printf("%s\n", dlerror()); return 1; }
    auto entry = (AEffect* (*)(audioMasterCallback))dlsym(h, "VSTPluginMain");
    auto t0 = std::chrono::steady_clock::now();
    AEffect* made = entry(host);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("made in %.0f ms\n", ms); check(ms < 250, "making the plugin does not wait for the samples");
    Rig* r = new Rig(made);
    settle(*r); r->run(2); r->show("start");
    r->note(36, true); r->run(1.0); check(r->peak() > .02, "pad 1 plays the factory beat"); r->note(36, false); r->run(.5);
    check(r->line("Sample Mayhemz Samples") > 0 && r->line("Factory Samples") > 0, "the places list the player's folder and the factory samples");
    if (r->line("Sample Mayhemz Samples")) r->pick("Sample Mayhemz Samples");
    if (!r->line("Tone A3")) r->press("Browse Open");
    r->show("my folder");
    check(r->line("Tone A3") > 0 && r->line("Sub") > 0, "the folder lists the files and the sub-folder");
    check(r->line("notes") == 0, "and not other kinds of file");
    r->pick("Tone A3"); r->load(1); r->run(1); r->show("loaded");
    check(r->text("Sample 1") == "Tone A3", "LOAD puts the file on slot 1");
    r->pick("Sub"); r->press("Browse Open"); r->show("sub-folder");
    check(r->pick("Deep"), "a file in the sub-folder"); r->load(2); r->run(2);
    check(r->text("Sample 2") == "Deep" && r->text("Sample 1") == "Tone A3", "24-bit stereo 96 kHz loads on slot 2");
    for (int k = 0; k < 8; ++k) r->note(36 + k, true);
    r->run(1.5); check(r->peak() > .02 && r->peak() < 1.0, "eight pads at once play, under full scale");
    for (int k = 0; k < 8; ++k) r->note(36 + k, false);
    // loads while playing: change the slot under a held pad many times
    r->note(36, true);
    for (int k = 0; k < 12; ++k) { r->set("Touch X", .1f + .07f * k); r->set("Touch Y", .5f); r->load(1 + k % 4); r->run(.05); }
    check(r->peak() < 1.0, "loading while it plays stays in range"); r->note(36, false); r->set("Touch X", 0); r->set("Touch Y", 0);
    r->press("Browse Back"); r->run(.3); r->pick("Tone A3"); r->load(1); r->run(1);
    void* chunk = nullptr; const VstIntPtr size = r->d(effGetChunk, 0, 0, &chunk); std::vector<char> state((char*)chunk, (char*)chunk + size);
    { Rig q(entry(host)); q.d(effSetChunk, 0, size, state.data()); q.run(3); check(q.text("Sample 1") == "Tone A3" && q.text("Sample 2") == "Deep", "a saved project finds both files again"); }
    r->d(effSetProgram, 0, 7); r->run(2); std::printf("   program 8, Keep My Files: slot 1 is %s\n", r->text("Sample 1").c_str());
    check(r->text("Sample 1") == "Tone A3", "Keep: a program change leaves the player's samples");
    r->d(effSetProgram, 0, 0); settle(*r);
    r->press("Browse Back"); r->run(.3);
    if (!r->line("Broken")) r->pick("Sample Mayhemz Samples");
    check(r->pick("Broken"), "a broken file"); r->load(3); r->run(1); std::printf("   status: %s / %s\n", r->text("Status").c_str(), r->text("Info 3").c_str());
    check((r->text("Status") + r->text("Info 3")).find("annot") != std::string::npos, "says it cannot be read");
    delete r;
    std::rename((std::string(a[2]) + "/Sub/Deep.wav").c_str(), (std::string(a[2]) + "/Sub/gone.wav").c_str());
    { Rig q(entry(host)); q.d(effSetChunk, 0, size, state.data()); q.run(3); std::printf("   status: %s / %s\n", q.text("Status").c_str(), q.text("Info 2").c_str());
      check((q.text("Status") + q.text("Info 2")).find("Missing") != std::string::npos, "a missing file is named"); q.note(36, true); q.run(1); check(q.peak() > .02, "and the rest still plays"); }
    // open and close many times with loads in flight
    for (int k = 0; k < 6; ++k) { Rig q(entry(host)); q.d(effSetChunk, 0, size, state.data()); q.run(.01 * k); }
    check(true, "closed while loading, six times");
    {   // the Banks folder in the plugin's own folder, on the Bank and Bank Slot knobs: no file page needed
        std::string plug = a[1]; for (int k = 0; k < 2; ++k) plug = plug.substr(0, plug.find_last_of('/'));
        const auto is = [](Rig& q, const char* n, const char* want) {
            for (int k = 0; k < 40 && q.text(n) != want; ++k) q.run(.3);
            if (q.text(n) != want) std::printf("   %s is \"%s\", wanted \"%s\"\n", n, q.text(n).c_str(), want);
            return q.text(n) == want; };
        const auto turn = [](Rig& q, int n) { q.set("Bank", n / 99.f); q.run(1.5); };
        const auto to = [](Rig& q, int slot) { q.set("Bank Slot", (slot - 1) / 7.f); q.run(.6); };
        std::vector<char> kept;
        {
            Rig q(entry(host)); settle(q);
            check(q.line("Banks") > 0, "the file page has a Banks place");
            check(is(q, "Bank", "None"), "Bank is at None");
            turn(q, 1); check(is(q, "Bank", "Alpha") && is(q, "Sample 1", "Alpha"), "Bank 1 loads the first file into slot 1");
            q.note(36, true); q.run(1); check(q.peak() > .01, "and it sounds"); q.note(36, false);
            turn(q, 3); check(is(q, "Sample 1", "Beta"), "a file in a folder inside");
            turn(q, 4); check(is(q, "Sample 1", "Own"), "a Banks folder straight in the plugin's folder");
            turn(q, 2); check(q.text("Sample 1") == "Own" && q.text("Status").find("Cannot read") == 0, "a broken file changes nothing and says so");
            turn(q, 70); check(q.text("Bank") == "--" && q.text("Sample 1") == "Own", "past the last file nothing changes");
            to(q, 2); check(is(q, "Bank", "None") && q.text("Sample 2") != "Own", "Bank Slot 2: the knob shows what is there");
            turn(q, 1); check(is(q, "Sample 2", "Alpha") && q.text("Sample 1") == "Own", "and loads into that slot only");
            to(q, 1); check(is(q, "Bank", "Own") && q.text("Sample 1") == "Own", "back: the knob shows slot 1's file, nothing reloaded");
            void* c = nullptr; const VstIntPtr n = q.d(effGetChunk, 0, 0, &c); kept.assign((char*)c, (char*)c + n);
        }
        std::remove((plug + "/Content/Banks/Bad.wav").c_str());                  // the files after it move down one
        Rig q(entry(host)); q.d(effSetChunk, 0, (VstIntPtr)kept.size(), kept.data()); q.run(1); settle(q);
        check(is(q, "Sample 1", "Own") && is(q, "Sample 2", "Alpha") && is(q, "Bank", "Own"), "a project brings file and knob back");
        check((int)(q.fx->getParameter(q.fx, q.id.at("Bank")) * 99 + .5f) == 3, "the knob at the file's new number");
        if (q.line("Sample Mayhemz Samples")) q.pick("Sample Mayhemz Samples");
        if (!q.line("Tone A3")) q.press("Browse Open");
        check(q.pick("Tone A3"), "a file from the file page"); q.load(1); q.run(1); check(is(q, "Sample 1", "Tone A3") && is(q, "Bank", "None"), "puts the knob at None");
    }
    std::printf(bad ? "FAILED\n" : "PASS\n");
    return bad != 0;
}
