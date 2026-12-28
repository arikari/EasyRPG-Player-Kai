/*
 * This file is part of EasyRPG Player.
 *
 * EasyRPG Player is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Player is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Player. If not, see <http://www.gnu.org/licenses/>.
 */

#include <array>
#include <algorithm>
#include <cmath>
#include "audio.h"
#include "audio_decoder_midi.h"
#include "midisequencer.h"
#include "output.h"
#include "utils.h"

using namespace std::chrono_literals;

constexpr int bytes_per_sample = sizeof(int16_t) * 2;

// ~1.5 ms of MIDI message resolution
#if EP_MIDI_FREQ <= 11025
constexpr int sample_divider = 4;
#elif EP_MIDI_FREQ <= 22050
constexpr int sample_divider = 2;
#else
constexpr int sample_divider = 1;
#endif
constexpr int samples_per_play = 64 / sample_divider;

static const uint8_t midi_set_reg_param_upper = 0x6;
static const uint8_t midi_control_volume = 0x7;
static const uint8_t midi_control_pan = 0xA;
static const uint8_t midi_event_control_change = 0xB;
static const uint8_t midi_set_reg_param_lower = 0x26;
static const uint8_t midi_control_all_sound_off = 0x78;
static const uint8_t midi_control_reset_all_controller = 0x79;
//static const uint8_t midi_control_all_note_off = 0x7B;
static const uint8_t midi_set_reg_param_number_lower = 0x64;
static const uint8_t midi_set_reg_param_number_upper = 0x65;

static uint32_t midimsg_make(uint8_t event_type, uint8_t channel, uint8_t value1, uint8_t value2) {
	uint32_t msg = 0;
	msg |= (((event_type << 4) & 0xF0) | (channel & 0x0F)) & 0x0000FF;
	msg |= (value1 << 8) & 0x00FF00;
	msg |= (value2 << 16) & 0xFF0000;
	return msg;
}

/*static uint32_t midimsg_all_note_off(uint8_t channel) {
	return midimsg_make(midi_event_control_change, channel, midi_control_all_note_off, 0);
}*/

static uint32_t midimsg_all_sound_off(uint8_t channel) {
	return midimsg_make(midi_event_control_change, channel, midi_control_all_sound_off, 0);
}

static uint32_t midimsg_volume(uint8_t channel, uint8_t volume) {
	return midimsg_make(midi_event_control_change, channel, midi_control_volume, volume);
}

static uint32_t midimsg_pan(uint8_t channel, uint8_t pan) {
	return midimsg_make(midi_event_control_change, channel, midi_control_pan, pan);
}

static uint32_t midimsg_reset_all_controller(uint8_t channel) {
	return midimsg_make(midi_event_control_change, channel, midi_control_reset_all_controller, 0);
}

static inline uint8_t midimsg_get_event_type(uint32_t msg) {
	return (msg & 0x0000F0) >> 4;
}

static inline uint8_t midimsg_get_channel(uint32_t msg) {
	return (msg & 0x00000F);
}

static inline uint8_t midimsg_get_value1(uint32_t msg) {
	return (msg & 0x00FF00) >> 8;
}

static inline uint8_t midimsg_get_value2(uint32_t msg) {
	return (msg & 0xFF0000) >> 16;
}

static bool midimsg_validate(uint32_t msg) {
	// Do some very basic sanity checks on the messages as
	// invalid messages can cause the underlying MIDI synth to crash.
	uint8_t event_type = midimsg_get_event_type(msg);
	//uint8_t channel = midimsg_get_channel(msg);
	uint8_t value1 = midimsg_get_value1(msg);
	//uint8_t value2 = midimsg_get_value2(msg);

	if (event_type < 64 ||
		(event_type >= 70 && event_type < 84) ||
		(event_type == 88) ||
		(event_type >= 91 && event_type < 96) ||
		(event_type >= 98 && event_type < 102))
	{
		if (value1 >= 128) {
			// These event types must have a value of 0-127
			return false;
		}
	}
	return true;
}

