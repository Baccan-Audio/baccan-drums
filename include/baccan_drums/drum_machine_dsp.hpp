// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 Daino Selvatico
//
// First-party 16-pad Drum Machine & Sampler DSP (baccan.drums)

#pragma once

#include "audio/devices/device.hpp"
#include "core/project_model.hpp"
#include "core/spsc_queue.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <numbers>

namespace baccan::drums {

// NOLINTBEGIN(readability-identifier-naming)
enum DrumParamId : std::uint8_t {
    kKickPitch   = 0,
    kKickDecay   = 1,
    kKickPunch   = 2,
    kKickLevel   = 3,
    kSnareTune   = 4,
    kSnareDecay  = 5,
    kSnareSnappy = 6,
    kSnareLevel  = 7,
    kClapLevel   = 8,
    kHatDecay    = 9,
    kHatTone     = 10,
    kHatLevel    = 11,
    kCymbalLevel = 12,
    kTomTune     = 13,
    kTomDecay    = 14,
    kTomLevel    = 15,
    kPercLevel   = 16,
    kDrive       = 17,
    kMasterTone  = 18,
    kMasterGain  = 19,
    kKitParamCount = 20, ///< synth voice parameters (ids 0..19): what a factory kit sets
    kParamCount  = 84,   ///< plus 4 sample playback parameters for each of the 16 pads
};
// NOLINTEND(readability-identifier-naming)

inline constexpr std::uint32_t kDrumPadCount = 16;

/// Sample playback parameters of one pad (used only while the pad holds a sample). Parameter id =
/// `pad_param_id(pad, which)`.
enum class PadParam : std::uint8_t {
    Gain  = 0, ///< -24 .. +24 dB (0.5 = 0 dB)
    Tune  = 1, ///< -24 .. +24 semitones (0.5 = original pitch)
    Start = 2, ///< start position, 0 .. 100 % of the sample
    Decay = 3, ///< fade-out time 10 ms .. 8 s; 1.0 = the whole sample ("Full")
};
inline constexpr std::uint32_t kPadParamsPerPad = 4;
static_assert(kParamCount == kKitParamCount + kDrumPadCount * kPadParamsPerPad);

[[nodiscard]] constexpr std::uint32_t pad_param_id(std::uint32_t pad, PadParam which) noexcept {
    return static_cast<std::uint32_t>(kKitParamCount) + pad * kPadParamsPerPad +
           static_cast<std::uint32_t>(which);
}

struct DrumParamDescriptor {
    std::uint32_t id{};
    const char*   name{""};
    const char*   unit{""};
    float         default_norm{0.0F};
    const char*   group{"General"};
    std::int16_t  pad{-1}; ///< pad a sample playback parameter belongs to, -1 for the others
};

// One literal per name so that the table stays constexpr; the names follow `pad_name()`.
#define BACCAN_DRUM_PAD_PARAMS(index, label)                                                        \
    {pad_param_id(index, PadParam::Gain), label " Sample Gain", "dB", 0.5F, "PAD SAMPLE: " label,   \
     index},                                                                                        \
    {pad_param_id(index, PadParam::Tune), label " Sample Tune", "st", 0.5F, "PAD SAMPLE: " label,   \
     index},                                                                                        \
    {pad_param_id(index, PadParam::Start), label " Sample Start", "%", 0.0F,                        \
     "PAD SAMPLE: " label, index},                                                                  \
    {pad_param_id(index, PadParam::Decay), label " Sample Decay", "ms", 1.0F,                       \
     "PAD SAMPLE: " label, index}

inline constexpr std::array<DrumParamDescriptor, kParamCount> kDrumParamDescriptors{{
    {kKickPitch,   "Kick Pitch",   "Hz", 0.30F, "KICK"},
    {kKickDecay,   "Kick Decay",   "ms", 0.42F, "KICK"},
    {kKickPunch,   "Kick Punch",   "%",  0.65F, "KICK"},
    {kKickLevel,   "Kick Level",   "%",  0.85F, "KICK"},
    {kSnareTune,   "Snare Tune",   "Hz", 0.45F, "SNARE & CLAP"},
    {kSnareDecay,  "Snare Decay",  "ms", 0.40F, "SNARE & CLAP"},
    {kSnareSnappy, "Snare Snappy", "%",  0.70F, "SNARE & CLAP"},
    {kSnareLevel,  "Snare Level",  "%",  0.80F, "SNARE & CLAP"},
    {kClapLevel,   "Clap Level",   "%",  0.75F, "SNARE & CLAP"},
    {kHatDecay,    "Hat Decay",    "ms", 0.35F, "HATS & CYMBALS"},
    {kHatTone,     "Hat Tone",     "%",  0.65F, "HATS & CYMBALS"},
    {kHatLevel,    "Hat Level",    "%",  0.75F, "HATS & CYMBALS"},
    {kCymbalLevel, "Cymbal Level", "%",  0.70F, "HATS & CYMBALS"},
    {kTomTune,     "Tom Tune",     "Hz", 0.45F, "TOMS & PERC"},
    {kTomDecay,    "Tom Decay",    "ms", 0.45F, "TOMS & PERC"},
    {kTomLevel,    "Tom Level",    "%",  0.75F, "TOMS & PERC"},
    {kPercLevel,   "Perc Level",   "%",  0.75F, "TOMS & PERC"},
    {kDrive,       "Drive",        "%",  0.15F, "MASTER"},
    {kMasterTone,  "Master Tone",  "Hz", 0.85F, "MASTER"},
    {kMasterGain,  "Master Gain",  "dB", 0.75F, "MASTER"},
    BACCAN_DRUM_PAD_PARAMS(0, "Kick"),
    BACCAN_DRUM_PAD_PARAMS(1, "Rimshot"),
    BACCAN_DRUM_PAD_PARAMS(2, "Analog Snare"),
    BACCAN_DRUM_PAD_PARAMS(3, "Hand Clap"),
    BACCAN_DRUM_PAD_PARAMS(4, "Electric Snare"),
    BACCAN_DRUM_PAD_PARAMS(5, "Low Tom"),
    BACCAN_DRUM_PAD_PARAMS(6, "Closed Hat"),
    BACCAN_DRUM_PAD_PARAMS(7, "Mid Tom"),
    BACCAN_DRUM_PAD_PARAMS(8, "Pedal Hat"),
    BACCAN_DRUM_PAD_PARAMS(9, "High Tom"),
    BACCAN_DRUM_PAD_PARAMS(10, "Open Hat"),
    BACCAN_DRUM_PAD_PARAMS(11, "Crash Cymbal"),
    BACCAN_DRUM_PAD_PARAMS(12, "Ride Cymbal"),
    BACCAN_DRUM_PAD_PARAMS(13, "Cowbell"),
    BACCAN_DRUM_PAD_PARAMS(14, "Conga"),
    BACCAN_DRUM_PAD_PARAMS(15, "Shaker"),
}};

#undef BACCAN_DRUM_PAD_PARAMS

struct DrumKitPreset {
    const char*                     name{""};
    std::array<float, kKitParamCount> values{}; ///< pad sample parameters are left alone
};

inline constexpr std::array<DrumKitPreset, 4> kDrumFactoryKits{{
    {
        "Classic 808 Analog",
        {0.24F, 0.55F, 0.55F, 0.88F, 0.38F, 0.42F, 0.68F, 0.80F, 0.78F, 0.35F,
         0.58F, 0.74F, 0.68F, 0.38F, 0.48F, 0.76F, 0.78F, 0.12F, 0.82F, 0.75F},
    },
    {
        "Punchy 909 Club",
        {0.42F, 0.34F, 0.85F, 0.92F, 0.56F, 0.36F, 0.82F, 0.86F, 0.85F, 0.40F,
         0.78F, 0.82F, 0.76F, 0.52F, 0.40F, 0.80F, 0.74F, 0.25F, 0.92F, 0.78F},
    },
    {
        "Lo-Fi Dusty Kit",
        {0.28F, 0.36F, 0.45F, 0.84F, 0.32F, 0.30F, 0.52F, 0.76F, 0.70F, 0.28F,
         0.42F, 0.68F, 0.60F, 0.34F, 0.36F, 0.72F, 0.70F, 0.40F, 0.55F, 0.76F},
    },
    {
        "Industrial Crunch",
        {0.35F, 0.48F, 0.95F, 0.95F, 0.62F, 0.54F, 0.95F, 0.90F, 0.88F, 0.48F,
         0.90F, 0.84F, 0.82F, 0.58F, 0.52F, 0.82F, 0.85F, 0.78F, 0.88F, 0.80F},
    },
}};

/// Baccan 16-Pad Drum Machine & Sampler (`baccan.drums`).
///
/// 16 polyphonic synthesized drum voices mapped to GM MIDI notes 36..51 (with modulo
/// wrapping for all other MIDI keys), optional per-pad sample slots (a pad that holds a sample
/// plays it instead of its synth voice), closed/pedal hi-hat choking of open hi-hat, master Drive
/// soft-clipper, 1-pole Master Tone filter, and 4 factory drum kits. Samples go through the group
/// level of their pad and through the master section, like the synth voices.
///
/// Sample slots are safe to change while the device is processing: `set_sample_slot()` publishes an
/// immutable holder through an atomic pointer, the audio thread adopts it at the start of the next
/// block (stopping the voices that played the old audio) and hands the old holder back through a
/// lock-free queue, which a non-real-time thread empties. The audio thread never allocates, frees or
/// locks.
class BaccanDrums final : public baccan::audio::AudioDevice {
public:
    static constexpr std::size_t  kNumPads     = kDrumPadCount;
    static constexpr std::size_t  kMaxVoices   = 16;
    static constexpr std::uint8_t kBaseMidiKey = 36;

