#pragma once
#include "pch.h"
#include "NES/Mappers/Homebrew/MmcxCanvas.h"
#include "NES/Mappers/Homebrew/MmcxKernels.h"
#include "NES/Mappers/Homebrew/MmcxMusic.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>

// ============================================================================
// Kernel 11: Starling Murmuration Boids ("Murmuration")
// Up to 1200 boids (separation / alignment / cohesion over a spatial hash grid),
// with startle waves that ripple through the flock when the hawk dives.
// Birds and the landscape are silhouettes in color 0, so they sit on any palette:
// each scanline picks the palette whose 3 colors bracket its sky gradient level.
//   Pal 0: Upper sky  (navy / indigo / purple)
//   Pal 1: Mid sky    (purple / magenta / pink)
//   Pal 2: Low sky    (pink / salmon / orange)
//   Pal 3: Horizon, sun & HUD (orange / gold / pale yellow)
// ============================================================================
class MmcxKernelFlock
{
private:
	static constexpr int MaxBirds = 1200;
	static constexpr int Horizon = 186;
	static constexpr int HudH = 10;
	static constexpr int Cell = 16;
	static constexpr int GridW = 256 / Cell + 1;
	static constexpr int GridH = 240 / Cell + 1;

	struct Bird { float x, y, vx, vy; uint8_t depth; uint8_t startle; uint8_t flap; int16_t next; };

	Bird _b[MaxBirds];
	int _n = 0;
	int _target = 800;
	int16_t _grid[GridH][GridW];

	float _hx = 200, _hy = 60, _hvx = 0, _hvy = 0;
	int _screechCd = 0;
	int _screechFx = 0;
	int _idle = 0;
	int _diveTimer = 0;
	uint16_t _caught = 0;
	uint8_t _sizeSel = 1;
	bool _paused = false;

	uint32_t _frame = 0;
	uint32_t _rng = 0xC0FFEE11;
	float _t = 0;

	// Sky level per row (0..8 across the 9-step ramp) and the ripple offsets of the lake
	float _rowLevel[240];
	uint8_t _hill[256];
	uint8_t _tree[256];

	MmcxMusic _music;

	float Rand01()
	{
		_rng ^= _rng << 13;
		_rng ^= _rng >> 17;
		_rng ^= _rng << 5;
		return (float)(_rng & 0xFFFFFF) / 16777216.0f;
	}

	void SpawnBird(Bird& b, bool edge)
	{
		if(edge) {
			bool left = Rand01() < 0.5f;
			b.x = left ? -4.0f : 260.0f;
			b.y = 30.0f + Rand01() * 90.0f;
			b.vx = left ? 2.0f : -2.0f;
		} else {
			float a = Rand01() * 6.2831853f, r = sqrtf(Rand01()) * 45.0f;
			b.x = 128.0f + cosf(a) * r * 1.6f;
			b.y = 90.0f + sinf(a) * r * 0.7f;
			b.vx = 1.6f + Rand01() * 0.4f;
		}
		b.vy = (Rand01() - 0.5f) * 0.8f;
		b.depth = (uint8_t)(Rand01() * 255.0f);
		b.startle = 0;
		b.flap = (uint8_t)(Rand01() * 255.0f);
	}

	void SetFlockSize(int n)
	{
		n = std::clamp(n, 50, MaxBirds);
		for(int i = _n; i < n; i++) SpawnBird(_b[i], false);
		_n = n;
		_target = n;
	}

	void BuildScenery()
	{
		for(int y = 0; y < 240; y++) {
			float t = std::clamp((float)(y - HudH) / (float)(Horizon - HudH), 0.0f, 1.0f);
			_rowLevel[y] = 0.15f + powf(t, 1.3f) * 6.7f;
		}
		for(int x = 0; x < 256; x++) {
			float fx = (float)x;
			float h = 10.0f + 6.0f * sinf(fx * 0.021f + 1.3f) + 4.0f * sinf(fx * 0.057f) + 2.5f * sinf(fx * 0.13f + 0.4f);
			if(x > 150) h -= (x - 150) * 0.09f; // land slopes down toward the lake
			_hill[x] = (uint8_t)std::clamp((int)h, 0, 40);
			_tree[x] = 0;
		}
		// Scattered pines on the ridge (left half only)
		for(int k = 0; k < 9; k++) {
			int tx = 8 + k * 16 + (int)(Rand01() * 9.0f);
			int th = 7 + (int)(Rand01() * 9.0f);
			for(int dx = -4; dx <= 4; dx++) {
				int x = tx + dx;
				if(x < 0 || x > 255) continue;
				int h = th - abs(dx) * th / 5;
				_tree[x] = (uint8_t)std::max<int>(_tree[x], h);
			}
		}
	}