AudioDecoderMidi::AudioDecoderMidi(std::unique_ptr<MidiDecoder> mididec)
	: mididec(std::move(mididec)) {
	seq = std::make_unique<midisequencer::sequencer>();
	channel_volumes.fill(127);
	midi_requested_channel_pans.fill(64);
	music_type = "midi";
}

AudioDecoderMidi::~AudioDecoderMidi() {
	reset();
}

static int read_func(void* instance) {
	AudioDecoderMidi* midi = reinterpret_cast<AudioDecoderMidi*>(instance);

	if (midi->file_buffer_pos >= midi->file_buffer.size()) {
		return EOF;
	}

	return midi->file_buffer[midi->file_buffer_pos++];
}

bool AudioDecoderMidi::Open(Filesystem_Stream::InputStream stream) {
	Reset();
	seq->clear();

	file_buffer_pos = 0;
	file_buffer = Utils::ReadStream(stream);
	loop_count = 0;
	loops_to_end = false;
	midi_time_remainder_us = 0.0;
	silent_frames_remainder = 0.0;

	if (!seq->load(this, read_func)) {
		error_message = "Midi: Error reading file";
		return false;
	}

	seq->rewind();
	tempo.clear();
	tempo.emplace_back(this, midi_default_tempo);
	mtime = seq->get_start_skipping_silence();

	if (!mididec->SupportsMidiMessages()) {
		if (!mididec->Open(file_buffer)) {
			error_message = "Internal Midi: Error reading file";
			return false;
		}

		mididec->Seek(tempo.back().GetSamples(mtime), std::ios_base::beg);
	}

	return true;
}

void AudioDecoderMidi::Pause() {
	paused = true;
	for (int i = 0; i < 16; i++) {
		uint32_t msg = midimsg_volume(i, 0);
		mididec->SendMidiMessage(msg);
	}
}

void AudioDecoderMidi::Resume() {
	paused = false;
	for (int i = 0; i < 16; i++) {
		uint32_t msg = midimsg_volume(i, static_cast<uint8_t>(channel_volumes[i] * OutputVolume() * global_volume));
		mididec->SendMidiMessage(msg);
	}
}

StereoVolume AudioDecoderMidi::GetVolume() const {
	// When handled by Midi messages fake a 100 otherwise the volume is adjusted twice

	if (!mididec->SupportsMidiMessages()) {
		return log_volume;
	}

	return {100, 100};
}

void AudioDecoderMidi::SetVolume(int new_volume) {
	// cancel any pending fades
	fade_steps = 0;

	volume = static_cast<float>(new_volume) / 100.0f;
	for (int i = 0; i < 16; i++) {
		uint32_t msg = midimsg_volume(i, static_cast<uint8_t>(channel_volumes[i] * OutputVolume() * global_volume));
		mididec->SendMidiMessage(msg);
	}

	ApplyLogVolume();
}

void AudioDecoderMidi::SetFade(int end, std::chrono::milliseconds duration) {
	fade_steps = 0;
	last_fade_mtime = 0us;

	if (duration <= 0ms) {
		SetVolume(end);
		return;
	}

	fade_volume_end = end / 100.0f;
	fade_steps = duration.count() / 100.0;
	delta_volume_step = (fade_volume_end - volume) / fade_steps;
}

void AudioDecoderMidi::SetBalance(int new_balance) {
	AudioDecoderBase::SetBalance(new_balance);
	ApplyLogVolume();

	for (int channel = 0; channel < 16; channel++) {
		uint32_t msg = midimsg_pan(channel, ChannelPan(midi_requested_channel_pans[channel]));
		mididec->SendMidiMessage(msg);
	}
}

bool AudioDecoderMidi::Seek(std::streamoff offset, std::ios_base::seekdir origin) {
	assert(!tempo.empty());

	if (offset == 0 && origin == std::ios_base::beg) {
		mtime = seq->rewind_to_loop()->time;
		midi_time_remainder_us = 0.0;
		reset_tempos_after_loop();

		// When the loop points to the end of the track keep it alive to match
		// RPG_RT behaviour.
		loops_to_end = mtime >= seq->get_total_time();

		if (!mididec->SupportsMidiMessages()) {
			mididec->Seek(tempo.back().GetSamples(loops_to_end ? seq->get_total_time() : mtime), origin);
		}

		return true;
	}

	return false;
}