    BaccanDrums() noexcept {
        for (std::uint32_t i = 0; i < kParamCount; ++i) {
            params_[i].store(kDrumParamDescriptors[i].default_norm, std::memory_order_relaxed);
        }
        activate(48000.0, 1024);
    }

    ~BaccanDrums() override {
        collect_retired_samples();
        for (std::size_t pad = 0; pad < kNumPads; ++pad) {
            delete pending_[pad].exchange(nullptr, std::memory_order_acq_rel);
            delete active_[pad];
        }
    }

    [[nodiscard]] const char* id() const noexcept override { return "baccan.drums"; }
    [[nodiscard]] const char* name() const noexcept override { return "Baccan Drum Machine"; }
    [[nodiscard]] baccan::audio::DeviceKind kind() const noexcept override {
        return baccan::audio::DeviceKind::Instrument;
    }

    void activate(double sample_rate, std::uint32_t /*max_frames*/) noexcept override {
        sample_rate_ = (sample_rate > 1000.0) ? sample_rate : 48000.0;
        gain_smoother_.set_sample_rate(sample_rate_, 6.0F);
        gain_smoother_.reset(params_[kMasterGain].load(std::memory_order_relaxed));
        reset();
    }

    void reset() noexcept override {
        for (Voice& v : voices_) {
            v = Voice{};
        }
        master_lp_l_ = 0.0F;
        master_lp_r_ = 0.0F;
    }

    [[nodiscard]] std::uint32_t param_count() const noexcept override { return kParamCount; }

    [[nodiscard]] baccan::audio::ParamInfo param_info(std::uint32_t index) const noexcept override {
        if (index < kParamCount) {
            const auto& d = kDrumParamDescriptors[index];
            return baccan::audio::ParamInfo{d.id, d.name, d.unit, d.default_norm, d.group, d.pad};
        }
        return {};
    }

    [[nodiscard]] float get_param_normalized(std::uint32_t param_id) const noexcept override {
        if (param_id < kParamCount) {
            return params_[param_id].load(std::memory_order_acquire);
        }
        return 0.0F;
    }

    void set_param_normalized(std::uint32_t param_id, float value) noexcept override {
        if (param_id < kParamCount) {
            params_[param_id].store(std::clamp(value, 0.0F, 1.0F), std::memory_order_release);
        }
    }