	// Palette for a sky level: each palette spans two steps of the 9-step ramp
	static inline uint8_t PalForLevel(float lvl) { return (uint8_t)std::clamp((int)(lvl * 0.5f), 0, 3); }

	void SimulateFlock()
	{
		// Roost target wanders in a slow Lissajous so the flock keeps folding
		float rx = 128.0f + 78.0f * sinf(_t * 0.31f) + 20.0f * sinf(_t * 0.83f);
		float ry = 86.0f + 34.0f * sinf(_t * 0.47f + 1.0f);

		for(int y = 0; y < GridH; y++) for(int x = 0; x < GridW; x++) _grid[y][x] = -1;
		for(int i = 0; i < _n; i++) {
			int gx = std::clamp((int)_b[i].x / Cell, 0, GridW - 1);
			int gy = std::clamp((int)_b[i].y / Cell, 0, GridH - 1);
			_b[i].next = _grid[gy][gx];
			_grid[gy][gx] = (int16_t)i;
		}

		const float R = 13.0f, R2 = R * R, Sep2 = 5.0f * 5.0f;
		for(int i = 0; i < _n; i++) {
			Bird& b = _b[i];
			float ax = 0, ay = 0, cx = 0, cy = 0, avx = 0, avy = 0, sx = 0, sy = 0;
			int cnt = 0;
			uint8_t maxStartle = 0;
			int gx = std::clamp((int)b.x / Cell, 0, GridW - 1);
			int gy = std::clamp((int)b.y / Cell, 0, GridH - 1);
			for(int oy = -1; oy <= 1; oy++) {
				int yy = gy + oy;
				if(yy < 0 || yy >= GridH) continue;
				for(int ox = -1; ox <= 1; ox++) {
					int xx = gx + ox;
					if(xx < 0 || xx >= GridW) continue;
					for(int j = _grid[yy][xx]; j >= 0 && cnt < 24; j = _b[j].next) {
						if(j == i) continue;
						const Bird& o = _b[j];
						float dx = o.x - b.x, dy = o.y - b.y;
						float d2 = dx * dx + dy * dy;
						if(d2 > R2) continue;
						cnt++;
						cx += o.x; cy += o.y;
						avx += o.vx; avy += o.vy;
						if(d2 < Sep2 && d2 > 0.01f) {
							float inv = 1.0f / d2;
							sx -= dx * inv;
							sy -= dy * inv;
						}
						if(o.startle > maxStartle) maxStartle = o.startle;
					}
				}
			}
			if(cnt > 0) {
				float inv = 1.0f / cnt;
				ax += (cx * inv - b.x) * 0.0035f;
				ay += (cy * inv - b.y) * 0.0035f;
				ax += (avx * inv - b.vx) * 0.055f;
				ay += (avy * inv - b.vy) * 0.055f;
				ax += sx * 0.55f;
				ay += sy * 0.55f;
			}
			// Startle wave: fear spreads from neighbor to neighbor, fading as it goes
			if(maxStartle > b.startle + 3) b.startle = (uint8_t)(maxStartle - 3);

			// Roost pull, stronger when far away
			float tx = rx - b.x, ty = ry - b.y;
			float td = sqrtf(tx * tx + ty * ty) + 1.0f;
			float pull = 0.0006f + std::min(0.02f, td * 0.00004f);
			ax += tx * pull;
			ay += ty * pull;

			// Hawk avoidance
			float hx = b.x - _hx, hy = b.y - _hy;
			float hd2 = hx * hx + hy * hy;
			float fear = 42.0f + (_screechFx > 0 ? 50.0f : 0.0f);
			if(hd2 < fear * fear) {
				float hd = sqrtf(hd2) + 0.5f;
				float k = (1.0f - hd / fear) * 0.55f;
				ax += hx / hd * k;
				ay += hy / hd * k;
				b.startle = 40;
				if(hd < 3.5f && _diveTimer > 0) {
					// Caught! Respawn from the screen edge later
					_caught++;
					_music.Sting(84, 14, 1, -3);
					SpawnBird(b, true);
					continue;
				}
			}

			// Soft bounds: stay above the land and inside the frame
			if(b.y < HudH + 10) ay += 0.08f;
			if(b.y > Horizon - 22) ay -= 0.06f + (b.y - (Horizon - 22)) * 0.01f;
			if(b.x < 10) ax += 0.06f;
			if(b.x > 246) ax -= 0.06f;

			b.vx += ax;
			b.vy += ay;
			float sp = sqrtf(b.vx * b.vx + b.vy * b.vy);
			float maxSp = b.startle ? 3.3f : 2.3f;
			float minSp = 1.1f;
			if(sp > maxSp) { b.vx *= maxSp / sp; b.vy *= maxSp / sp; }
			else if(sp < minSp && sp > 0.001f) { b.vx *= minSp / sp; b.vy *= minSp / sp; }
			b.x += b.vx;
			b.y += b.vy;
			if(b.startle > 0) b.startle--;
			b.flap += (uint8_t)(b.startle ? 40 : 22);
		}
	}