bool AudioDecoderMidi::IsFinished() const {
	if (loops_to_end) {
		return false;
	}

	return seq->is_at_end();
}

void AudioDecoderMidi::Update(std::chrono::microseconds delta) {
	(void)delta; // FIXME: Why is delta unused?

	if (paused) {
		return;
	}
	if (fade_steps > 0 && mtime - last_fade_mtime > 0.1s) {
		volume = Utils::Clamp<float>(volume + delta_volume_step, 0.0f, 1.0f);
		ApplyLogVolume();
		for (int i = 0; i < 16; i++) {
			uint32_t msg = midimsg_volume(i, static_cast<uint8_t>(channel_volumes[i] * OutputVolume() * global_volume));
			mididec->SendMidiMessage(msg);
		}
		last_fade_mtime = mtime;
		fade_steps -= 1;
	}
}

void AudioDecoderMidi::UpdateMidi(std::chrono::microseconds delta) {
	// Only called when MidiOut is used

	if (paused) {
		return;
	}

	const double time_scale = static_cast<double>(pitch) / 100.0 * playback_speed;
	const double accumulated = midi_time_remainder_us + static_cast<double>(delta.count()) * time_scale;
	const int64_t whole_us = static_cast<int64_t>(std::llround(accumulated));
	midi_time_remainder_us = accumulated - static_cast<double>(whole_us);
	if (whole_us > 0) {
		AdvanceMidiTimeline(whole_us, output_muted && playback_speed > 10.0);
	}

	if (Audio().BGM_GetGlobalVolume() / 100.0f != global_volume) {
		global_volume = Audio().BGM_GetGlobalVolume() / 100.0f;
		for (int i = 0; i < 16; i++) {
			uint32_t msg = midimsg_volume(i, static_cast<uint8_t>(channel_volumes[i] * OutputVolume() * global_volume));
			mididec->SendMidiMessage(msg);
		}
	}

	Update(delta);
}

void AudioDecoderMidi::GetFormat(int& freq, AudioDecoderBase::Format& format, int& channels) const {
	mididec->GetFormat(freq, format, channels);
}

bool AudioDecoderMidi::SetFormat(int freq, AudioDecoderBase::Format format, int channels) {
	frequency = freq;
	return mididec->SetFormat(freq, format, channels);
}

bool AudioDecoderMidi::SetPitch(int pitch) {
	if (!mididec->SupportsMidiMessages()) {
		if (!mididec->SetPitch(pitch)) {
			this->pitch = 100;
			return false;
		}
	}

	this->pitch = pitch;
	return true;
}

bool AudioDecoderMidi::SetPlaybackSpeed(double speed) {
	playback_speed = std::max(0.01, speed);
	return true;
}

void AudioDecoderMidi::SetOutputMuted(bool muted) {
	if (output_muted == muted) {
		return;
	}
	output_muted = muted;
	for (int i = 0; i < 16; i++) {
		uint32_t msg = midimsg_volume(i, static_cast<uint8_t>(channel_volumes[i] * OutputVolume() * global_volume));
		mididec->SendMidiMessage(msg);
	}
}

void AudioDecoderMidi::AdvanceMidiClock(double delta_us) {
	const double accumulated = midi_time_remainder_us + delta_us;
	const int64_t whole = static_cast<int64_t>(std::llround(accumulated));
	midi_time_remainder_us = accumulated - static_cast<double>(whole);
	mtime += std::chrono::microseconds(whole);
}