    void format_param(std::uint32_t param_id, float normalized, char* buf,
                      std::size_t buf_size) const noexcept override {
        if (buf == nullptr || buf_size == 0U) {
            return;
        }
        const float n = std::clamp(normalized, 0.0F, 1.0F);
        switch (param_id) {
        case kKickPitch:
            std::snprintf(buf, buf_size, "%.1f Hz", static_cast<double>(map_kick_pitch_hz(n)));
            break;
        case kKickDecay:
            std::snprintf(buf, buf_size, "%.0f ms", static_cast<double>(map_decay_ms(n, 80.0F, 1200.0F)));
            break;
        case kSnareTune:
            std::snprintf(buf, buf_size, "%.0f Hz", static_cast<double>(map_snare_tune_hz(n)));
            break;
        case kSnareDecay:
            std::snprintf(buf, buf_size, "%.0f ms", static_cast<double>(map_decay_ms(n, 50.0F, 700.0F)));
            break;
        case kHatDecay:
            std::snprintf(buf, buf_size, "%.0f ms", static_cast<double>(map_decay_ms(n, 20.0F, 800.0F)));
            break;
        case kTomTune:
            std::snprintf(buf, buf_size, "%.0f Hz", static_cast<double>(map_tom_tune_hz(n)));
            break;
        case kTomDecay:
            std::snprintf(buf, buf_size, "%.0f ms", static_cast<double>(map_decay_ms(n, 60.0F, 800.0F)));
            break;
        case kMasterTone:
            std::snprintf(buf, buf_size, "%.0f Hz", static_cast<double>(map_master_tone_hz(n)));
            break;
        case kMasterGain:
            std::snprintf(buf, buf_size, "%+.1f dB", static_cast<double>(map_master_gain_db(n)));
            break;
        default:
            if (param_id >= kKitParamCount && param_id < kParamCount) {
                format_pad_param(static_cast<PadParam>((param_id - kKitParamCount) % kPadParamsPerPad),
                                 n, buf, buf_size);
            } else {
                std::snprintf(buf, buf_size, "%.0f %%", static_cast<double>(n * 100.0F));
            }
            break;
        }
    }

    [[nodiscard]] std::uint32_t preset_count() const noexcept override {
        return static_cast<std::uint32_t>(kDrumFactoryKits.size());
    }

    [[nodiscard]] const char* preset_name(std::uint32_t index) const noexcept override {
        if (index < kDrumFactoryKits.size()) {
            return kDrumFactoryKits[index].name;
        }
        return "";
    }

    bool load_preset(std::uint32_t index) noexcept override {
        if (index >= kDrumFactoryKits.size()) {
            return false;
        }
        const auto& kit = kDrumFactoryKits[index];
        for (std::uint32_t i = 0; i < kKitParamCount; ++i) {
            set_param_normalized(i, kit.values[i]);
        }
        return true;
    }

    // ---- Pad samples (host sample slots) --------------------------------------------------------
    [[nodiscard]] std::uint32_t sample_slot_count() const noexcept override { return kDrumPadCount; }

    [[nodiscard]] const char* sample_slot_name(std::uint32_t slot) const noexcept override {
        return slot < kNumPads ? pad_name(static_cast<std::uint8_t>(slot)) : "";
    }

    [[nodiscard]] std::uint8_t sample_slot_key(std::uint32_t slot) const noexcept override {
        return static_cast<std::uint8_t>(kBaseMidiKey + (slot < kNumPads ? slot : 0U));
    }

    /// Non-RT (one thread at a time): assigns the audio of a pad, or clears it with a null or empty
    /// buffer (the synth voice plays again). Safe while `process()` runs on the audio thread, and a
    /// no-op when the pad already holds `buffer`.
    void set_sample_slot(std::uint32_t slot,
                         std::shared_ptr<const core::AudioClipBuffer> buffer) override {
        if (slot >= kNumPads) {
            return;
        }
        collect_retired_samples();
        if (buffer != nullptr && buffer->frame_count() == 0U) {
            buffer.reset();
        }
        if (buffer == published_[slot]) {
            return;
        }
        published_[slot] = buffer;
        auto* next = new PadHolder{std::move(buffer)};
        // A holder still pending was never seen by the audio thread: it is ours to delete.
        delete pending_[slot].exchange(next, std::memory_order_acq_rel);
    }

    /// Non-RT: the audio last assigned to a pad (null = synth voice).
    [[nodiscard]] std::shared_ptr<const core::AudioClipBuffer> sample_slot(
        std::uint32_t slot) const noexcept override {
        return slot < kNumPads ? published_[slot] : nullptr;
    }

    /// Non-RT: frees the holders the audio thread has let go of (also done by `set_sample_slot`).
    void collect_retired_samples() noexcept {
        PadHolder* holder = nullptr;
        while (retired_.try_pop(holder)) {
            delete holder;
        }
    }

    [[nodiscard]] static constexpr const char* pad_name(std::uint8_t pad_index) noexcept {
        constexpr std::array<const char*, kNumPads> kNames{{
            "Kick",
            "Rimshot",
            "Analog Snare",
            "Hand Clap",
            "Electric Snare",
            "Low Tom",
            "Closed Hat",
            "Mid Tom",
            "Pedal Hat",
            "High Tom",
            "Open Hat",
            "Crash Cymbal",
            "Ride Cymbal",
            "Cowbell",
            "Conga",
            "Shaker",
        }};
        return (pad_index < kNumPads) ? kNames[pad_index] : "";
    }

    [[nodiscard]] static constexpr std::uint8_t midi_key_to_pad(std::uint8_t key) noexcept {
        int rel = (static_cast<int>(key) - static_cast<int>(kBaseMidiKey)) %
                  static_cast<int>(kNumPads);
        if (rel < 0) {
            rel += static_cast<int>(kNumPads);
        }
        return static_cast<std::uint8_t>(rel);
    }

    [[nodiscard]] std::size_t active_voice_count() const noexcept {
        std::size_t count = 0;
        for (const Voice& v : voices_) {
            if (v.active) {
                ++count;
            }
        }
        return count;
    }

