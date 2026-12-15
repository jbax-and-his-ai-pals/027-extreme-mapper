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
// Kernel 5: Mode-7 / Super Scaler Arcade Racer ("Turbo Outrun")
// Palettes:
//   Pal 0: Sky / Horizon / Car Accents (blue/cyan)
//   Pal 1: Synth Sun / Curbs / Boost / Rivals (red/orange/yellow)
//   Pal 2: Coastal Grass / Palms / Terrain (green)
//   Pal 3: Asphalt / Lane Stripes / HUD (gray/white)
// ============================================================================
class MmcxKernelRacer
{
private:
	static constexpr int TrackLen = 1200;

	struct Rival {
		float z;
		float offset; // -0.7 .. +0.7
		float speed;
		uint8_t pal;
		bool passed;
	};

	uint32_t _frame = 0;
	float _curve[TrackLen];
	float _hill[TrackLen];
	Rival _rivals[6];

	float _posZ = 0.0f;
	float _playerX = 0.0f; // -1.7 .. +1.7
	float _speed = 110.0f;
	float _steerLean = 0.0f;
	float _skyScroll = 0.0f;
	uint8_t _nitro = 100;
	uint8_t _lap = 1;
	uint8_t _pos = 7;
	uint8_t _theme = 0; // 0=SUNSET, 1=NEON, 2=CANYON
	uint16_t _score = 0;
	int _bumpTimer = 0;
	bool _paused = false;

	void BuildTrack()
	{
		for(int i = 0; i < TrackLen; i++) {
			float t = (float)i / (float)TrackLen;
			_curve[i] = sinf(t * 6.28318f * 3.0f) * 1.4f + cosf(t * 6.28318f * 7.0f) * 0.7f;
			_hill[i]  = sinf(t * 6.28318f * 4.0f) * 26.0f + cosf(t * 6.28318f * 2.0f) * 14.0f;
		}
	}

	void ResetRivals()
	{
		for(int i = 0; i < 6; i++) {
			_rivals[i] = {
				80.0f + i * 165.0f,
				(i & 1) ? 0.42f : -0.42f,
				1.35f + (i % 3) * 0.22f,
				(uint8_t)((i % 2 == 0) ? 1 : 0),
				false
			};
		}
	}

public:
	void Reset()
	{
		_frame = 0;
		_posZ = 0.0f;
		_playerX = 0.0f;
		_speed = 120.0f;
		_steerLean = 0.0f;
		_skyScroll = 0.0f;
		_nitro = 100;
		_lap = 1;
		_pos = 7;
		_theme = 0;
		_score = 0;
		_bumpTimer = 0;
		_paused = false;
		BuildTrack();
		ResetRivals();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Start) _paused = !_paused;
		if(padNew & MmcxPad::Select) _theme = (uint8_t)((_theme + 1) % 3);

		bool braking = (pad & MmcxPad::Down) != 0;
		bool boosting = ((pad & MmcxPad::B) != 0) && _nitro > 2;

		if(!_paused) {
			_frame++;
			float topSpd = boosting ? 250.0f : ((pad & MmcxPad::A) ? 205.0f : 145.0f);
			if(braking) {
				_speed = std::max(55.0f, _speed - 4.5f);
			} else if(_speed < topSpd) {
				_speed = std::min(topSpd, _speed + (boosting ? 4.0f : 2.2f));
			} else {
				_speed = std::max(topSpd, _speed - 1.5f);
			}

			if(boosting) {
				if((_frame & 1) == 0 && _nitro > 0) _nitro--;
				if((_frame % 6) == 0) sfx |= 0x01;
			} else if((_frame % 4) == 0 && _nitro < 100) {
				_nitro++;
			}

			// Steering
			float steer = 0.0f;
			if(pad & MmcxPad::Left)  steer = -0.055f;
			if(pad & MmcxPad::Right) steer = 0.055f;
			_playerX = std::clamp(_playerX + steer * (_speed / 130.0f), -1.7f, 1.7f);
			_steerLean = _steerLean * 0.7f + steer * 5.0f;

			// Off-road drag
			if(fabsf(_playerX) > 1.12f) {
				_speed = std::max(75.0f, _speed - 1.6f);
			}

			int segIdx = ((int)_posZ) % TrackLen;
			if(segIdx < 0) segIdx += TrackLen;
			float segCurve = _curve[segIdx];
			_playerX = std::clamp(_playerX - segCurve * (_speed / 9500.0f), -1.7f, 1.7f);
			_skyScroll += segCurve * (_speed / 450.0f);

			float prevZ = _posZ;
			_posZ += _speed * 0.024f;
			if(_posZ >= (float)TrackLen) {
				_posZ -= (float)TrackLen;
				_lap++;
				_score += 500;
				sfx |= 0x08;
				for(int i = 0; i < 6; i++) _rivals[i].passed = false;
			}
			(void)prevZ;

			if(_bumpTimer > 0) _bumpTimer--;

			// Update rivals & check overtakes/bumps
			int ahead = 1;
			for(int i = 0; i < 6; i++) {
				Rival& r = _rivals[i];
				r.z += r.speed;
				if(r.z >= (float)TrackLen) r.z -= (float)TrackLen;
				float dz = r.z - _posZ;
				if(dz < -TrackLen * 0.5f) dz += TrackLen;
				if(dz > TrackLen * 0.5f) dz -= TrackLen;
				if(dz > 0.0f) ahead++;

				if(dz > -1.5f && dz < 3.0f && fabsf(_playerX - r.offset) < 0.36f) {
					if(_bumpTimer == 0) {
						_speed = std::max(70.0f, _speed * 0.75f);
						_playerX += (_playerX < r.offset) ? -0.22f : 0.22f;
						_bumpTimer = 18;
						sfx |= 0x04;
					}
				}
				if(dz < -2.0f && dz > -8.0f && !r.passed) {
					r.passed = true;
					_score += 100;
					sfx |= 0x02;
				}
			}
			_pos = (uint8_t)ahead;
		}