	void MoveHawk(uint8_t pad, uint8_t padNew)
	{
		bool human = (pad & (MmcxPad::Up | MmcxPad::Down | MmcxPad::Left | MmcxPad::Right | MmcxPad::A | MmcxPad::B)) != 0;
		if(human) _idle = 0; else if(_idle < 100000) _idle++;

		float ax = 0, ay = 0;
		bool dive = false;
		if(_idle < 240) {
			if(pad & MmcxPad::Left)  ax -= 0.32f;
			if(pad & MmcxPad::Right) ax += 0.32f;
			if(pad & MmcxPad::Up)    ay -= 0.32f;
			if(pad & MmcxPad::Down)  ay += 0.32f;
			dive = (pad & MmcxPad::A) != 0;
			if((padNew & MmcxPad::B) && _screechCd == 0) {
				_screechCd = 150;
				_screechFx = 24;
				_music.Sting(91, 24, 0, -4);
			}
		} else {
			// Autopilot: circle high, then stoop on the flock's densest neighborhood
			float fx = 0, fy = 0;
			int k = 0;
			for(int i = (int)(_frame % 7); i < _n; i += 7) { fx += _b[i].x; fy += _b[i].y; k++; }
			if(k) { fx /= k; fy /= k; }
			int phase = (int)(_frame % 420);
			float gx, gy;
			if(phase < 260) {
				gx = 128.0f + 100.0f * cosf(_frame * 0.017f);
				gy = 32.0f + 10.0f * sinf(_frame * 0.031f);
			} else {
				gx = fx; gy = fy;
				dive = true;
			}
			float dx = gx - _hx, dy = gy - _hy;
			float d = sqrtf(dx * dx + dy * dy) + 0.01f;
			ax = dx / d * 0.3f;
			ay = dy / d * 0.3f;
		}
		if(dive) _diveTimer = 8;
		_hvx = (_hvx + ax) * 0.93f;
		_hvy = (_hvy + ay) * 0.93f;
		float maxSp = (_diveTimer > 0) ? 4.6f : 2.8f;
		float sp = sqrtf(_hvx * _hvx + _hvy * _hvy);
		if(sp > maxSp) { _hvx *= maxSp / sp; _hvy *= maxSp / sp; }
		_hx = std::clamp(_hx + _hvx, 4.0f, 252.0f);
		_hy = std::clamp(_hy + _hvy, (float)HudH + 4.0f, (float)Horizon - 8.0f);
		if(_diveTimer > 0) _diveTimer--;
		if(_screechCd > 0) _screechCd--;
		if(_screechFx > 0) {
			_screechFx--;
			for(int i = 0; i < _n; i++) {
				float dx = _b[i].x - _hx, dy = _b[i].y - _hy;
				if(dx * dx + dy * dy < 90.0f * 90.0f) _b[i].startle = 40;
			}
		}
	}

