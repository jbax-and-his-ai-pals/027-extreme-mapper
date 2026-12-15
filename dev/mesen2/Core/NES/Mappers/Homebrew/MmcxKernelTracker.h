#pragma once
#include "pch.h"
#include "NES/Mappers/Homebrew/MmcxCanvas.h"
#include "NES/Mappers/Homebrew/MmcxKernels.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>

// ============================================================================
// Kernel 8: 4-Track Interactive Expansion Synth Tracker ("Synth Studio")
// Palettes (sliver-aligned per scope & per track row):
//   Pal 0: Track 0 (Cyan - Saw/Lead)
//   Pal 1: Track 1 (Amber/Red - Pulse25/Arp)
//   Pal 2: Track 2 (Green - Triangle/Bass)
//   Pal 3: Track 3 (Gold/Silver - Drums & HUD)
// ============================================================================
class MmcxKernelTracker
{
private:
	static constexpr int NumTracks = 4;
	static constexpr int NumSteps = 16;
	static constexpr int NumNotes = 25; // 0=rest, 1..24 = C2..B3 / C3..B4

	uint8_t _grid[NumTracks][NumSteps] = {}; // 0=rest, 1..24=note (or 1..3 for drums)
	uint8_t _wave[3] = { 0, 1, 2 };          // 0=SAW, 1=PUL, 2=TRI, 3=ORG
	uint8_t _preset = 0;
	uint8_t _curTrk = 0;
	uint8_t _curStep = 0;
	uint8_t _playStep = 0;
	bool _playing = true;

	uint32_t _frame = 0;
	uint8_t _tick = 0;
	uint8_t _repTimer = 0;
	uint8_t _vu[4] = {};
	uint8_t _auditionTimer = 0;
	uint8_t _auditionTrk = 0;
	uint8_t _auditionNote = 0;
	bool _drumTrigger = false;

	// Concert pitch periods for MMCX Audio (period = round(13982.6 / freq) - 1)
	// Index 1..24 = C3..B4 (Bass track shifts octave down by doubling period)
	static uint16_t NotePeriod(uint8_t noteIdx, bool bassOctave)
	{
		static constexpr uint16_t tbl[25] = {
			0,
			106, 100, 94, 89, 84, 79, 75, 70, 66, 63, 59, 56, // C3..B3
			52,  49,  47, 44, 41, 39, 37, 35, 33, 31, 29, 27  // C4..B4
		};
		if(noteIdx == 0 || noteIdx >= 25) return 0;
		return bassOctave ? (uint16_t)(tbl[noteIdx] * 2) : tbl[noteIdx];
	}

	static const char* NoteName(uint8_t noteIdx, bool isDrum)
	{
		if(isDrum) {
			static const char* d[4] = { "---", "KCK", "SNR", "HAT" };
			return d[noteIdx & 3];
		}
		static const char* n[25] = {
			"---",
			"C3 ", "C#3", "D3 ", "D#3", "E3 ", "F3 ", "F#3", "G3 ", "G#3", "A3 ", "A#3", "B3 ",
			"C4 ", "C#4", "D4 ", "D#4", "E4 ", "F4 ", "F#4", "G4 ", "G#4", "A4 ", "A#4", "B4 "
		};
		return (noteIdx < 25) ? n[noteIdx] : "---";
	}

	void LoadPreset(uint8_t idx)
	{
		static constexpr uint8_t presets[4][4][16] = {
			{ // 0: SYNTHWAVE
				{ 10, 0, 13, 17,  0, 15, 13, 10,  8, 0, 12, 15,  0, 17, 15, 13 },
				{ 13,17, 22, 17, 13, 17, 22, 17, 12,15, 20, 15, 10, 13, 17, 13 },
				{ 10,10,  0, 10, 10,  0,  8, 10,  6, 6,  0,  6,  8,  8,  0,  8 },
				{  1, 3,  0,  3,  2,  3,  1,  3,  1, 3,  0,  3,  2,  3,  2,  3 }
			},
			{ // 1: CHIP HERO
				{ 13,15, 17, 20, 22, 20, 17, 15, 13,17, 20, 24, 22, 20, 17, 15 },
				{  1, 5,  8, 13,  1,  5,  8, 13,  3, 6, 10, 15,  5,  8, 12, 17 },
				{  1, 0,  1,  0,  8,  0,  8,  0,  6, 0,  6,  0,  8,  0,  8,  0 },
				{  1, 3,  2,  3,  1,  3,  2,  3,  1, 1,  2,  3,  1,  3,  2,  2 }
			},
			{ // 2: AMBIENT
				{ 13, 0,  0, 17,  0,  0, 20,  0, 15, 0,  0, 18,  0,  0, 17,  0 },
				{ 20, 0, 22,  0, 24,  0, 20,  0, 17, 0, 20,  0, 22,  0, 15,  0 },
				{  1, 0,  0,  0,  8,  0,  0,  0,  6, 0,  0,  0,  5,  0,  0,  0 },
				{  1, 0,  0,  3,  0,  0,  3,  0,  1, 0,  0,  3,  2,  0,  3,  0 }
			},
			{ // 3: TECHNO
				{ 10,10,  0, 13, 10,  0, 15, 10, 10,10,  0, 17, 15, 13, 12, 10 },
				{ 22, 0, 22,  0, 20,  0, 22, 24, 22, 0, 22,  0, 18,  0, 20,  0 },
				{ 10, 0, 10, 10,  0, 10, 10,  0,  8, 0,  8,  8,  0,  8,  6,  8 },
				{  1, 3,  1,  3,  2,  3,  1,  3,  1, 3,  1,  3,  2,  3,  2,  3 }
			}
		};
		_preset = idx & 3;
		memcpy(_grid, presets[_preset], sizeof(_grid));
		_wave[0] = (_preset == 2) ? 3 : 0;
		_wave[1] = 1;
		_wave[2] = (_preset == 3) ? 0 : 2;
		_playStep = 0;
		_tick = 0;
	}

public:
	void Reset()
	{
		_frame = 0;
		_curTrk = 0;
		_curStep = 0;
		_playStep = 0;
		_playing = true;
		_tick = 0;
		_repTimer = 0;
		_auditionTimer = 0;
		_drumTrigger = false;
		memset(_vu, 0, sizeof(_vu));
		LoadPreset(0);
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Start)  { _playing = !_playing; sfx |= 0x02; }
		if(padNew & MmcxPad::Select) { LoadPreset((uint8_t)(_preset + 1)); sfx |= 0x02; }

