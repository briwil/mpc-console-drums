// Cyc.cpp - Console's CYC drum machine (the Cyc engines from BRIBELUGE) as an MPC instrument plugin.
//
// 16 pads on MIDI notes 36-51 (pad 1 = note 36). Other notes wrap onto the same 16, so every pad bank plays
// the kit. Each pad has CYC's 9 settings as plugin parameters (0-127 as in Console; PUNCH is on/off), 144 in
// all, in pad order: parameter = pad * 9 + setting. The pads are mixed in mono to both outputs. Note-offs are
// ignored (one-shots); the closed hat (pad 4) chokes the open hat (pad 5).
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mpc_plugin.h"
#include "cyc_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

class Cyc : public mpc::Plugin
{
public:
    static constexpr int kFirstNote = 36;
    static constexpr int kNumParams = cyc::PADS * cyc::N;
    static constexpr int kMaxChunk = cyc::Engine::MAX_CHUNK;

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "CYC";
        i.vendor = "Console";
        i.uniqueId = MPC_FOURCC('C', 'n', 'C', 'y');   // == "uid" in plugin.json
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    // Settings 4-8 (the macros take the engine's own names).
    static const char* fixedLabel(int k)
    {
        static const char* const labels[] = {"DECAY", "DRIVE", "PUNCH", "TUNE", "LEVEL"};
        return labels[k - 4];
    }
    static const char* idLabel(int k)
    {
        static const char* const ids[cyc::N] = {"macro1", "macro2", "macro3", "macro4", "decay",
                                                "drive", "punch", "tune", "level"};
        return ids[k];
    }

    Cyc() : mpc::Plugin(makeInfo())
    {
        // ids are p01_macro1 .. p16_level and must never change (saved projects find values by id).
        // Names are "<pad> <label>", at most 12 characters ("CP2 BODY ENV").
        for (int pad = 0; pad < cyc::PADS; ++pad)
            for (int k = 0; k < cyc::N; ++k)
            {
                char id[24], name[24];
                std::snprintf(id, sizeof id, "p%02d_%s", pad + 1, idLabel(k));
                std::snprintf(name, sizeof name, "%s %s", cyc::SPEC[pad].shortName,
                              k < 4 ? cyc::label(pad, k) : fixedLabel(k));
                const int def = cyc::SPEC[pad].v[k];
                addParam(k == 6 ? mpc::boolParam(id, name, def != 0) : mpc::intParam(id, name, 0, 127, def));
            }
        if (numParams() != kNumParams) mpc::log("CYC: parameter count mismatch");

        // Console's kit, as the one built-in program.
        std::vector<float> v((size_t)numParams());
        for (int i = 0; i < numParams(); ++i) v[(size_t)i] = param(i).def;
        addProgram("CYC Kit", v);

        engine_.init(44100.f);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        engine_.init((float)sampleRate);
        pullParams();
    }

    void reset() override
    {
        engine_.kill_all();
        pullParams();
    }

    void process(mpc::ProcessContext& ctx) override
    {
        pullParams();
        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)   // sample-accurate hits
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            const int at = std::min(std::max(ev.sampleOffset, 0), ctx.numFrames);
            if (at > pos) { render(ctx, pos, at); pos = at; }
            handleMidi(ev);
        }
        render(ctx, pos, ctx.numFrames);
    }

private:
    // The parameters are the kit: copy them into the engine (on the audio thread) before rendering.
    void pullParams()
    {
        for (int pad = 0; pad < cyc::PADS; ++pad)
            for (int k = 0; k < cyc::N; ++k)
                engine_.set(pad, k, (int)std::lround(get(pad * cyc::N + k)));
    }

    void handleMidi(const mpc::MidiEvent& ev)
    {
        if (ev.isNoteOn())
        {
            const int pad = (((ev.note() - kFirstNote) % cyc::PADS) + cyc::PADS) % cyc::PADS;
            engine_.trigger(pad, ev.velocity());
        }
        else if (ev.isController() && ev.controller() == 120)   // all sound off
        {
            engine_.kill_all();
        }
    }

    void render(mpc::ProcessContext& ctx, int from, int to)
    {
        if (ctx.numOutputs < 1) return;
        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs >= 2 ? ctx.outputs[1] : nullptr;
        for (int start = from; start < to; start += kMaxChunk)
        {
            const int n = std::min(kMaxChunk, to - start);
            for (int pad = 0; pad < cyc::PADS; ++pad)
            {
                if (!engine_.live(pad)) continue;
                engine_.render(pad, buf_, n);
                for (int i = 0; i < n; ++i) L[start + i] += buf_[i];
            }
        }
        if (R)
            for (int i = from; i < to; ++i) R[i] = L[i];
    }

    cyc::Engine engine_;
    float buf_[kMaxChunk];
};

MPC_PLUGIN_ENTRY(Cyc)