    void process(const baccan::audio::ProcessContext& ctx) noexcept override {
        if (ctx.out_l == nullptr || ctx.out_r == nullptr || ctx.nframes == 0U) {
            return;
        }

        const auto sr = static_cast<float>(
            (ctx.sample_rate > 1000.0) ? ctx.sample_rate : sample_rate_);
        const float dt = 1.0F / sr;

        adopt_pending_samples_rt();

        std::array<PadPlayback, kNumPads> pad_play;
        for (std::uint32_t pad = 0; pad < kDrumPadCount; ++pad) {
            const auto value = [this, pad](PadParam which) noexcept {
                return params_[pad_param_id(pad, which)].load(std::memory_order_relaxed);
            };
            PadPlayback& pp = pad_play[pad];
            pp.gain = db_to_linear(map_pad_gain_db(value(PadParam::Gain)));
            pp.rate = std::pow(2.0F, map_pad_tune_st(value(PadParam::Tune)) / 12.0F);
            const float decay = value(PadParam::Decay);
            // time to fall by 60 dB
            pp.decay_coeff = decay >= kFullDecay
                                 ? 1.0F
                                 : std::exp((-6.9077553F * dt) / (map_pad_decay_ms(decay) * 0.001F));
        }

        const float kick_pitch_hz = map_kick_pitch_hz(params_[kKickPitch].load(std::memory_order_relaxed));
        const float kick_decay_s  = map_decay_ms(params_[kKickDecay].load(std::memory_order_relaxed), 80.0F, 1200.0F) * 0.001F;
        const float kick_punch    = params_[kKickPunch].load(std::memory_order_relaxed);
        const float kick_level    = params_[kKickLevel].load(std::memory_order_relaxed) * 1.15F;

        const float snare_tune_hz = map_snare_tune_hz(params_[kSnareTune].load(std::memory_order_relaxed));
        const float snare_decay_s = map_decay_ms(params_[kSnareDecay].load(std::memory_order_relaxed), 50.0F, 700.0F) * 0.001F;
        const float snare_snappy  = params_[kSnareSnappy].load(std::memory_order_relaxed);
        const float snare_level   = params_[kSnareLevel].load(std::memory_order_relaxed);
        const float clap_level    = params_[kClapLevel].load(std::memory_order_relaxed);

        const float hat_decay_s   = map_decay_ms(params_[kHatDecay].load(std::memory_order_relaxed), 20.0F, 800.0F) * 0.001F;
        const float hat_tone      = params_[kHatTone].load(std::memory_order_relaxed);
        const float hat_level     = params_[kHatLevel].load(std::memory_order_relaxed);
        const float cymbal_level  = params_[kCymbalLevel].load(std::memory_order_relaxed);

        const float tom_tune_hz   = map_tom_tune_hz(params_[kTomTune].load(std::memory_order_relaxed));
        const float tom_decay_s   = map_decay_ms(params_[kTomDecay].load(std::memory_order_relaxed), 60.0F, 800.0F) * 0.001F;
        const float tom_level     = params_[kTomLevel].load(std::memory_order_relaxed);
        const float perc_level    = params_[kPercLevel].load(std::memory_order_relaxed);

        const float drive         = params_[kDrive].load(std::memory_order_relaxed);
        const float tone_hz       = std::clamp(
            map_master_tone_hz(params_[kMasterTone].load(std::memory_order_relaxed)),
            200.0F,
            sr * 0.45F);
        gain_smoother_.set_target(params_[kMasterGain].load(std::memory_order_relaxed));

        const float drive_gain    = 1.0F + drive * 6.0F;
        const float drive_norm    = (drive > 0.001F) ? (1.0F / std::tanh(drive_gain)) : 1.0F;
        const float tone_coeff    = 1.0F - std::exp((-kTwoPi * tone_hz) * dt);
        const float choke_coeff   = std::exp(-dt / 0.0025F);

        const SynthParams synth_p{
            kick_pitch_hz, kick_decay_s, kick_punch,
            snare_tune_hz, snare_decay_s, snare_snappy,
            hat_decay_s, hat_tone,
            tom_tune_hz, tom_decay_s,
            sr, dt, choke_coeff,
        };
        const float gain_coeff = 1.0F - std::exp(-dt / 0.004F);

        std::uint32_t event_idx = 0;
        for (std::uint32_t frame = 0; frame < ctx.nframes; ++frame) {
            while (event_idx < ctx.note_event_count &&
                   ctx.note_events[event_idx].sample_offset <= frame) {
                handle_note_event(ctx.note_events[event_idx]);
                ++event_idx;
            }

            float mix_l = 0.0F;
            float mix_r = 0.0F;

            for (Voice& v : voices_) {
                if (!v.active) {
                    continue;
                }

                const float level = group_level_for_pad(
                    v.pad, kick_level, snare_level, clap_level,
                    hat_level, cymbal_level, tom_level, perc_level);

                float sig_l = 0.0F;
                float sig_r = 0.0F;

                if (v.sample_ptr != nullptr) {
                    render_sample_voice(v, synth_p, pad_play[v.pad], gain_coeff, sig_l, sig_r);
                } else {
                    const float mono = render_synth_voice(v, synth_p);
                    const float pan  = kPadPan[v.pad];
                    const float g_l  = std::sqrt(0.5F * (1.0F - pan));
                    const float g_r  = std::sqrt(0.5F * (1.0F + pan));
                    sig_l = mono * g_l;
                    sig_r = mono * g_r;
                }

                const float amp = v.velocity * level;
                mix_l += sig_l * amp;
                mix_r += sig_r * amp;
            }

            if (drive > 0.001F) {
                mix_l = std::tanh(mix_l * drive_gain) * drive_norm;
                mix_r = std::tanh(mix_r * drive_gain) * drive_norm;
            }

            master_lp_l_ += tone_coeff * (mix_l - master_lp_l_);
            master_lp_r_ += tone_coeff * (mix_r - master_lp_r_);

            const float out_gain = db_to_linear(map_master_gain_db(gain_smoother_.next()));
            ctx.out_l[frame] = master_lp_l_ * out_gain;
            ctx.out_r[frame] = master_lp_r_ * out_gain;
        }

        while (event_idx < ctx.note_event_count) {
            handle_note_event(ctx.note_events[event_idx]);
            ++event_idx;
        }
    }

private:
    static constexpr float kTwoPi = 2.0F * std::numbers::pi_v<float>;