void AudioDecoderMidi::AdvanceSilent(std::chrono::duration<double> media_delta) {
	if (paused || loops_to_end || media_delta.count() <= 0) {
		return;
	}

	// The outer caller already applied the acceleration multiplier. Only the
	// decoder-handled pitch factor remains to map output time to MIDI time.
	const double pitch_scale = std::max(0.01, static_cast<double>(pitch) / 100.0);
	const double delta_us =
		std::chrono::duration<double, std::micro>(media_delta).count() * pitch_scale;
	const double accumulated = midi_time_remainder_us + delta_us;
	const int64_t whole_us = static_cast<int64_t>(std::llround(accumulated));
	midi_time_remainder_us = accumulated - static_cast<double>(whole_us);
	if (whole_us <= 0) {
		return;
	}

	AdvanceMidiTimeline(whole_us, true);

	if (!mididec->SupportsMidiMessages()) {
		const auto target_time = loops_to_end ? seq->get_total_time() : mtime;
		mididec->Seek(tempo.back().GetSamples(target_time), std::ios_base::beg);
	}
}

void AudioDecoderMidi::AdvanceMidiTimeline(int64_t delta_us, bool skip_silent_loops) {
	if (delta_us <= 0 || loops_to_end) {
		return;
	}

	int64_t remaining = delta_us;
	while (remaining > 0) {
		const auto total = seq->get_total_time();

		if (mtime < total) {
			const int64_t to_end = (total - mtime).count();
			if (remaining < to_end) {
				mtime += std::chrono::microseconds(remaining);
				seq->play(mtime, this);
				return;
			}

			remaining -= to_end;
		} else if (remaining <= 0) {
			return;
		}

		// Play through the final event at total; sequencer::play uses a strict
		// time comparison, so a one microsecond epsilon is required to finish.
		mtime = total + 1us;
		seq->play(mtime, this);

		if (!looping) {
			return;
		}

		RewindMidiLoop();
		if (loops_to_end) {
			return;
		}

		const int64_t loop_duration = (total - mtime).count();
		if (loop_duration <= 0) {
			loops_to_end = true;
			return;
		}

		if (skip_silent_loops && remaining >= loop_duration) {
			const int64_t full_loops = remaining / loop_duration;
			remaining %= loop_duration;
			if (full_loops > 0) {
				const int64_t room = std::numeric_limits<int>::max() - loop_count;
				if (full_loops >= room) {
					loop_count = std::numeric_limits<int>::max();
				} else {
					loop_count += static_cast<int>(full_loops);
				}
			}
			if (remaining == 0) {
				return;
			}
		}

		if (remaining < loop_duration) {
			mtime += std::chrono::microseconds(remaining);
			seq->play(mtime, this);
			return;
		}

		// Audible native MIDI output must dispatch each loop's events instead of
		// skipping whole loops. Continue until the remaining interval is consumed.
	}
}

void AudioDecoderMidi::RewindMidiLoop() {
	mtime = seq->rewind_to_loop()->time;
	reset_tempos_after_loop();
	if (loop_count < std::numeric_limits<int>::max()) {
		++loop_count;
	}
	loops_to_end = mtime >= seq->get_total_time();
}

int AudioDecoderMidi::GetTicks() const {
	assert(!tempo.empty());

	return tempo.back().GetTicks(mtime);
}

void AudioDecoderMidi::Reset() {
	// Placed here to avoid reloading of a soundfont on shutdown
	mididec->OnNewMidi();

	// Generate a MIDI reset event so the device doesn't
	// leave notes playing or keeps any state
	reset();
}

bool AudioDecoderMidi::IsPaused() const {
	return paused;
}

