/* CYC: sixteen drum pads playing the Cyc drum engines from the Deluge firmware mod BRIBELUGE (thisisbribery,
 * GPL-3.0-or-later; dsp/drum_synth/, unchanged): Cyc Kik, Snr, Metal, Perc, Tone, Chord, Vtg Snr and the clap,
 * two pads for each, tuned apart. Each pad is one voice (a new hit restarts it); the closed hat chokes the open hat.
 *
 * Copied from Console (github.com/briwil/console-mpc, console/pi-app/drums/cyc/glue_cyc.cpp at 8cb4b9b). The sound
 * is unchanged. What changed for the plugin: the globals (the pads and the sample rate) moved into an Engine struct,
 * so several CYC plugins on different MPC tracks don't share one kit, and render() renders one pad at a time instead
 * of filling Console's 16-channel buffer.
 *
 * Settings, per pad (0-127):
 *   0-3 the engine's four macro knobs (named as the engine's own: see LABELS)
 *   4   DECAY
 *   5   DRIVE
 *   6   PUNCH  (0 off, 1 on: a harder, shorter attack)
 *   7   TUNE   (64 = the pad's note; a step is 0.375 of a semitone)
 *   8   LEVEL
 *
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "dsp/drum_synth/cyc.cpp"

namespace cyc {

using deluge::dsp::drum_synth::cyc::Kind;
using deluge::dsp::drum_synth::cyc::Settings;
using deluge::dsp::drum_synth::cyc::Voice;

const int PADS = 16;
const int N = 9;
const int OPEN = 4, HAT = 3;                  // the open hat (pad 5) is choked by the closed one (pad 4)
const float NOTE_HZ = 261.6256f;              // C4: the note the engines were tuned at
const float RATE_DEFAULT = 44100.f;

struct PadSpec {
    Kind kind;
    const char *name, *shortName;
    int v[N];                                 // the four macros, decay, drive, punch, tune, level
};

/* The starting knobs are BRIBELUGE's (Color, Shape, Sweep, Contour as the original machines start; the amp decay
 * set for drum hits here, not BRIBELUGE's longer ones; drive 100). Pads 9-16 are the same engines set apart: lower,
 * higher, longer. */
const int CH_SHAPE = (3 * 128 + 37) / 38;     // Cyc Chord's knob that puts the shape on chord 3
const int CH_SHAPE2 = (9 * 128 + 37) / 38;
//                                                    M1   M2   M3  M4   DEC DRV PUN TUN LVL
const PadSpec SPEC[PADS] = {
    {Kind::KIK,   "KICK",          "KIK", {10,  16,  16,  24,  30, 100, 0, 64, 100}},
    {Kind::SNR,   "SNARE",         "SNR", {0,  127,   8,   0,  60, 100, 0, 64, 100}},
    {Kind::CLAP,  "CLAP",          "CLP", {24,  25,  46,  37,  56, 100, 0, 64, 100}},
    {Kind::METAL, "CLOSED HAT",    "HAT", {16,  46,  48,   0,  22, 100, 0, 64, 100}},
    {Kind::METAL, "OPEN HAT",      "OPN", {16,  46,  48,   0,  36, 100, 0, 64, 100}},
    {Kind::PERC,  "PERC",          "PRC", {15,  38, 100,  64,  30, 100, 0, 64, 100}},
    {Kind::TONE,  "TONE",          "TON", {24,  40,  38,  52,  32, 100, 0, 64, 100}},
    {Kind::CHORD, "CHORD",         "CHD", {32, CH_SHAPE,  43, 24, 38, 100, 0, 64, 100}},
    {Kind::KIK,   "DEEP KICK",     "KK2", {10,  16,  16,  24,  36, 100, 0, 45, 100}},
    {Kind::SNR,   "HIGH SNARE",    "SN2", {0,  127,   8,   0,  60, 100, 0, 72, 100}},
    {Kind::VSNR,  "VINTAGE SNARE", "VSN", {0,  110,  74,  80,  60, 100, 0, 64, 100}},
    {Kind::VSNR,  "HIGH VINTAGE",  "VS2", {0,  110,  74,  80,  60, 100, 0, 75, 100}},
    {Kind::CLAP,  "LONG CLAP",     "CP2", {24,  25,  46,  37,  70, 100, 0, 64, 100}},
    {Kind::PERC,  "HIGH PERC",     "PR2", {15,  38, 100,  64,  30, 100, 0, 83, 100}},
    {Kind::TONE,  "HIGH TONE",     "TN2", {24,  40,  38,  52,  32, 100, 0, 83, 100}},
    {Kind::CHORD, "CHORD 2",       "CH2", {32, CH_SHAPE2, 43, 24, 38, 100, 0, 64, 100}},
};

