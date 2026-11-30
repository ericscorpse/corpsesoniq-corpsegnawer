// Corpsegnawer - Corpsesoniq
//
// A distortion pedal modelled on the 1978 rodent-named original: a slow op-amp driven to 67 dB,
// a clipping pair straight to ground, and a passive filter that works backwards. Three controls,
// a clipping switch and a footswitch, as on the box - plus the one thing the box never had, a
// display, because a screen the size of the MPC's may as well say what it is doing.
//
// The circuit itself is in rat.h. This file is the pedal round it.

#include "mpc_plugin.h"
#include "rat.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

class Corpsegnawer : public mpc::Plugin
{
public:
    static constexpr int kCols = 12;
    static constexpr int kRows = 2;
    enum { kDistortion = 0, kFilter, kVolume, kMode, kBypass,
           kFirstCell, kNumParams = kFirstCell + kCols * kRows };

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Corpsegnawer";
        i.vendor = "Corpsesoniq";
        i.uniqueId = MPC_FOURCC('C', 'g', 'N', 'w');
        i.version = 1006;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.tailSamples = 0;
        return i;
    }

    Corpsegnawer() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        // The three on the box, in the order they are printed on it. A pot position rather than a
        // value: the taper and what it does to the circuit live in rat.h, as they do in the pedal.
        addParam(floatParam("dist", "Distortion", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("filt", "Filter",     0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam("vol",  "Volume",     0.0f, 100.0f, 50.0f, "%", 0));
        // Named for the parts, which is what the switch actually changes and what every schematic
        // of it calls them.
        addParam(choiceParam("clip", "Clipping", {"SILICON", "LED"}, 0));
        addParam(choiceParam("byp",  "Pedal",    {"BYPASS", "ON"}, 1));
        for (int i = 0; i < kCols * kRows; ++i)
        {
            char id[16], nm[16];
            std::snprintf(id, sizeof id, "c%d", i);
            std::snprintf(nm, sizeof nm, "Cell %d", i);
            addParam(intParam(id, nm, 0, 63, 0, ""));
        }

        si_.build(rat::kSiIs, rat::kSiNVt);
        led_.build(rat::kLedIs, rat::kLedNVt);
    }

    ~Corpsegnawer() override
    {
        run_.store(false, std::memory_order_relaxed);
        if (worker_.joinable()) worker_.join();
    }

    void prepare(double sampleRate, int /*maxBlock*/) override
    {
        sr_ = (float)sampleRate;
        for (int c = 0; c < 2; ++c) ch_[c].prepare(sr_, table());
        pushControls(true);
        mix_ = getInt(kBypass) != 0 ? 1.0f : 0.0f;
        if (!worker_.joinable())
        {
            run_.store(true, std::memory_order_relaxed);
            worker_ = std::thread([this] { displayLoop(); });
        }
    }

    void reset() override
    {
        for (int c = 0; c < 2; ++c) ch_[c].prepare(sr_, table());
        pushControls(true);
    }

    bool formatValue(int index, float plainValue, std::string& out) override
    {
        char buf[32];
        // A pedal's markings are the clock face, not a number: ten is fully clockwise.
        if (index == kDistortion || index == kFilter || index == kVolume)
        {
            std::snprintf(buf, sizeof buf, "%.1f", plainValue * 0.1f);
            out = buf;
            return true;
        }
        return false;
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        if (n <= 0) return;

        pushControls(false);

        const float* inL = ctx.inputs != nullptr && ctx.numInputs > 0 ? ctx.inputs[0] : nullptr;
        const float* inR = ctx.inputs != nullptr && ctx.numInputs > 1 ? ctx.inputs[1] : inL;
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        const float vol = rat::aTaper(get(kVolume) * 0.01f);
        const float target = getInt(kBypass) != 0 ? 1.0f : 0.0f;
        // A footswitch is not a crossfade, but a click is not a pedal either. 8 ms is below
        // noticing as a switch and long enough that nothing snaps.
        const float step = 1.0f / (0.008f * sr_);

        for (int i = 0; i < n; ++i)
        {
            const float l = inL != nullptr ? inL[i] : 0.0f;     // read before writing: the host
            const float r = inR != nullptr ? inR[i] : l;        // hands over one set of buffers

            // The circuit runs whether or not it is switched in, so stepping on the switch does
            // not drop a half-charged coupling cap into the signal.
            const float wl = ch_[0](l) * vol;
            const float wr = ch_[1](r) * vol;

            mix_ += std::min(std::max(target - mix_, -step), step);
            outL[i] = l + (wl - l) * mix_;
            outR[i] = r + (wr - r) * mix_;
        }
    }

private:
    const rat::DiodeTable* table() const
    {
        return getInt(kMode) != 0 ? &led_ : &si_;
    }

    void pushControls(bool force)
    {
        const float d = get(kDistortion), f = get(kFilter), v = get(kVolume);
        const int m = getInt(kMode), b = getInt(kBypass);

        // Which control was reached for last, so the display can say so. Checked here because
        // this is the only place that sees every parameter every block.
        int t = -1;
        if (!force)
        {
            if (d != lastD_) t = kDistortion;
            else if (f != lastF_) t = kFilter;
            else if (v != lastV_) t = kVolume;
            else if (m != lastM_) t = kMode;
            else if (b != lastB_) t = kBypass;
        }
        if (t >= 0)
        {
            touched_.store(t, std::memory_order_relaxed);
            seq_.fetch_add(1, std::memory_order_release);
        }

        if (m != lastM_ || force)
            for (int c = 0; c < 2; ++c) ch_[c].diodes = table();
        if (d != lastD_ || f != lastF_ || force)
            for (int c = 0; c < 2; ++c) ch_[c].setControls(d * 0.01f, f * 0.01f, sr_);

        lastD_ = d; lastF_ = f; lastV_ = v; lastM_ = m; lastB_ = b;
    }

    // ---- the display -------------------------------------------------------------------------
    // One parameter per character cell, each holding an index into a strip of glyphs. The cells
    // have to be announced to the host with audioMasterAutomate or the screen keeps drawing the
    // old ones, and that is a host callback with no business on the audio thread - so it happens
    // here, on a thread of its own, sixteen times a second.
    void displayLoop()
    {
        using clock = std::chrono::steady_clock;
        auto lastChange = clock::now();
        unsigned seen = seq_.load(std::memory_order_acquire);

        while (run_.load(std::memory_order_relaxed))
        {
            const unsigned now = seq_.load(std::memory_order_acquire);
            if (now != seen) { seen = now; lastChange = clock::now(); }
            const bool idle = clock::now() - lastChange > std::chrono::milliseconds(2500);

            char line[kRows][kCols + 1];
            compose(line[0], line[1], idle);

            for (int r = 0; r < kRows; ++r)
                for (int c = 0; c < kCols; ++c)
                {
                    int g = (unsigned char)line[r][c] - 0x20;
                    if (g < 0 || g > 63) g = 0;
                    const int i = kFirstCell + r * kCols + c;
                    if (cell_[r * kCols + c] == g) continue;
                    cell_[r * kCols + c] = g;
                    set(i, (float)g);
                    notifyHostParameterChanged(i);
                }
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
    }

    static void pad(char* dst, const char* src)
    {
        std::memset(dst, ' ', kCols);
        dst[kCols] = 0;
        const int n = (int)std::strlen(src);
        std::memcpy(dst, src, n > kCols ? kCols : n);
    }

    static void padRight(char* dst, const char* src)
    {
        std::memset(dst, ' ', kCols);
        dst[kCols] = 0;
        int n = (int)std::strlen(src);
        if (n > kCols) n = kCols;
        std::memcpy(dst + (kCols - n), src, (size_t)n);
    }

    void compose(char* row0, char* row1, bool idle)
    {
        const bool led = getInt(kMode) != 0;
        const char* tag = led ? "LED" : "SI";

        if (idle)
        {
            pad(row0, "CORPSEGNAWER");
            // Spelled out when there is room for it; the clipping pair keeps the right-hand end
            // of the lower line whatever else is showing.
            padRight(row1, led ? "LED" : "SILICON");
            return;
        }

        char val[16] = {0};
        switch (touched_.load(std::memory_order_relaxed))
        {
            case kFilter:     pad(row0, "FILTER");     std::snprintf(val, sizeof val, "%.1f", get(kFilter) * 0.1f); break;
            case kVolume:     pad(row0, "VOLUME");     std::snprintf(val, sizeof val, "%.1f", get(kVolume) * 0.1f); break;
            case kMode:       pad(row0, "CLIPPING");   break;
            case kBypass:     pad(row0, "PEDAL");      std::snprintf(val, sizeof val, "%s", getInt(kBypass) ? "ON" : "OUT"); break;
            default:          pad(row0, "DISTORTION"); std::snprintf(val, sizeof val, "%.1f", get(kDistortion) * 0.1f); break;
        }
        pad(row1, val);
        const int n = (int)std::strlen(tag);
        std::memcpy(row1 + (kCols - n), tag, (size_t)n);
    }

    rat::DiodeTable si_, led_;
    rat::Channel ch_[2];
    float sr_ = 44100.0f;
    float mix_ = 1.0f;
    float lastD_ = -1.0f, lastF_ = -1.0f, lastV_ = -1.0f;
    int lastM_ = -1, lastB_ = -1;

    std::thread worker_;
    std::atomic<bool> run_{false};
    std::atomic<int> touched_{-1};
    std::atomic<unsigned> seq_{0};
    int cell_[kCols * kRows] = {0};
};

MPC_PLUGIN_ENTRY(Corpsegnawer)