int AudioDecoderMidi::FillBuffer(uint8_t* buffer, int length) {
	if (loops_to_end) {
		memset(buffer, '\0', length);
		return length;
	}

	if (length < bytes_per_sample) {
		return 0;
	}

	const int total_frames = length / bytes_per_sample;
	int frames_left = total_frames;
	int written_frames = 0;
	const double frame_delta_us =
		(1'000'000.0 / frequency) * (100.0 / pitch) * playback_speed;
	if (!(frame_delta_us > 0.0)) {
		memset(buffer, '\0', length);
		return length;
	}

	while (frames_left > 0 && !loops_to_end) {
		const int chunk_frames = std::min(samples_per_play, frames_left);
		const double current_us =
			static_cast<double>(mtime.count()) + midi_time_remainder_us;
		const auto total_time = seq->get_total_time();
		const double total_us = static_cast<double>(total_time.count());
		const double chunk_us = chunk_frames * frame_delta_us;
		const bool crosses_end = current_us + chunk_us > total_us + 1e-6;

		if (crosses_end) {
			int frames_before_end = 0;
			const double remaining_to_end = total_us - current_us;
			if (remaining_to_end > 1e-9) {
				frames_before_end = static_cast<int>(
					std::ceil(remaining_to_end / frame_delta_us - 1e-9));
				frames_before_end = std::clamp(frames_before_end, 0, chunk_frames);
			}

			if (frames_before_end > 0) {
				AdvanceMidiClock(frames_before_end * frame_delta_us);
				seq->play(std::min(mtime, total_time), this);

				const int len = frames_before_end * bytes_per_sample;
				const int res = mididec->FillBuffer(
					buffer + written_frames * bytes_per_sample, len);
				if (res < 0) {
					return -1;
				}
				written_frames += res / bytes_per_sample;
				frames_left -= frames_before_end;
				if (res < len) {
					return written_frames * bytes_per_sample;
				}
			}

			const double exact_after =
				static_cast<double>(mtime.count()) + midi_time_remainder_us;
			mtime = total_time + 1us;
			midi_time_remainder_us = 0.0;
			seq->play(mtime, this);

			if (!looping) {
				break;
			}

			const double overshoot = std::max(0.0, exact_after - total_us);
			RewindMidiLoop();
			if (loops_to_end) {
				break;
			}

			const double rewound_clock = static_cast<double>(mtime.count()) + overshoot;
			const int64_t rewound_whole = static_cast<int64_t>(std::floor(rewound_clock));
			mtime = std::chrono::microseconds(rewound_whole);
			midi_time_remainder_us = rewound_clock - static_cast<double>(rewound_whole);
			seq->play(mtime, this);

			if (!mididec->SupportsMidiMessages()) {
				mididec->Seek(tempo.back().GetSamples(mtime), std::ios_base::beg);
			}
			continue;
		}

		AdvanceMidiClock(chunk_us);
		seq->play(mtime, this);

		const int len = chunk_frames * bytes_per_sample;
		const int res = mididec->FillBuffer(
			buffer + written_frames * bytes_per_sample, len);
		if (res < 0) {
			return -1;
		}
		written_frames += res / bytes_per_sample;
		frames_left -= chunk_frames;
		if (res < len) {
			break;
		}
	}

	return written_frames * bytes_per_sample;
}

void AudioDecoderMidi::SendMessageToAllChannels(uint32_t midi_msg) {
	for (int channel = 0; channel < 16; channel++) {
		midi_msg &= ~(0xFu);
		midi_msg |= (channel & 0x0F);
		mididec->SendMidiMessage(midi_msg);
	}
}

void AudioDecoderMidi::midi_message(int, uint_least32_t message) {
	uint8_t event_type = midimsg_get_event_type(message);
	uint8_t channel = midimsg_get_channel(message);
	uint8_t value1 = midimsg_get_value1(message);
	uint8_t value2 = midimsg_get_value2(message);

	if (event_type == midi_event_control_change && value1 == midi_control_volume) {
		// Adjust channel volume
		channel_volumes[channel] = value2;
		// Send the modified volume to midiout
		message = midimsg_volume(channel, static_cast<uint8_t>(value2 * OutputVolume() * global_volume));
	} else if (event_type == midi_event_control_change && value1 == midi_control_pan) {
		midi_requested_channel_pans[channel] = value2;
		message = midimsg_pan(channel, ChannelPan(value2));
	}
	if (midimsg_validate(message)) {
		mididec->SendMidiMessage(message);
	}
}

void AudioDecoderMidi::sysex_message(int, const void* data, std::size_t size) {
	mididec->SendSysExMessage(reinterpret_cast<const uint8_t*>(data), size);
}

void AudioDecoderMidi::meta_event(int event, const void* data, std::size_t size) {
	// Meta events are never sent over MIDI ports.
	assert(!tempo.empty());
	const auto* d = reinterpret_cast<const uint8_t*>(data);
	if (size == 3 && event == 0x51) {
		uint32_t new_tempo = (static_cast<uint32_t>(static_cast<unsigned char>(d[0])) << 16)
			| (static_cast<unsigned char>(d[1]) << 8)
			| static_cast<unsigned char>(d[2]);
		tempo.emplace_back(this, new_tempo, &tempo.back());
	}
}