	// ---------------- Rendering ----------------
	void Render(MmcxCanvas& c)
	{
		static constexpr uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
		const float sunX = 196.0f, sunY = (float)Horizon - 10.0f, sunR = 19.0f;

		// Sky: each row dithers between two adjacent ramp steps inside one palette
		for(int y = HudH; y < Horizon; y++) {
			float base = _rowLevel[y];
			uint8_t pal = PalForLevel(base);
			float lo = pal * 2.0f, hi = lo + 2.0f;
			for(int col = 0; col < 32; col++) c.SetSliverAttr(col, y, pal);
			// thin cloud streaks drift slowly
			float cloud = sinf(y * 0.9f + _t * 0.05f) * sinf(y * 0.23f + 2.0f);
			for(int x = 0; x < 256; x++) {
				float lvl = base;
				float dx = (x - sunX), dy = (y - sunY) * 1.1f;
				float d2 = dx * dx + dy * dy;
				if(d2 < sunR * sunR) lvl = 9.0f;
				else lvl += 700.0f / (d2 + 700.0f) + (d2 < 34.0f * 34.0f ? 0.4f : 0.0f);
				if(cloud > 0.55f) {
					float wob = sinf(x * 0.035f + y * 0.7f + _t * 0.08f);
					if(wob > 0.15f) lvl -= 1.1f * (cloud - 0.55f) * 4.0f;
				}
				lvl = std::clamp(lvl, lo, hi);
				float f = lvl - lo; // 0..2 within palette colors 1..3
				int step = (int)f;
				float frac = f - step;
				uint8_t color = (uint8_t)(1 + step);
				if(color < 3 && frac * 16.0f > bayer[y & 3][x & 3]) color++;
				c.SetPixel(x, y, color, pal, false);
			}
		}

		// Lake below the horizon mirrors the sky with ripples; land silhouettes in color 0
		for(int y = Horizon; y < 240; y++) {
			int my = Horizon - (y - Horizon) * 2 / 3 - 1;
			my = std::clamp(my, HudH, Horizon - 1);
			float base = _rowLevel[my];
			uint8_t pal = PalForLevel(base);
			float lo = pal * 2.0f;
			for(int col = 0; col < 32; col++) c.SetSliverAttr(col, y, pal);
			int ripple = (int)(sinf(y * 0.8f + _t * 0.9f) * (1.0f + (y - Horizon) * 0.05f));
			for(int x = 0; x < 256; x++) {
				int sx = x + ripple;
				float dx = (sx - sunX), dy = (my - sunY) * 1.1f;
				float d2 = dx * dx + dy * dy;
				float lvl = base - 1.6f + 900.0f / (d2 + 900.0f);
				if(d2 < sunR * sunR && ((y + (int)(_t * 0.5f)) % 3) != 0) lvl = 9.0f;
				lvl = std::clamp(lvl, lo, lo + 2.0f);
				float f = lvl - lo;
				int step = (int)f;
				uint8_t color = (uint8_t)(1 + step);
				if(color < 3 && (f - step) * 16.0f > bayer[y & 3][x & 3]) color++;
				if(((y + x / 7 + (int)_t) & 7) == 0 && color > 1) color--; // water streaks
				c.SetPixel(x, y, color, pal, false);
			}
		}

		// Ridge, pines and the shoreline in silhouette
		for(int x = 0; x < 256; x++) {
			int top = Horizon - _hill[x] - _tree[x];
			int bottom = Horizon + (x < 150 ? 6 + _hill[x] / 3 : (int)std::max(0.0f, 6.0f - (x - 150) * 0.12f));
			for(int y = top; y < bottom && y < 240; y++) c.SetPixel(x, y, 0, 0, false);
		}

		// Birds: far ones are single pixels, near ones flap as 3-pixel chevrons
		for(int i = 0; i < _n; i++) {
			const Bird& b = _b[i];
			int x = (int)b.x, y = (int)b.y;
			if(x < 1 || x > 254 || y < HudH + 1 || y > 238) continue;
			c.SetPixel(x, y, 0, 0, false);
			if(b.depth > 150) {
				int wing = (b.flap & 0x80) ? -1 : 1;
				c.SetPixel(x - 1, y + wing, 0, 0, false);
				c.SetPixel(x + 1, y + wing, 0, 0, false);
				if(b.depth > 225) {
					c.SetPixel(x - 2, y + wing * 2, 0, 0, false);
					c.SetPixel(x + 2, y + wing * 2, 0, 0, false);
				}
			}
		}

		// Hawk: big swept-wing silhouette, tucked when diving
		{
			int x = (int)_hx, y = (int)_hy;
			bool tuck = _diveTimer > 0;
			int flap = ((_frame >> 3) & 1) ? 1 : 0;
			for(int dx = -7; dx <= 7; dx++) {
				int adx = abs(dx);
				if(tuck && adx > 4) continue;
				int wy = tuck ? adx / 2 : (adx * (flap ? 1 : -1)) / 3;
				c.SetPixel(x + dx, y + wy, 0, 0, false);
				if(adx < 5) c.SetPixel(x + dx, y + wy + 1, 0, 0, false);
			}
			c.VLine(x, y - 2, y + 3, 0, 0);
			c.SetPixel(x - 1, y + 3, 0, 0, false);
			c.SetPixel(x + 1, y + 3, 0, 0, false);
			if(_screechFx > 0) {
				int r = (24 - _screechFx) * 4;
				for(int a = 0; a < 40; a++) {
					float ang = a * 0.157f;
					c.SetPixel(x + (int)(cosf(ang) * r), y + (int)(sinf(ang) * r * 0.8f), 0, 0, false);
				}
			}
		}

		// HUD bar
		c.FillRect(0, 0, 256, HudH, 0, 3);
		char hud[64];
		static const char* sizes[3] = { "400", "800", "1200" };
		snprintf(hud, sizeof(hud), "MURMURATION  BIRDS:%s  CAUGHT:%u  %s", sizes[_sizeSel], (unsigned)_caught,
			_idle >= 240 ? "AUTO HAWK" : "YOUR HAWK");
		c.DrawText(3, 2, hud, 3, 3);
		if(_frame < 480 && _idle >= 240) {
			c.DrawText(4, 230, "DPAD:FLY  A:DIVE  B:SCREECH  SEL:FLOCK", 0, 3);
		}
	}