/* what each engine's four macro knobs are called (its own code: Kik .. Tone are Color, Shape, Sweep, Contour) */
const char *const LABELS[(int)Kind::NUM_KINDS][4] = {
    {"COLOR", "SHAPE", "SWEEP", "CONTOUR"},       // KIK
    {"COLOR", "SHAPE", "SWEEP", "CONTOUR"},       // SNR
    {"COLOR", "SHAPE", "SWEEP", "CONTOUR"},       // METAL
    {"COLOR", "SHAPE", "SWEEP", "CONTOUR"},       // PERC
    {"COLOR", "SHAPE", "SWEEP", "CONTOUR"},       // TONE
    {"COLOR", "CHORD", "SWEEP", "CONTOUR"},       // CHORD
    {"INHARM", "COMPLEX", "SWEEP", "ENV"},        // VSNR
    {"BODY", "BALANCE", "CRUNCH", "BODY ENV"},    // CLAP
};

inline const char *label(int pad, int macro) { return LABELS[(int)SPEC[pad].kind][macro]; }

struct Engine {
    static const int MAX_CHUNK = 256;         // frames rendered per call to render()

    struct Pad {
        int v[N];
        float gain;                           // the last hit's velocity, 0..1
        bool live;                            // sounding (or about to)
        Voice voice;
    };

    float rate = RATE_DEFAULT;
    Pad pads[PADS];
    int32_t buf[MAX_CHUNK];

    void init(float sampleRate)
    {
        rate = sampleRate > 8000.f ? sampleRate : RATE_DEFAULT;
        for (int i = 0; i < PADS; ++i)
        {
            Pad &p = pads[i];
            for (int k = 0; k < N; ++k) p.v[k] = SPEC[i].v[k];
            p.gain = 0.f;
            p.live = false;
            p.voice.reset();
        }
    }

    void set(int pad, int what, int value)
    {
        if (pad < 0 || pad >= PADS || what < 0 || what >= N) return;
        value = std::max(0, std::min(127, value));
        pads[pad].v[what] = what == 6 ? (value != 0) : value;
    }

    void trigger(int pad, int velocity)
    {
        if (pad < 0 || pad >= PADS || velocity <= 0) return;
        Pad &p = pads[pad];
        p.gain = std::min(velocity, 127) / 127.f;
        p.voice.trigger();
        p.live = true;
        if (pad == HAT) { pads[OPEN].voice.reset(); pads[OPEN].live = false; }   // the closed hat chokes the open one
    }

    void kill_all()
    {
        for (Pad &p : pads) { p.voice.reset(); p.live = false; }
    }

    bool live(int pad) const { return pads[pad].live; }

    uint32_t increment(int tune) const
    {
        const float semis = (tune - 64) * 0.375f;
        const float hz = NOTE_HZ * std::exp2(semis / 12.f);
        return (uint32_t)(hz / rate * 4294967296.f);
    }

    // Render n (<= MAX_CHUNK) frames of one pad into out, replacing what is there.
    void render(int pad, float *out, int n)
    {
        Pad &p = pads[pad];
        if (!p.live) { std::fill(out, out + n, 0.f); return; }
        Settings st;
        for (int i = 0; i < 4; ++i) st.macro[i] = p.v[i] / 127.f;
        st.decay = p.v[4] / 127.f;
        st.drive = p.v[5] / 127.f;
        st.punch = p.v[6] != 0;
        const uint32_t inc = increment(p.v[7]);
        const float g = p.gain * (p.v[8] / 127.f) / 2147483648.f;
        p.voice.render(SPEC[pad].kind, st, inc, rate, buf, n);
        for (int i = 0; i < n; ++i) out[i] = buf[i] * g;
        if (p.voice.finished()) p.live = false;
    }
};

} // namespace cyc