    static constexpr std::array<float, kNumPads> kPadPan{{
        0.0F,    // 0: Kick (center)
        -0.12F,  // 1: Rimshot
        0.0F,    // 2: Analog Snare (center)
        0.05F,   // 3: Hand Clap
        0.04F,   // 4: Electric Snare
        -0.30F,  // 5: Low Tom
        0.18F,   // 6: Closed Hat
        0.0F,    // 7: Mid Tom
        0.16F,   // 8: Pedal Hat
        0.30F,   // 9: High Tom
        0.22F,   // 10: Open Hat
        -0.35F,  // 11: Crash Cymbal
        0.35F,   // 12: Ride Cymbal
        -0.20F,  // 13: Cowbell
        0.24F,   // 14: Conga
        -0.28F,  // 15: Shaker
    }};

    struct Voice {
        bool                              active{false};
        bool                              choking{false};
        std::uint8_t                      pad{0};
        std::uint8_t                      key{0};
        float                             velocity{0.0F};
        std::uint64_t                     start_order{0};
        std::array<float, 6>              phases{};
        float                             amp_env{0.0F};
        float                             pitch_env{0.0F};
        float                             click_env{0.0F};
        float                             elapsed_sec{0.0F};
        float                             hp_prev_in{0.0F};
        float                             hp_state{0.0F};
        float                             lp_state{0.0F};
        float                             bp_ic1{0.0F};
        float                             bp_ic2{0.0F};
        const core::AudioClipBuffer*      sample_ptr{nullptr};
        double                            sample_pos{0.0};
        double                            sample_step{1.0};   ///< source frames per output frame, untuned
        float                             sample_env{1.0F};   ///< pad decay envelope
        float                             sample_gain{-1.0F}; ///< smoothed pad gain (< 0 = not set)
        float                             sample_fade{1.0F};  ///< short fade-in after a start offset
    };

    /// Immutable once published: what one pad plays.
    struct PadHolder {
        std::shared_ptr<const core::AudioClipBuffer> buffer;
    };

    /// Per-block sample playback settings of one pad.
    struct PadPlayback {
        float gain{1.0F};
        float rate{1.0F};
        float decay_coeff{1.0F};
    };

    static constexpr float kFullDecay = 0.999F;

    struct SynthParams {
        float kick_pitch_hz{57.0F};
        float kick_decay_s{0.28F};
        float kick_punch{0.65F};
        float snare_tune_hz{228.0F};
        float snare_decay_s{0.15F};
        float snare_snappy{0.70F};
        float hat_decay_s{0.12F};
        float hat_tone{0.65F};
        float tom_tune_hz{123.0F};
        float tom_decay_s{0.21F};
        float sr{48000.0F};
        float dt{1.0F / 48000.0F};
        float choke_coeff{0.99F};
    };

    [[nodiscard]] static float map_kick_pitch_hz(float norm) noexcept {
        return 30.0F + 90.0F * std::clamp(norm, 0.0F, 1.0F);
    }

    [[nodiscard]] static float map_snare_tune_hz(float norm) noexcept {
        return 120.0F + 240.0F * std::clamp(norm, 0.0F, 1.0F);
    }

    [[nodiscard]] static float map_tom_tune_hz(float norm) noexcept {
        return 60.0F + 140.0F * std::clamp(norm, 0.0F, 1.0F);
    }

    [[nodiscard]] static float map_decay_ms(float norm, float min_ms, float max_ms) noexcept {
        const float n = std::clamp(norm, 0.0F, 1.0F);
        return min_ms + (max_ms - min_ms) * (n * n);
    }

    [[nodiscard]] static float map_master_tone_hz(float norm) noexcept {
        return 500.0F * std::pow(36.0F, std::clamp(norm, 0.0F, 1.0F));
    }

    [[nodiscard]] static float map_master_gain_db(float norm) noexcept {
        return -24.0F + 32.0F * std::clamp(norm, 0.0F, 1.0F);
    }

    [[nodiscard]] static float map_pad_gain_db(float norm) noexcept {
        return -24.0F + 48.0F * std::clamp(norm, 0.0F, 1.0F);
    }

    [[nodiscard]] static float map_pad_tune_st(float norm) noexcept {
        return -24.0F + 48.0F * std::clamp(norm, 0.0F, 1.0F);
    }

    [[nodiscard]] static float map_pad_decay_ms(float norm) noexcept {
        return 10.0F * std::pow(800.0F, std::clamp(norm, 0.0F, 1.0F));
    }

    static void format_pad_param(PadParam which, float n, char* buf, std::size_t buf_size) noexcept {
        switch (which) {
        case PadParam::Gain:
            std::snprintf(buf, buf_size, "%+.1f dB", static_cast<double>(map_pad_gain_db(n)));
            break;
        case PadParam::Tune:
            std::snprintf(buf, buf_size, "%+.2f st", static_cast<double>(map_pad_tune_st(n)));
            break;
        case PadParam::Start:
            std::snprintf(buf, buf_size, "%.1f %%", static_cast<double>(n * 100.0F));
            break;
        case PadParam::Decay:
            if (n >= kFullDecay) {
                std::snprintf(buf, buf_size, "%s", "Full");
            } else {
                std::snprintf(buf, buf_size, "%.0f ms", static_cast<double>(map_pad_decay_ms(n)));
            }
            break;
        }
    }

    [[nodiscard]] static float db_to_linear(float db) noexcept {
        return std::pow(10.0F, db * 0.05F);
    }

    [[nodiscard]] static float group_level_for_pad(
        std::uint8_t pad,
        float kick_level,
        float snare_level,
        float clap_level,
        float hat_level,
        float cymbal_level,
        float tom_level,
        float perc_level) noexcept {
        switch (pad) {
        case 0:
            return kick_level;
        case 2:
        case 4:
            return snare_level;
        case 3:
            return clap_level;
        case 5:
        case 7:
        case 9:
            return tom_level;
        case 6:
        case 8:
        case 10:
            return hat_level;
        case 11:
        case 12:
            return cymbal_level;
        default:
            return perc_level;
        }
    }