		// --- Render ---
		canvas.Clear(0, 0);

		int baseSeg = ((int)_posZ) % TrackLen;
		if(baseSeg < 0) baseSeg += TrackLen;
		float hillOffset = _hill[baseSeg];
		int horizonY = std::clamp(88 - (int)(hillOffset * 0.45f), 58, 114);

		// Skybox + Synthwave Sun
		for(int y = 14; y < horizonY; y++) {
			int sh = (y - 14) / 6;
			for(int x = 0; x < 256; x++) {
				uint8_t c = MmcxCanvas::Dither4x4(x, y, std::clamp(sh, 1, 10));
				if(c > 1) canvas.SetPixel(x, y, (uint8_t)(c - 1), 0);
			}
		}
		int sunX = 128 - ((int)_skyScroll % 256);
		if(sunX < -40) sunX += 256;
		if(sunX > 296) sunX -= 256;
		int sunY = horizonY - 12;
		for(int dy = -22; dy <= 14; dy++) {
			int py = sunY + dy;
			if(py < 14 || py >= horizonY) continue;
			if(dy > 2 && ((py & 3) == 0)) continue; // OutRun sun stripes
			int hw = (int)sqrtf((float)std::max(0, 22 * 22 - dy * dy));
			uint8_t col = (dy < -6) ? 3 : 2;
			canvas.HLine(sunX - hw, sunX + hw, py, col, 1);
		}

		// Parallax mountains
		for(int x = 0; x < 256; x++) {
			int wx = x + (int)_skyScroll;
			int h1 = (int)(12.0f + 9.0f * sinf(wx * 0.04f) + 5.0f * cosf(wx * 0.11f));
			int top = std::max(14, horizonY - h1);
			for(int y = top; y < horizonY; y++) {
				canvas.SetPixel(x, y, (y == top) ? 2 : 1, (_theme == 2) ? 1 : 0);
			}
		}

		// Perspective road rasterizer (horizonY .. 239)
		uint8_t grassPal = (_theme == 2) ? 1 : 2;
		uint8_t roadPal  = (_theme == 1) ? 0 : 3;
		float roadCenterX = 128.0f;
		float curCurve = _curve[baseSeg];

		for(int y = horizonY; y < 240; y++) {
			float dy = (float)(y - horizonY + 1);
			float z = 140.0f / dy; // distance
			float worldZ = _posZ + z;
			int seg = ((int)worldZ) % TrackLen;
			if(seg < 0) seg += TrackLen;

			float curveShift = _curve[seg] * (1.0f - (dy / 160.0f)) * 28.0f + curCurve * (1.0f - dy / 160.0f) * 12.0f;
			float cx = roadCenterX - _playerX * (dy * 0.85f) + curveShift;
			float roadW = 10.0f + dy * 1.35f;
			int rx0 = (int)(cx - roadW * 0.5f);
			int rx1 = (int)(cx + roadW * 0.5f);
			int curbW = std::max(2, (int)(roadW * 0.08f));

			bool alt = (((int)(worldZ * 0.5f)) & 1) == 0;
			// Ground strips
			uint8_t gCol = alt ? 2 : 1;
			if(z > 18.0f) gCol = 1;
			canvas.HLine(0, rx0 - curbW - 1, y, gCol, grassPal);
			canvas.HLine(rx1 + curbW + 1, 255, y, gCol, grassPal);

			// Rumble curbs
			uint8_t cCol = alt ? 3 : 2;
			canvas.HLine(rx0 - curbW, rx0 - 1, y, cCol, 1);
			canvas.HLine(rx1 + 1, rx1 + curbW, y, cCol, 1);

			// Asphalt + center dashed stripe
			canvas.HLine(rx0, rx1, y, 1, roadPal);
			if(alt && roadW > 20.0f) {
				int lw = std::max(1, (int)(roadW * 0.025f));
				canvas.HLine((int)cx - lw, (int)cx + lw, y, 3, roadPal);
			}
		}

