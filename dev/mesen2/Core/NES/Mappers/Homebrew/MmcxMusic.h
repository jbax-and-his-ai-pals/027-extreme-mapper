#pragma once
#include "pch.h"
#include <cmath>
#include <cstdint>
#include <algorithm>

// Tiny row-based music player for kernels that drive MMCX expansion audio through the
// mailbox audio bridge ($6020-$602D). The 6502 shell (dev/common/bridge.inc) copies those
// bytes into $5020-$502D every frame, and retriggers percussion when MB_SFX bit 0 is set.
//
// Rows hold MIDI note numbers per channel: 0 = keep the current note ringing, 1 = note off.
// Drum: 0 = none, 1 = kick, 2 = snare, 3 = hihat.
struct MmcxSongRow
{
	uint8_t bass, lead, arp, drum;
};

class MmcxMusic
{
private:
	static constexpr int MaxRows = 128;

	MmcxSongRow _rows[MaxRows] = {};
	int _len = 0;
	int _row = 0;
	int _tick = 0;
	int _tempo = 8;
	int _transpose = 0;

	uint8_t _note[3] = {};
	uint8_t _age[3] = {};
	uint8_t _wave[3] = { 2, 0, 3 };
	uint8_t _vol[3] = { 10, 8, 6 };
	uint8_t _decay[3] = { 0, 3, 2 }; // frames per volume step, 0 = sustain
	bool _mute[3] = {};
	bool _drums = true;

	int _stingNote = 0;
	int _stingTimer = 0;
	int _stingLen = 1;
	uint8_t _stingWave = 1;
	int _stingSlide = 0;

public:
	static uint16_t Period(int midi)
	{
		if(midi <= 1) return 0;
		double f = 440.0 * pow(2.0, (midi - 69) / 12.0);
		int p = (int)(13982.6 / f + 0.5) - 1;
		return (uint16_t)std::clamp(p, 4, 4095);
	}

	void Clear()
	{
		_len = 0;
		_row = 0;
		_tick = 0;
		_stingTimer = 0;
		for(int i = 0; i < 3; i++) {
			_note[i] = 0;
			_age[i] = 0;
			_mute[i] = false;
		}
	}

	// Append one row; returns its index
	int Add(uint8_t bass, uint8_t lead, uint8_t arp, uint8_t drum)
	{
		if(_len >= MaxRows) return _len - 1;
		_rows[_len] = { bass, lead, arp, drum };
		return _len++;
	}

	MmcxSongRow& At(int i) { return _rows[std::clamp(i, 0, MaxRows - 1)]; }
	int Length() const { return _len; }
	void SetLength(int len) { _len = std::clamp(len, 0, MaxRows); }
	int Row() const { return _row; }
	bool OnBeat() const { return _tick == 1; }
	void SetTempo(int framesPerRow) { _tempo = std::max(1, framesPerRow); }
	void SetTranspose(int semis) { _transpose = semis; }
	void SetMute(int ch, bool m) { if(ch >= 0 && ch < 3) _mute[ch] = m; }
	void SetDrums(bool on) { _drums = on; }

	void SetVoice(int ch, uint8_t wave, uint8_t vol, uint8_t decay)
	{
		if(ch < 0 || ch > 2) return;
		_wave[ch] = wave & 3;
		_vol[ch] = vol & 15;
		_decay[ch] = decay;
	}

	// One-shot note that borrows the arp channel (pinball bumpers, pickups...).
	// slide = semitones added per 4 frames (negative falls).
	void Sting(int midi, int frames, uint8_t wave = 1, int slide = 0)
	{
		_stingNote = midi;
		_stingTimer = frames;
		_stingLen = std::max(1, frames);
		_stingWave = wave & 3;
		_stingSlide = slide;
	}

	void Step(uint8_t* mb, uint8_t& sfx)
	{
		if(_len > 0 && _tick == 0) {
			const MmcxSongRow& r = _rows[_row];
			const uint8_t n[3] = { r.bass, r.lead, r.arp };
			for(int ch = 0; ch < 3; ch++) {
				if(n[ch] == 1) {
					_note[ch] = 0;
				} else if(n[ch] > 1) {
					_note[ch] = n[ch];
					_age[ch] = 0;
				}
			}
			if(r.drum && _drums) {
				mb[0x2C] = r.drum;
				mb[0x2D] = 12;
				sfx |= 0x01;
			}
		}
		if(_len > 0) {
			_tick++;
			if(_tick >= _tempo) {
				_tick = 0;
				_row = (_row + 1) % _len;
			}
		}

		for(int ch = 0; ch < 3; ch++) {
			int note = _note[ch];
			uint8_t wave = _wave[ch];
			int vol = _vol[ch];
			if(_decay[ch]) vol -= _age[ch] / _decay[ch];
			if(_age[ch] < 255) _age[ch]++;
			if(_mute[ch]) note = 0;
			if(note > 1) note += _transpose;

			if(ch == 2 && _stingTimer > 0) {
				int elapsed = _stingLen - _stingTimer;
				note = _stingNote + (_stingSlide * elapsed) / 4;
				wave = _stingWave;
				vol = 13 - (elapsed * 10) / _stingLen;
				_stingTimer--;
			}

			vol = std::clamp(vol, 0, 15);
			uint16_t p = Period(note);
			bool on = note > 1 && vol > 0;
			mb[0x20 + ch * 4] = (uint8_t)(p & 0xFF);
			mb[0x21 + ch * 4] = (uint8_t)((on ? 0x80 : 0x00) | (wave << 4) | ((p >> 8) & 0x0F));
			mb[0x22 + ch * 4] = (uint8_t)vol;
		}
	}
};