    [[nodiscard]] float next_noise_sample() noexcept {
        std::uint32_t x = noise_state_;
        x ^= x << 13U;
        x ^= x >> 17U;
        x ^= x << 5U;
        noise_state_ = x;
        return static_cast<float>(static_cast<std::int32_t>(x)) * 4.65661287e-10F;
    }

    static float advance_phase(float& phase, float freq_hz, float dt) noexcept {
        phase += freq_hz * dt;
        if (phase >= 1.0F) {
            phase -= std::floor(phase);
        }
        return phase;
    }

    static float one_pole_hp(Voice& v, float x, float cutoff_hz, float dt) noexcept {
        const float rc    = 1.0F / (kTwoPi * cutoff_hz);
        const float alpha = rc / (rc + dt);
        v.hp_state        = alpha * (v.hp_state + x - v.hp_prev_in);
        v.hp_prev_in      = x;
        return v.hp_state;
    }

    static float svf_bandpass(Voice& v, float x, float cutoff_hz, float q, float sr) noexcept {
        const float fc = std::clamp(cutoff_hz, 40.0F, sr * 0.42F);
        const float g  = std::tan(std::numbers::pi_v<float> * (fc / sr));
        const float k  = 1.0F / std::max(q, 0.5F);
        const float a1 = 1.0F / (1.0F + g * (g + k));
        const float a2 = g * a1;
        const float v3 = x - v.bp_ic2;
        const float v1 = a1 * v.bp_ic1 + a2 * v3;
        const float v2 = v.bp_ic2 + a2 * v.bp_ic1 + g * a2 * v3;
        v.bp_ic1       = 2.0F * v1 - v.bp_ic1;
        v.bp_ic2       = 2.0F * v2 - v.bp_ic2;
        return v1;
    }

    float render_metallic_bank(Voice& v, float tone_scale, float dt) noexcept {
        constexpr std::array<float, 6> kMetallicFreqs{{
            205.3F, 304.4F, 369.6F, 522.7F, 540.0F, 800.0F,
        }};
        float sum = 0.0F;
        for (std::size_t i = 0; i < kMetallicFreqs.size(); ++i) {
            const float p = advance_phase(v.phases[i], kMetallicFreqs[i] * tone_scale, dt);
            sum += (p < 0.5F) ? 1.0F : -1.0F;
        }
        return sum * (1.0F / 6.0F);
    }

    void handle_note_event(const baccan::audio::NoteEvent& ev) noexcept {
        switch (ev.type) {
        case baccan::audio::NoteEventType::NoteOn:
            if (ev.velocity > 0.0F) {
                trigger_pad(midi_key_to_pad(ev.key), ev.key, std::clamp(ev.velocity, 0.01F, 1.0F));
            }
            break;
        case baccan::audio::NoteEventType::NoteOff:
            // One-shot drum hits ring out according to their decay envelopes.
            break;
        case baccan::audio::NoteEventType::AllNotesOff:
            for (Voice& v : voices_) {
                v.active = false;
            }
            break;
        case baccan::audio::NoteEventType::PitchBend:
        case baccan::audio::NoteEventType::ControlChange:
        case baccan::audio::NoteEventType::NoteTuning:
        case baccan::audio::NoteEventType::ChannelPressure:
            break; // drum pads have no pitch, tuning, pressure or sustain controllers
        }
    }

    void trigger_pad(std::uint8_t pad, std::uint8_t key, float velocity) noexcept {
        if (pad == 6U || pad == 8U) {
            for (Voice& v : voices_) {
                if (v.active && v.pad == 10U) {
                    v.choking = true;
                }
            }
        }

        Voice* slot = nullptr;
        for (Voice& v : voices_) {
            if (!v.active) {
                slot = &v;
                break;
            }
        }
        if (slot == nullptr) {
            slot = voices_.data();
            for (Voice& v : voices_) {
                if (v.start_order < slot->start_order) {
                    slot = &v;
                }
            }
        }

        *slot             = Voice{};
        slot->active      = true;
        slot->pad         = pad;
        slot->key         = key;
        slot->velocity    = velocity;
        slot->start_order = ++voice_counter_;
        slot->amp_env     = 1.0F;
        slot->pitch_env   = 1.0F;
        slot->click_env   = 1.0F;

        const core::AudioClipBuffer* buf =
            active_[pad] != nullptr ? active_[pad]->buffer.get() : nullptr;
        if (buf != nullptr && buf->frame_count() > 0U) {
            slot->sample_ptr  = buf;
            const double b_sr = (buf->sample_rate > 0U) ? static_cast<double>(buf->sample_rate) : 48000.0;
            slot->sample_step = b_sr / sample_rate_;
            const float start = std::clamp(
                params_[pad_param_id(pad, PadParam::Start)].load(std::memory_order_relaxed), 0.0F, 1.0F);
            if (start > 0.0F) {
                const auto last = static_cast<double>(buf->frame_count() - 1U);
                slot->sample_pos =
                    std::min(std::floor(static_cast<double>(start) * static_cast<double>(buf->frame_count())), last);
                slot->sample_fade = 0.0F;
            }
        }
    }

    /// RT: takes the sample slots published since the last block.
    void adopt_pending_samples_rt() noexcept {
        for (std::size_t pad = 0; pad < kNumPads; ++pad) {
            if (pending_[pad].load(std::memory_order_relaxed) == nullptr) {
                continue;
            }
            if (retired_.size_approx() >= retired_.capacity()) {
                break; // nowhere to hand the old holder: keep playing it, adopt in a later block
            }
            PadHolder* next = pending_[pad].exchange(nullptr, std::memory_order_acq_rel);
            if (next == nullptr) {
                continue;
            }
            for (Voice& v : voices_) {
                if (v.pad == pad && v.sample_ptr != nullptr && v.sample_ptr != next->buffer.get()) {
                    v = Voice{}; // it was reading audio that is about to be released
                }
            }
            PadHolder* old = active_[pad];
            active_[pad]   = next;
            if (old != nullptr) {
                (void)retired_.try_push(old); // room checked above; this thread is the only producer
            }
        }
    }