		// Roadside props (palms / pylons)
		for(int k = 28; k >= 2; k -= 2) {
			int seg = (baseSeg + k) % TrackLen;
			float dz = (float)k;
			float dy = 140.0f / dz;
			int sy = horizonY + (int)dy;
			if(sy >= 235 || sy <= horizonY + 2) continue;

			float curveShift = _curve[seg] * (1.0f - (dy / 160.0f)) * 28.0f + curCurve * (1.0f - dy / 160.0f) * 12.0f;
			float cx = roadCenterX - _playerX * (dy * 0.85f) + curveShift;
			float roadW = 10.0f + dy * 1.35f;
			int h = std::clamp((int)(dy * 0.55f), 4, 48);
			int w = std::max(2, h / 5);

			for(int side = -1; side <= 1; side += 2) {
				int px = (int)(cx + side * (roadW * 0.72f));
				if(px < 2 || px > 253) continue;
				canvas.FillRect(px - w / 2, sy - h, w, h, 1, (_theme == 1) ? 0 : 2);
				canvas.FillRect(px - h / 3, sy - h, (h * 2) / 3, std::max(2, h / 4), 3, (_theme == 1) ? 1 : 2);
			}
		}

		// Draw rival cars
		for(int i = 0; i < 6; i++) {
			const Rival& r = _rivals[i];
			float dz = r.z - _posZ;
			if(dz < 0.0f) dz += TrackLen;
			if(dz < 2.0f || dz > 45.0f) continue;

			float dy = 140.0f / dz;
			int sy = horizonY + (int)dy;
			if(sy >= 235 || sy <= horizonY + 2) continue;

			int seg = ((int)r.z) % TrackLen;
			float curveShift = _curve[seg] * (1.0f - (dy / 160.0f)) * 28.0f + curCurve * (1.0f - dy / 160.0f) * 12.0f;
			float cx = roadCenterX - (_playerX - r.offset) * (dy * 0.85f) + curveShift;
			int cw = std::clamp((int)(dy * 0.36f), 6, 36);
			int ch = std::max(4, cw / 2);
			int x0 = (int)cx - cw / 2;
			int y0 = sy - ch;
			canvas.FillRect(x0, y0, cw, ch, 2, r.pal);
			canvas.FillRect(x0 + cw / 5, y0 - ch / 3, (cw * 3) / 5, ch / 3, 3, r.pal);
			canvas.FillRect(x0 + 1, sy - 2, std::max(2, cw / 4), 2, 3, 1);
			canvas.FillRect(x0 + cw - std::max(2, cw / 4) - 1, sy - 2, std::max(2, cw / 4), 2, 3, 1);
		}

		// Player turbo coupe (bottom center)
		int carX = 128 + (int)(_steerLean * 12.0f);
		int carY = 204;
		if(fabsf(_playerX) > 1.12f && (_frame & 2)) {
			// Shoulder dust
			canvas.FillRect(carX - 24, 224, 6, 4, 2, 3);
			canvas.FillRect(carX + 18, 224, 6, 4, 2, 3);
		}
		if(boosting) {
			int fl = 6 + (_frame & 3) * 2;
			canvas.FillRect(carX - 12, carY + 22, 5, fl, 3, 1);
			canvas.FillRect(carX + 7, carY + 22, 5, fl, 3, 1);
		}
		// Tires
		canvas.FillRect(carX - 21, carY + 12, 6, 11, 1, 3);
		canvas.FillRect(carX + 15, carY + 12, 6, 11, 1, 3);
		// Body & cockpit
		canvas.FillRect(carX - 18, carY + 6, 36, 16, 2, 1);
		canvas.FillRect(carX - 11, carY, 22, 8, 3, 0);
		canvas.HLine(carX - 16, carX + 16, carY + 12, 3, 1);
		// Tail lights (brighter when braking)
		uint8_t tlCol = braking ? 3 : 2;
		canvas.FillRect(carX - 16, carY + 16, 6, 3, tlCol, 1);
		canvas.FillRect(carX + 10, carY + 16, 6, 3, tlCol, 1);

		// Top HUD bar
		canvas.FillRect(0, 0, 256, 13, 0, 3);
		canvas.HLine(0, 255, 13, 2, 3);
		char hud[64];
		snprintf(hud, sizeof(hud), "SPD:%3u LAP:%u POS:%u NIT:", (unsigned)_speed, _lap, _pos);
		canvas.DrawText(6, 3, hud, 3, 3);
		canvas.DrawRect(188, 3, 56, 7, 2, 0);
		int nBar = (_nitro * 52) / 100;
		if(nBar > 0) canvas.FillRect(190, 5, nBar, 3, 3, boosting ? 1 : 0);

		if(_paused) canvas.DrawText(108, 110, "PAUSED", 3, 3);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = (uint8_t)std::clamp((int)_speed, 0, 255);
	}
};