	void SetupMusic()
	{
		// Gentle 3/4 waltz in D major: bass on 1, arpeggio on 2 & 3, long lead notes
		static constexpr uint8_t roots[8] = { 38, 45, 47, 43, 38, 45, 43, 45 };
		static constexpr uint8_t leadN[8] = { 74, 73, 71, 67, 66, 69, 71, 73 };
		_music.Clear();
		_music.SetTempo(11);
		_music.SetVoice(0, 2, 10, 0);
		_music.SetVoice(1, 2, 8, 6);
		_music.SetVoice(2, 3, 5, 3);
		for(int bar = 0; bar < 8; bar++) {
			int r = roots[bar];
			bool minor = (r == 47);
			int third = minor ? 3 : 4;
			for(int beat = 0; beat < 6; beat++) {
				uint8_t bass = (beat == 0) ? (uint8_t)r : 0;
				uint8_t lead = (beat == 0) ? leadN[bar] : (beat == 3 && (bar & 1) ? (uint8_t)(leadN[bar] - 2) : 0);
				static constexpr int arpOff[6] = { 12, 19, 24, 12 + 99, 19, 24 };
				int a = arpOff[beat];
				uint8_t arp = (a > 90) ? (uint8_t)(r + 12 + third) : (uint8_t)(r + a);
				uint8_t drum = (beat == 0) ? 1 : ((beat == 2 || beat == 4) ? 3 : 0);
				_music.Add(bass, lead, arp, drum);
			}
		}
	}

public:
	void Reset()
	{
		_frame = 0;
		_rng = 0xC0FFEE11;
		_t = 0;
		_n = 0;
		_caught = 0;
		_sizeSel = 1;
		_idle = 100000;
		_hx = 200; _hy = 40; _hvx = _hvy = 0;
		_screechCd = _screechFx = _diveTimer = 0;
		_paused = false;
		BuildScenery();
		SetFlockSize(800);
		SetupMusic();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;
		_frame++;

		if(padNew & MmcxPad::Select) {
			static constexpr int sizes[3] = { 400, 800, 1200 };
			_sizeSel = (uint8_t)((_sizeSel + 1) % 3);
			if(sizes[_sizeSel] < _n) _n = sizes[_sizeSel];
			SetFlockSize(sizes[_sizeSel]);
			sfx |= 0x02;
		}
		if(padNew & MmcxPad::Start) {
			_paused = !_paused;
			sfx |= 0x02;
		}

		uint16_t caughtBefore = _caught;
		if(!_paused) {
			_t += 1.0f;
			MoveHawk(pad, padNew);
			SimulateFlock();
		}
		if(_caught != caughtBefore) sfx |= 0x04;
		if(_screechFx == 23) sfx |= 0x10;

		Render(canvas);
		_music.Step(mailbox, sfx);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = (uint8_t)(_caught & 0xFF);
		mailbox[0x12] = _sizeSel;
	}
};