    static void render_sample_voice(Voice& v, const SynthParams& p, const PadPlayback& pad,
                                    float gain_coeff, float& out_l, float& out_r) noexcept {
        const std::size_t frames = v.sample_ptr->frame_count();
        if (frames == 0U || v.sample_pos >= static_cast<double>(frames)) {
            v.active = false;
            return;
        }
        const auto i0         = static_cast<std::size_t>(v.sample_pos);
        const std::size_t i1  = (i0 + 1U < frames) ? (i0 + 1U) : i0;
        const auto frac       = static_cast<float>(v.sample_pos - static_cast<double>(i0));
        const float l0        = v.sample_ptr->samples_l[i0];
        const float l1        = v.sample_ptr->samples_l[i1];
        const float r0        = v.sample_ptr->samples_r[i0];
        const float r1        = v.sample_ptr->samples_r[i1];

        v.sample_gain = v.sample_gain < 0.0F ? pad.gain
                                             : v.sample_gain + gain_coeff * (pad.gain - v.sample_gain);
        const float level = v.sample_gain * v.sample_env * v.sample_fade;
        out_l = (l0 + frac * (l1 - l0)) * level;
        out_r = (r0 + frac * (r1 - r0)) * level;

        if (v.sample_fade < 1.0F) {
            v.sample_fade = std::min(1.0F, v.sample_fade + p.dt * 1000.0F); // 1 ms
        }
        if (pad.decay_coeff < 1.0F) {
            v.sample_env *= pad.decay_coeff;
            if (v.sample_env < 1.0e-4F) {
                v.active = false;
            }
        }
        if (v.choking) {
            out_l *= v.amp_env;
            out_r *= v.amp_env;
            v.amp_env *= p.choke_coeff;
            if (v.amp_env < 1.0e-4F) {
                v.active = false;
            }
        }

        v.sample_pos += v.sample_step * static_cast<double>(pad.rate);
        if (v.sample_pos >= static_cast<double>(frames)) {
            v.active = false;
        }
    }