		// Cursor movement with smooth repeat
		bool dpadHeld = (pad & (MmcxPad::Up | MmcxPad::Down | MmcxPad::Left | MmcxPad::Right)) != 0;
		bool moveStep = false;
		if(padNew & (MmcxPad::Up | MmcxPad::Down | MmcxPad::Left | MmcxPad::Right)) {
			moveStep = true;
			_repTimer = 14;
		} else if(dpadHeld) {
			if(_repTimer > 0) _repTimer--;
			else { moveStep = true; _repTimer = 5; }
		} else {
			_repTimer = 0;
		}

		if(moveStep) {
			if(pad & MmcxPad::Left)  _curStep = (uint8_t)((_curStep + 15) & 15);
			if(pad & MmcxPad::Right) _curStep = (uint8_t)((_curStep + 1) & 15);
			if(pad & MmcxPad::Up)    _curTrk = (uint8_t)((_curTrk + 3) & 3);
			if(pad & MmcxPad::Down)  _curTrk = (uint8_t)((_curTrk + 1) & 3);
		}

		if(padNew & MmcxPad::A) {
			uint8_t& cell = _grid[_curTrk][_curStep];
			if(_curTrk == 3) {
				cell = (uint8_t)((cell + 1) & 3);
				if(cell != 0) _drumTrigger = true;
			} else {
				cell = (uint8_t)((cell + 1) % NumNotes);
				if(cell == 0) cell = 1;
			}
			_auditionTrk = _curTrk;
			_auditionNote = cell;
			_auditionTimer = 10;
			_vu[_curTrk] = 14;
			sfx |= 0x02;
		}

		if(padNew & MmcxPad::B) {
			uint8_t& cell = _grid[_curTrk][_curStep];
			if(cell != 0) {
				cell = 0;
			} else if(_curTrk < 3) {
				_wave[_curTrk] = (uint8_t)((_wave[_curTrk] + 1) & 3);
			}
			sfx |= 0x02;
		}

		_frame++;
		if(_auditionTimer > 0) _auditionTimer--;
		for(int i = 0; i < 4; i++) {
			if(_vu[i] > 0) _vu[i]--;
		}

		// Sequencer clock (every 8 frames = ~112 BPM 16th notes)
		_drumTrigger = false;
		if(_playing) {
			_tick++;
			if(_tick >= 8) {
				_tick = 0;
				_playStep = (uint8_t)((_playStep + 1) & 15);
				for(int t = 0; t < 3; t++) {
					if(_grid[t][_playStep] != 0) _vu[t] = 14;
				}
				if(_grid[3][_playStep] != 0) {
					_vu[3] = 14;
					_drumTrigger = true;
				}
			}
		}

		// Write live MMCX Audio registers to mailbox ($6020-$602D)
		for(int t = 0; t < 3; t++) {
			uint8_t note = _playing ? _grid[t][_playStep] : 0;
			if(_auditionTimer > 0 && _auditionTrk == t) note = _auditionNote;
			uint16_t per = NotePeriod(note, t == 2);
			uint8_t vol = (note != 0) ? (uint8_t)(t == 2 ? 12 : 9) : 0;
			uint8_t hi = (uint8_t)(((per >> 8) & 0x0F) | ((_wave[t] & 3) << 4) | (note != 0 ? 0x80 : 0x00));
			mailbox[0x20 + t * 4 + 0] = (uint8_t)(per & 0xFF);
			mailbox[0x20 + t * 4 + 1] = hi;
			mailbox[0x20 + t * 4 + 2] = vol;
		}
		uint8_t drm = _playing ? _grid[3][_playStep] : 0;
		if(_auditionTimer > 0 && _auditionTrk == 3) {
			drm = _auditionNote;
			if(_auditionTimer == 10) _drumTrigger = true;
		}
		mailbox[0x2C] = drm;
		mailbox[0x2D] = 12;
		if(_drumTrigger && drm != 0) sfx |= 0x01;

