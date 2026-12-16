// Duo.cpp - Console's DUO drum engine as an MPC instrument plugin.
//
// 16 pads on MIDI notes 36-51 (pad 1 = note 36). Other notes wrap onto the same 16, so every pad bank
// plays the kit. Each pad has DUO's 12 settings as plugin parameters (0-127, the same values as in
// Console), 192 in all, in pad order: parameter = pad * 12 + setting. The pads are mixed in mono to both
// outputs. Note-offs are ignored (one-shots); the closed hat (pad 5) chokes the open hat (pad 6).
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mpc_plugin.h"
#include "duo_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

class Duo : public mpc::Plugin
{
public:
    static constexpr int kFirstNote = 36;
    static constexpr int kNumParams = duo::PADS * duo::N;
    static constexpr int kMaxChunk = 256;   // frames rendered per pad at a time

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "DUO";
        i.vendor = "Console";
        i.uniqueId = MPC_FOURCC('C', 'n', 'D', 'u');   // == "uid" in plugin.json
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    // Short labels so "<pad> <label>" fits the MPC's ~12 characters ("KCK2 BENDTM" is 11).
    static const char* shortLabel(int k)
    {
        static const char* const labels[duo::N] = {"TUNE", "FM", "RATIO", "NOISE", "BEND", "CUTOFF",
                                                   "DECAY", "DRIVE", "RES", "BENDTM", "COLOR", "LEVEL"};
        return labels[k];
    }
    static const char* idLabel(int k)
    {
        static const char* const ids[duo::N] = {"tune", "fm", "ratio", "noise", "bend", "cutoff",
                                                "decay", "drive", "res", "bendtime", "color", "level"};
        return ids[k];
    }

    Duo() : mpc::Plugin(makeInfo())
    {
        // ids are p01_tune .. p16_level and must never change (saved projects find values by id).
        for (int pad = 0; pad < duo::PADS; ++pad)
            for (int k = 0; k < duo::N; ++k)
            {
                char id[24], name[24];
                std::snprintf(id, sizeof id, "p%02d_%s", pad + 1, idLabel(k));
                std::snprintf(name, sizeof name, "%s %s", duo::SPEC[pad].shortName, shortLabel(k));
                addParam(mpc::intParam(id, name, 0, 127, duo::SPEC[pad].v[k]));
            }
        if (numParams() != kNumParams) mpc::log("DUO: parameter count mismatch");

        // Console's kit, as the one built-in program.
        std::vector<float> v((size_t)numParams());
        for (int i = 0; i < numParams(); ++i) v[(size_t)i] = param(i).def;
        addProgram("DUO Kit", v);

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
        for (int pad = 0; pad < duo::PADS; ++pad)
            for (int k = 0; k < duo::N; ++k)
                engine_.set(pad, k, (int)std::lround(get(pad * duo::N + k)));
    }

    void handleMidi(const mpc::MidiEvent& ev)
    {
        if (ev.isNoteOn())
        {
            const int pad = (((ev.note() - kFirstNote) % duo::PADS) + duo::PADS) % duo::PADS;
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
            for (int pad = 0; pad < duo::PADS; ++pad)
            {
                if (!engine_.live(pad)) continue;
                engine_.render(pad, buf_, n);
                for (int i = 0; i < n; ++i) L[start + i] += buf_[i];
            }
        }
        if (R)
            for (int i = from; i < to; ++i) R[i] = L[i];
    }

    duo::Engine engine_;
    float buf_[kMaxChunk];
};

MPC_PLUGIN_ENTRY(Duo)