void AudioDecoderMidi::reset() {
	// MIDI reset event
	SendMessageToAllChannels(midimsg_reset_all_controller(0));

	// GM system on (resets most parameters)
	const unsigned char gm_reset[] = { 0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7 };
	mididec->SendSysExMessage(gm_reset, sizeof(gm_reset));

	// SoundOff every channel: only necessary for synths like macOS which tend to get stuck
	if (mididec->NeedsSoftReset()) {
		SendMessageToAllChannels(midimsg_all_sound_off(0));
	}

	// Set the Pitch bend range to 256
	for (int channel = 0; channel < 16; channel++) {
		auto midi_msg = midimsg_make(midi_event_control_change, channel, midi_set_reg_param_number_upper, 0);
		mididec->SendMidiMessage(midi_msg);

		midi_msg = midimsg_make(midi_event_control_change, channel, midi_set_reg_param_number_lower, 0);
		mididec->SendMidiMessage(midi_msg);

		midi_msg = midimsg_make(midi_event_control_change, channel, midi_set_reg_param_upper, 2);
		mididec->SendMidiMessage(midi_msg);

		midi_msg = midimsg_make(midi_event_control_change, channel, midi_set_reg_param_lower, 0);
		mididec->SendMidiMessage(midi_msg);
	}
}

void AudioDecoderMidi::reset_tempos_after_loop() {
	if (mtime > 0us) {
		// Throw away all tempo data after the loop point
		auto rit = std::find_if(tempo.rbegin(), tempo.rend(), [&](auto& t) { return t.mtime <= mtime; });
		auto it = rit.base();
		if (it != tempo.end()) {
			tempo.erase(it, tempo.end());
		}
	} else {
		tempo.clear();
		tempo.emplace_back(this, midi_default_tempo);
	}
}

AudioDecoderMidi::MidiTempoData::MidiTempoData(const AudioDecoderMidi* midi, uint32_t cur_tempo, const MidiTempoData* prev)
	: tempo(cur_tempo) {
	ticks_per_us = (float)midi->seq->get_division() / tempo;
	samples_per_tick = midi->frequency * 1 / (ticks_per_us * 1000000);
	mtime = midi->mtime;
	if (prev) {
		std::chrono::microseconds delta = mtime - prev->mtime;
		int ticks_since_last = static_cast<int>(ticks_per_us * delta.count());
		ticks = prev->ticks + ticks_since_last;
		samples = prev->samples + ticks_since_last * samples_per_tick;
	}
}

int AudioDecoderMidi::MidiTempoData::GetTicks(std::chrono::microseconds mtime_cur) const {
	std::chrono::microseconds delta = mtime_cur - mtime;
	return ticks + static_cast<int>(ticks_per_us * delta.count());
}

int AudioDecoderMidi::MidiTempoData::GetSamples(std::chrono::microseconds mtime_cur) const {
	std::chrono::microseconds delta = mtime_cur - mtime;
	int ticks_since_last = static_cast<int>(ticks_per_us * delta.count());
	return samples + static_cast<int>(ticks_since_last * samples_per_tick);
}

void AudioDecoderMidi::ApplyLogVolume() {
	if (!mididec->SupportsMidiMessages()) {
		float base_gain = AdjustVolume(volume * 100.0f);
		int balance = GetBalance();
		float left_gain = 1.f, right_gain = 1.f;
		constexpr float pan_exp = 0.5012f;
		if (balance <= 50) {
			right_gain = std::pow(pan_exp, (50 - balance) / 10.f);
		} else {
			left_gain = std::pow(pan_exp, (balance - 50) / 10.f);
		}
		log_volume.left_volume = base_gain * left_gain;
		log_volume.right_volume = base_gain * right_gain;
	}
}

int AudioDecoderMidi::ChannelPan(int desired_pan) const {
	return Utils::Clamp(desired_pan + ((GetBalance() - 50) * 2), 0, 127);
}