		// --- Render Sliver-Aligned UI ---
		canvas.Clear(0, 0);

		// Top HUD (y 0..14)
		static const char* pNames[4] = { "SYNTHWAVE", "CHIP HERO", "AMBIENT  ", "TECHNO   " };
		canvas.FillRect(0, 0, 256, 14, 0, 3);
		canvas.HLine(0, 255, 14, 2, 3);
		char hud[64];
		snprintf(hud, sizeof(hud), "SYNTH STUDIO P%u:%s %s", _preset + 1, pNames[_preset], _playing ? "PLAY" : "STOP");
		canvas.DrawText(6, 4, hud, 3, 3);

		// 4 Oscilloscope boxes (y 18..76), each exactly 64px wide (8 slivers) -> zero clash!
		static const char* wNames[4] = { "SAW", "PUL", "TRI", "ORG" };
		for(int t = 0; t < 4; t++) {
			int bx = t * 64;
			canvas.FillRect(bx + 1, 18, 62, 58, 0, (uint8_t)t);
			canvas.DrawRect(bx + 1, 18, 62, 58, 1, (uint8_t)t);
			const char* lbl = (t < 3) ? wNames[_wave[t]] : "DRM";
			canvas.DrawText(bx + 5, 21, lbl, 3, (uint8_t)t);

			// VU bar
			int vuW = (_vu[t] * 30) / 14;
			if(vuW > 0) canvas.FillRect(bx + 26, 22, vuW, 4, 2, (uint8_t)t);

			// Live waveform trace
			int midY = 50;
			int amp = 4 + _vu[t];
			int prevY = midY;
			for(int sx = 0; sx < 56; sx++) {
				int ph = (sx * 2 + (int)_frame * (t + 2)) & 31;
				int dy = 0;
				uint8_t wKind = (t < 3) ? _wave[t] : 3;
				if(wKind == 0) dy = ((ph - 16) * amp) / 16;
				else if(wKind == 1) dy = (ph < 8) ? -amp : amp / 2;
				else if(wKind == 2) dy = (((ph < 16 ? ph : 31 - ph) - 8) * amp) / 8;
				else dy = (((ph * 7 + (int)_frame) & 7) - 4) * amp / 4;
				int wy = std::clamp(midY + dy, 30, 73);
				if(sx > 0) canvas.Line(bx + 4 + sx - 1, prevY, bx + 4 + sx, wy, 3, (uint8_t)t);
				prevY = wy;
			}
		}

		// 4 Track Rows (y 80..211, 32px each) x 16 Step Cells (14px wide at x=24..248 -> cols 3..30)
		for(int t = 0; t < 4; t++) {
			int ry = 80 + t * 33;
			canvas.FillRect(0, ry, 256, 30, 0, (uint8_t)t);
			canvas.DrawText(2, ry + 12, (t < 3) ? wNames[_wave[t]] : "DRM", 3, (uint8_t)t);

			for(int s = 0; s < 16; s++) {
				int cx = 24 + s * 14;
				uint8_t val = _grid[t][s];
				bool isPlay = (_playStep == s) && _playing;
				bool isCur  = (_curTrk == t && _curStep == s);

				if(val != 0) {
					int h = (t == 3) ? (8 + val * 4) : (4 + (val * 20) / 24);
					canvas.FillRect(cx + 2, ry + 26 - h, 10, h, isPlay ? 3 : 2, (uint8_t)t);
				} else {
					canvas.HLine(cx + 3, cx + 10, ry + 24, 1, (uint8_t)t);
				}

				if(isPlay) {
					canvas.HLine(cx + 1, cx + 12, ry + 2, 3, (uint8_t)t);
				}
				if(isCur) {
					canvas.DrawRect(cx, ry + 1, 14, 28, 3, (uint8_t)t);
				}
			}
		}

		// Bottom Status Bar (y 216..239)
		canvas.FillRect(0, 216, 256, 24, 0, 3);
		canvas.HLine(0, 255, 216, 2, 3);
		const char* nStr = NoteName(_grid[_curTrk][_curStep], _curTrk == 3);
		snprintf(hud, sizeof(hud), "T%u:%s S:%02u N:%s A:NOTE B:CLR",
			_curTrk + 1, (_curTrk < 3) ? wNames[_wave[_curTrk]] : "DRM", _curStep + 1, nStr);
		canvas.DrawText(6, 224, hud, 3, 3);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = _playStep;
	}
};