    float render_synth_voice(Voice& v, const SynthParams& p) noexcept {
        v.elapsed_sec += p.dt;
        const float noise = next_noise_sample();
        float sample      = 0.0F;

        switch (v.pad) {
        case 0: { // Analog Kick
            const float freq = p.kick_pitch_hz * (1.0F + (1.5F + 4.0F * p.kick_punch) * v.pitch_env);
            const float ph   = advance_phase(v.phases[0], freq, p.dt);
            const float body = std::sin(ph * kTwoPi);
            const float c_ph = advance_phase(v.phases[1], 1650.0F, p.dt);
            const float click = (std::sin(c_ph * kTwoPi) + 0.35F * noise) * v.click_env * p.kick_punch * 0.65F;
            sample = std::tanh((body * 1.15F + click) * (1.0F + 0.5F * p.kick_punch)) * v.amp_env;
            v.pitch_env *= std::exp(-p.dt / (0.018F + 0.016F * p.kick_punch));
            v.click_env *= std::exp(-p.dt / 0.0028F);
            v.amp_env   *= std::exp(-p.dt / p.kick_decay_s);
            break;
        }
        case 1: { // Rimshot
            const float p1 = advance_phase(v.phases[0], 460.0F, p.dt);
            const float p2 = advance_phase(v.phases[1], 1680.0F, p.dt);
            const float t1 = 1.0F - 4.0F * std::abs(p1 - 0.5F);
            const float t2 = std::sin(p2 * kTwoPi);
            const float bp = svf_bandpass(v, noise, 1850.0F, 2.2F, p.sr);
            sample = (0.55F * t1 + 0.35F * t2 + 0.35F * bp * v.click_env) * v.amp_env;
            v.click_env *= std::exp(-p.dt / 0.004F);
            v.amp_env   *= std::exp(-p.dt / 0.022F);
            break;
        }
        case 2: { // Analog Snare
            const float f_body = p.snare_tune_hz * (1.0F + 0.65F * v.pitch_env);
            const float p1     = advance_phase(v.phases[0], f_body, p.dt);
            const float p2     = advance_phase(v.phases[1], f_body * 1.52F, p.dt);
            const float body   = (0.65F * std::sin(p1 * kTwoPi) + 0.35F * std::sin(p2 * kTwoPi)) * v.click_env;
            const float wires  = one_pole_hp(v, noise, 1200.0F + 1400.0F * p.snare_snappy, p.dt);
            sample = body * 0.70F + wires * (0.25F + 0.90F * p.snare_snappy) * v.amp_env;
            v.pitch_env *= std::exp(-p.dt / 0.015F);
            v.click_env *= std::exp(-p.dt / 0.055F);
            v.amp_env   *= std::exp(-p.dt / p.snare_decay_s);
            break;
        }
        case 3: { // Hand Clap (multi-burst filtered noise)
            float burst_env = 0.0F;
            if (v.elapsed_sec < 0.033F) {
                const float local = std::fmod(v.elapsed_sec, 0.011F);
                burst_env = std::exp(-local / 0.0038F);
            } else {
                burst_env = std::exp(-(v.elapsed_sec - 0.033F) / 0.165F);
            }
            const float bp = svf_bandpass(v, noise, 1150.0F, 1.8F, p.sr);
            sample    = bp * burst_env * 1.45F;
            v.amp_env = burst_env;
            break;
        }
        case 4: { // Electric Snare
            const float f_car  = p.snare_tune_hz * 1.15F * (1.0F + 0.85F * v.pitch_env);
            const float f_mod  = f_car * 1.98F;
            const float pm     = advance_phase(v.phases[1], f_mod, p.dt);
            const float pc     = advance_phase(v.phases[0], f_car, p.dt);
            const float fm     = std::sin(pc * kTwoPi + 1.4F * std::sin(pm * kTwoPi)) * v.click_env;
            const float wires  = one_pole_hp(v, noise, 1800.0F, p.dt) * (0.20F + 0.85F * p.snare_snappy);
            sample = (fm * 0.60F + wires * 0.80F) * v.amp_env;
            v.pitch_env *= std::exp(-p.dt / 0.018F);
            v.click_env *= std::exp(-p.dt / 0.075F);
            v.amp_env   *= std::exp(-p.dt / p.snare_decay_s);
            break;
        }
        case 5:
        case 7:
        case 9: { // Low / Mid / High Toms
            const float mult = (v.pad == 5U) ? 1.0F : ((v.pad == 7U) ? 1.48F : 2.10F);
            const float freq = p.tom_tune_hz * mult * (1.0F + 1.15F * v.pitch_env);
            const float ph   = advance_phase(v.phases[0], freq, p.dt);
            const float body = std::sin(ph * kTwoPi) + 0.12F * std::sin(ph * 2.0F * kTwoPi);
            sample = (body + 0.25F * noise * v.click_env) * v.amp_env * 0.85F;
            v.pitch_env *= std::exp(-p.dt / 0.036F);
            v.click_env *= std::exp(-p.dt / 0.004F);
            v.amp_env   *= std::exp(-p.dt / p.tom_decay_s);
            break;
        }
        case 6:
        case 8:
        case 10: { // Closed / Pedal / Open Hi-Hat
            const float tone_scale = 0.85F + 0.35F * p.hat_tone;
            const float metal      = render_metallic_bank(v, tone_scale, p.dt);
            const float raw        = 0.65F * metal + 0.35F * noise;
            const float hp_cutoff  = (v.pad == 8U ? 4200.0F : 5800.0F) + 4200.0F * p.hat_tone;
            const float hp         = one_pole_hp(v, raw, std::min(hp_cutoff, p.sr * 0.42F), p.dt);
            sample = hp * v.amp_env * 1.15F;

            const float tau = (v.pad == 6U) ? (p.hat_decay_s * 0.18F)
                                            : ((v.pad == 8U) ? (p.hat_decay_s * 0.32F)
                                                             : (p.hat_decay_s * 1.25F));
            v.amp_env *= v.choking ? p.choke_coeff : std::exp(-p.dt / std::max(tau, 0.008F));
            break;
        }
        case 11: { // Crash Cymbal
            const float metal = render_metallic_bank(v, 0.95F + 0.25F * p.hat_tone, p.dt);
            const float hp    = one_pole_hp(v, 0.50F * metal + 0.50F * noise, 3200.0F + 2500.0F * p.hat_tone, p.dt);
            sample = hp * v.amp_env * 0.95F;
            v.amp_env *= std::exp(-p.dt / 0.95F);
            break;
        }
        case 12: { // Ride Cymbal
            const float metal = render_metallic_bank(v, 1.12F + 0.20F * p.hat_tone, p.dt);
            const float bell  = std::sin(advance_phase(v.phases[0], 2420.0F, p.dt) * kTwoPi) * 0.35F +
                                std::sin(advance_phase(v.phases[1], 3870.0F, p.dt) * kTwoPi) * 0.25F;
            const float hp    = one_pole_hp(v, 0.55F * metal + 0.25F * noise, 4500.0F, p.dt);
            sample = (hp * v.amp_env + bell * v.click_env) * 0.85F;
            v.click_env *= std::exp(-p.dt / 0.16F);
            v.amp_env   *= std::exp(-p.dt / 0.55F);
            break;
        }
        case 13: { // Cowbell (dual square metallic)
            const float s1 = (advance_phase(v.phases[0], 540.0F, p.dt) < 0.5F) ? 1.0F : -1.0F;
            const float s2 = (advance_phase(v.phases[1], 800.0F, p.dt) < 0.5F) ? 1.0F : -1.0F;
            const float bp = svf_bandpass(v, 0.5F * (s1 + s2), 1150.0F, 2.5F, p.sr);
            sample = bp * (0.35F * v.click_env + 0.65F * v.amp_env) * 1.10F;
            v.click_env *= std::exp(-p.dt / 0.025F);
            v.amp_env   *= std::exp(-p.dt / 0.24F);
            break;
        }
        case 14: { // Conga
            const float freq = p.tom_tune_hz * 1.85F * (1.0F + 0.35F * v.pitch_env);
            const float ph   = advance_phase(v.phases[0], freq, p.dt);
            const float slap = svf_bandpass(v, noise, 1400.0F, 1.5F, p.sr) * v.click_env * 0.45F;
            sample = (std::sin(ph * kTwoPi) * 0.85F + slap) * v.amp_env;
            v.pitch_env *= std::exp(-p.dt / 0.022F);
            v.click_env *= std::exp(-p.dt / 0.008F);
            v.amp_env   *= std::exp(-p.dt / 0.18F);
            break;
        }
        case 15:
        default: { // Shaker / Perc
            const float attack = std::min(1.0F, v.elapsed_sec / 0.016F);
            const float hp     = one_pole_hp(v, noise, 4800.0F, p.dt);
            sample = hp * attack * v.amp_env * 0.90F;
            v.amp_env *= std::exp(-p.dt / 0.055F);
            break;
        }
        }

        if (v.amp_env < 1.0e-4F && v.elapsed_sec > 0.035F) {
            v.active = false;
        }
        return sample;
    }

    double                                                    sample_rate_{48000.0};
    std::uint64_t                                             voice_counter_{0};
    std::uint32_t                                             noise_state_{0x6D2B79F5U};
    float                                                     master_lp_l_{0.0F};
    float                                                     master_lp_r_{0.0F};
    std::array<Voice, kMaxVoices>                             voices_{};
    std::array<std::atomic<float>, kParamCount>               params_{};
    // Pad samples: `published_` is the non-RT view, `pending_` the hand-over, `active_` belongs to
    // the audio thread and `retired_` returns what it dropped.
    std::array<std::shared_ptr<const core::AudioClipBuffer>, kNumPads> published_{};
    std::array<std::atomic<PadHolder*>, kNumPads>             pending_{};
    std::array<PadHolder*, kNumPads>                          active_{};
    core::SpscQueue<PadHolder*, 64>                           retired_;
    baccan::audio::OnePoleSmoother                            gain_smoother_;
};

} // namespace baccan::drums
