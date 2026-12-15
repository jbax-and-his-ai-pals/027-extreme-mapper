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
// Kernel 10: Sub-stepped Physics Pinball Table ("Neon Pinball")
// 8 physics substeps per frame: capsule flippers with surface velocity, pop
// bumpers, slingshots, drop-target bank, rollover lanes, saucer, ball save.
// Attract mode: an autoplay pilot flips until the player touches a flipper.
// Palettes (color 3 is white in all four, so the ball never changes a sliver):
//   Pal 0: Playfield & rails (navy / sky blue / white)
//   Pal 1: Bumpers & slingshots (crimson / orange / white)
//   Pal 2: Targets, lanes, saucer (forest / lime / white)
//   Pal 3: Flippers & HUD (navy / gold / white)
// ============================================================================
class MmcxKernelPinball
{
private:
	static constexpr int Substeps = 8;
	static constexpr float BallR = 3.5f;
	static constexpr float Gravity = 0.12f;
	static constexpr float MaxSpeed = 13.0f;
	static constexpr int TableRight = 182;

	enum SegKind : uint8_t { Wall = 0, Sling = 1, Drop = 2, Standup = 3, Gate = 4, Plunger = 5 };
	struct Seg { float x0, y0, x1, y1; SegKind kind; uint8_t id; };
	struct Bumper { float x, y, r; int flash; };
	struct Flipper { float px, py, len, rest, up, ang, omega; bool held; int aiHold; };

	Seg _segs[96];
	int _nseg = 0;
	Bumper _bump[3];
	Flipper _flip[2];

	bool _dropUp[4] = {};
	int _dropFlash = 0;
	bool _laneLit[3] = {};
	int _laneFlash = 0;
	int _slingFlash[2] = {};
	int _standFlash = 0;

	float _bx = 0, _by = 0, _bvx = 0, _bvy = 0;
	bool _inLane = true;
	int _saucerHold = 0;
	int _state = 0; // 0 = on plunger, 1 = rolling, 2 = drained pause, 3 = game over
	int _stateTimer = 0;
	float _plunge = 0.0f;
	int _ballSave = 0;
	bool _saveUsed = false; // ball save fires once per ball
	int _ballAge = 0;

	uint32_t _score = 0;
	uint32_t _hiScore = 25000;
	uint8_t _ball = 1;
	uint8_t _mult = 1;
	int _combo = 0;
	int _comboTimer = 0;
	bool _autoplay = true;
	int _msgTimer = 0;
	char _msg[20] = {};

	uint32_t _frame = 0;
	uint32_t _rng = 0x1234ABCD;
	uint8_t _sfx = 0;
	MmcxMusic _music;

	float Rand01()
	{
		_rng ^= _rng << 13;
		_rng ^= _rng >> 17;
		_rng ^= _rng << 5;
		return (float)(_rng & 0xFFFFFF) / 16777216.0f;
	}

	void AddSeg(float x0, float y0, float x1, float y1, SegKind kind = Wall, uint8_t id = 0)
	{
		if(_nseg < 96) _segs[_nseg++] = { x0, y0, x1, y1, kind, id };
	}

	void Message(const char* m, int frames = 90)
	{
		snprintf(_msg, sizeof(_msg), "%s", m);
		_msgTimer = frames;
	}

	void AddScore(uint32_t pts)
	{
		_score += pts * _mult;
		if(_score > _hiScore) _hiScore = _score;
	}

	void BuildTable()
	{
		_nseg = 0;
		// Top arch: half-ellipse from the left wall over to the plunger lane
		const int arcN = 20;
		float px = 8, py = 60;
		for(int i = 1; i <= arcN; i++) {
			float a = 3.14159265f * (1.0f - (float)i / arcN);
			float x = 93.0f + 85.0f * cosf(a);
			float y = 60.0f - 48.0f * sinf(a);
			AddSeg(px, py, x, y);
			px = x; py = y;
		}
		AddSeg(8, 60, 8, 172);        // left wall
		AddSeg(178, 60, 178, 240);    // outer right wall (plunger lane)
		AddSeg(164, 72, 164, 240);    // inner lane wall
		AddSeg(164, 232, 178, 232, Plunger);
		AddSeg(164, 72, 178, 63, Gate); // one-way gate, solid once the ball is in play

		// Inlane guides down to the flipper pivots
		AddSeg(8, 172, 48, 203);
		AddSeg(164, 172, 124, 203);

		// Slingshots (kick face = the long edge facing the center)
		AddSeg(22, 158, 22, 180);
		AddSeg(22, 180, 40, 191);
		AddSeg(22, 158, 40, 191, Sling, 0);
		AddSeg(150, 158, 150, 180);
		AddSeg(150, 180, 132, 191);
		AddSeg(150, 158, 132, 191, Sling, 1);

		// Top lane separators
		for(int i = 0; i < 4; i++) {
			float x = 56.0f + i * 20.0f;
			AddSeg(x, 28, x, 42);
		}

		// Drop-target bank (right side, faces left)
		for(int i = 0; i < 4; i++) {
			float y = 92.0f + i * 11.0f;
			AddSeg(150, y, 150, y + 9, Drop, (uint8_t)i);
		}
		// Standup target (left side, faces right)
		AddSeg(15, 100, 15, 118, Standup, 0);

		_bump[0] = { 62, 80, 9, 0 };
		_bump[1] = { 110, 80, 9, 0 };
		_bump[2] = { 86, 106, 9, 0 };

		_flip[0] = { 52, 206, 29, 0.52f, -0.50f, 0.52f, 0, false, 0 };
		_flip[1] = { 120, 206, 29, 3.14159265f - 0.52f, 3.14159265f + 0.50f, 3.14159265f - 0.52f, 0, false, 0 };
	}

	void ResetDrops() { for(bool& d : _dropUp) d = true; }

	void NewGame()
	{
		_score = 0;
		_ball = 1;
		_mult = 1;
		_saveUsed = false;
		for(bool& l : _laneLit) l = false;
		ResetDrops();
		ServeBall();
	}

	void ServeBall()
	{
		_bx = 171.0f;
		_by = 228.0f;
		_bvx = _bvy = 0;
		_inLane = true;
		_state = 0;
		_stateTimer = 0;
		_plunge = 0;
		_saucerHold = 0;
		_ballAge = 0;
		_ballSave = 0;
	}

	bool CapsuleHit(float ax, float ay, float bx, float by, float rad, float& nx, float& ny, float& pen, float& cx, float& cy) const
	{
		float dx = bx - ax, dy = by - ay;
		float l2 = dx * dx + dy * dy;
		float t = l2 > 0 ? ((_bx - ax) * dx + (_by - ay) * dy) / l2 : 0.0f;
		t = std::clamp(t, 0.0f, 1.0f);
		cx = ax + dx * t;
		cy = ay + dy * t;
		float ex = _bx - cx, ey = _by - cy;
		float d2 = ex * ex + ey * ey;
		float R = rad + BallR;
		if(d2 >= R * R) return false;
		float d = sqrtf(d2);
		if(d < 1e-4f) {
			float l = sqrtf(l2);
			nx = -dy / l; ny = dx / l;
		} else {
			nx = ex / d; ny = ey / d;
		}
		pen = R - d;
		return true;
	}

	// Push out and reflect relative to a moving surface (svx, svy)
	void Resolve(float nx, float ny, float pen, float e, float svx = 0, float svy = 0)
	{
		_bx += nx * pen;
		_by += ny * pen;
		float rvx = _bvx - svx, rvy = _bvy - svy;
		float vn = rvx * nx + rvy * ny;
		if(vn < 0) {
			rvx -= (1.0f + e) * vn * nx;
			rvy -= (1.0f + e) * vn * ny;
			// slight tangential friction
			float tx = -ny, ty = nx;
			float vt = rvx * tx + rvy * ty;
			rvx -= vt * 0.015f * tx;
			rvy -= vt * 0.015f * ty;
			_bvx = rvx + svx;
			_bvy = rvy + svy;
		}
	}

	void Hit(int bonus, int sting, uint8_t sfxBit)
	{
		if(_comboTimer > 0) _combo = std::min(_combo + 1, 12); else _combo = 0;
		_comboTimer = 50;
		AddScore((uint32_t)bonus);
		_music.Sting(sting + _combo, 10, 1, 0);
		_sfx |= sfxBit;
	}

	void PhysicsSubstep()
	{
		const float dt = 1.0f / Substeps;

		// Flippers rotate toward their target
		for(int i = 0; i < 2; i++) {
			Flipper& f = _flip[i];
			float target = f.held ? f.up : f.rest;
			float spd = f.held ? 0.055f : 0.03f;
			float prev = f.ang;
			if(f.ang < target) f.ang = std::min(target, f.ang + spd);
			else if(f.ang > target) f.ang = std::max(target, f.ang - spd);
			f.omega = (f.ang - prev) * Substeps; // rad per frame
		}

		if(_saucerHold > 0) return;

		_bvy += Gravity * dt;
		_bx += _bvx * dt;
		_by += _bvy * dt;

		if(_inLane && _bx < 160.0f) _inLane = false;

		float nx, ny, pen, cx, cy;
		for(int i = 0; i < _nseg; i++) {
			const Seg& s = _segs[i];
			if(s.kind == Gate && _inLane) continue;
			if(s.kind == Drop && !_dropUp[s.id]) continue;
			if(!CapsuleHit(s.x0, s.y0, s.x1, s.y1, 0.6f, nx, ny, pen, cx, cy)) continue;
			float vin = -(_bvx * nx + _bvy * ny);
			switch(s.kind) {
				case Sling:
					Resolve(nx, ny, pen, 0.5f);
					if(vin > 0.8f) {
						_bvx += nx * 3.4f;
						_bvy += ny * 3.4f;
						_slingFlash[s.id] = 8;
						Hit(110, 72, 0x04);
					}
					break;
				case Drop:
					Resolve(nx, ny, pen, 0.45f);
					if(vin > 0.6f) {
						_dropUp[s.id] = false;
						Hit(750, 67, 0x02);
						bool all = true;
						for(bool d : _dropUp) all &= !d;
						if(all) {
							AddScore(5000);
							_mult = (uint8_t)std::min(5, _mult + 1);
							Message("TARGETS X UP");
							_dropFlash = 60;
							_sfx |= 0x10;
							ResetDrops();
						}
					}
					break;
				case Standup:
					Resolve(nx, ny, pen, 0.55f);
					if(vin > 0.6f) {
						_standFlash = 12;
						Hit(500, 64, 0x02);
						for(bool& l : _laneLit) { if(!l) { l = true; break; } }
					}
					break;
				case Plunger:
					Resolve(nx, ny, pen, 0.2f);
					break;
				default:
					Resolve(nx, ny, pen, 0.5f);
					break;
			}
		}

		// Pop bumpers
		for(int i = 0; i < 3; i++) {
			Bumper& b = _bump[i];
			float dx = _bx - b.x, dy = _by - b.y;
			float d2 = dx * dx + dy * dy;
			float R = b.r + BallR;
			if(d2 < R * R) {
				float d = std::max(0.01f, sqrtf(d2));
				float bnx = dx / d, bny = dy / d;
				Resolve(bnx, bny, R - d, 0.6f);
				_bvx += bnx * 4.2f;
				_bvy += bny * 4.2f;
				if(b.flash < 6) {
					b.flash = 10;
					Hit(100, 76 + i * 4, 0x02);
				}
			}
		}

		// Flippers (capsules with surface velocity from rotation)
		for(int i = 0; i < 2; i++) {
			Flipper& f = _flip[i];
			float tx = f.px + cosf(f.ang) * f.len, ty = f.py + sinf(f.ang) * f.len;
			if(CapsuleHit(f.px, f.py, tx, ty, 3.2f, nx, ny, pen, cx, cy)) {
				float svx = -f.omega * (cy - f.py);
				float svy = f.omega * (cx - f.px);
				Resolve(nx, ny, pen, 0.25f, svx, svy);
			}
		}

		// Rollover lanes
		for(int i = 0; i < 3; i++) {
			float lx = 66.0f + i * 20.0f;
			if(fabsf(_bx - lx) < 5.0f && fabsf(_by - 36.0f) < 4.0f && !_laneLit[i]) {
				_laneLit[i] = true;
				Hit(250, 79, 0x02);
				if(_laneLit[0] && _laneLit[1] && _laneLit[2]) {
					_mult = (uint8_t)std::min(5, _mult + 1);
					AddScore(3000);
					Message("LANES X UP");
					_laneFlash = 60;
					_sfx |= 0x10;
					for(bool& l : _laneLit) l = false;
				}
			}
		}

		// Saucer capture
		{
			float dx = _bx - 86.0f, dy = _by - 146.0f;
			float spd2 = _bvx * _bvx + _bvy * _bvy;
			if(dx * dx + dy * dy < 16.0f && spd2 < 16.0f) {
				_bx = 86.0f;
				_by = 146.0f;
				_bvx = _bvy = 0;
				_saucerHold = 70;
				AddScore(2500);
				Message("SAUCER 2500");
				_music.Sting(60, 60, 0, 1);
				_sfx |= 0x08;
			}
		}

		float sp2 = _bvx * _bvx + _bvy * _bvy;
		if(sp2 > MaxSpeed * MaxSpeed) {
			float k = MaxSpeed / sqrtf(sp2);
			_bvx *= k;
			_bvy *= k;
		}
	}

	void Pilot(uint8_t pad, uint8_t padNew)
	{
		bool human = (pad & (MmcxPad::Left | MmcxPad::Right | MmcxPad::A | MmcxPad::B | MmcxPad::Down)) != 0;
		if(human && _autoplay) {
			_autoplay = false;
			NewGame();
			Message("PLAYER UP");
		}

		if(!_autoplay) {
			_flip[0].held = (pad & (MmcxPad::Left | MmcxPad::B)) != 0;
			_flip[1].held = (pad & (MmcxPad::Right | MmcxPad::A)) != 0;
			// Lane change: flipper presses rotate the lit lanes
			if(padNew & (MmcxPad::Left | MmcxPad::B)) { bool t = _laneLit[0]; _laneLit[0] = _laneLit[1]; _laneLit[1] = _laneLit[2]; _laneLit[2] = t; }
			if(padNew & (MmcxPad::Right | MmcxPad::A)) { bool t = _laneLit[2]; _laneLit[2] = _laneLit[1]; _laneLit[1] = _laneLit[0]; _laneLit[0] = t; }
			if(_state == 0) {
				if(pad & MmcxPad::Down) {
					_plunge = std::min(1.0f, _plunge + 0.025f);
				} else if(_plunge > 0.05f) {
					Launch(_plunge);
				}
				if(padNew & MmcxPad::Start) Launch(0.8f);
			}
			return;
		}

		// Autoplay pilot
		for(int i = 0; i < 2; i++) {
			Flipper& f = _flip[i];
			bool side = (i == 0) ? (_bx < 88.0f) : (_bx > 84.0f);
			float dx = _bx - f.px, dy = _by - f.py;
			bool near = side && dy > -20.0f && dy < 12.0f && fabsf(dx) < 34.0f && _bvy > -0.5f;
			if(near && f.aiHold == 0 && _state == 1) {
				// The pilot fumbles now and then, so attract mode cycles through drains and game over
				f.aiHold = (Rand01() < 0.88f) ? 14 : -30;
			}
			f.held = f.aiHold > 0;
			if(f.aiHold > 0) f.aiHold--;
			else if(f.aiHold < 0) f.aiHold++;
		}
		if(_state == 0) {
			_plunge = std::min(1.0f, _plunge + 0.02f);
			if(_plunge >= 0.55f + 0.4f * Rand01() || _plunge >= 1.0f) Launch(_plunge);
		}
	}

	void Launch(float power)
	{
		_bvy = -(7.2f + power * 4.0f);
		_bvx = 0;
		_state = 1;
		_plunge = 0;
		_ballSave = _saveUsed ? 0 : 360;
		_sfx |= 0x10;
	}

	// ---------------- Rendering ----------------
	static inline bool BayerLit(int x, int y, int density)
	{
		static constexpr uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
		return bayer[y & 3][x & 3] < density;
	}

	void FillCircle(MmcxCanvas& c, float cx, float cy, float r, uint8_t color, uint8_t pal, bool setAttr = true)
	{
		int r0 = (int)ceilf(r);
		for(int y = (int)cy - r0; y <= (int)cy + r0; y++) {
			for(int x = (int)cx - r0; x <= (int)cx + r0; x++) {
				float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
				if(dx * dx + dy * dy <= r * r) c.SetPixel(x, y, color, pal, setAttr);
			}
		}
	}

	void DrawCapsule(MmcxCanvas& c, float ax, float ay, float bx, float by, float r, uint8_t pal)
	{
		int x0 = (int)(std::min(ax, bx) - r - 1), x1 = (int)(std::max(ax, bx) + r + 1);
		int y0 = (int)(std::min(ay, by) - r - 1), y1 = (int)(std::max(ay, by) + r + 1);
		float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
		for(int y = y0; y <= y1; y++) {
			for(int x = x0; x <= x1; x++) {
				float px = x + 0.5f, py = y + 0.5f;
				float t = std::clamp(((px - ax) * dx + (py - ay) * dy) / l2, 0.0f, 1.0f);
				float rr = r * (1.0f - 0.35f * t);
				float ex = px - (ax + dx * t), ey = py - (ay + dy * t);
				float d = sqrtf(ex * ex + ey * ey);
				if(d <= rr) c.SetPixel(x, y, (d > rr - 1.1f) ? 3 : 2, pal);
			}
		}
	}

	void BigText(MmcxCanvas& c, int x, int y, const char* txt, int scale, uint8_t color, uint8_t pal)
	{
		for(int i = 0; txt[i]; i++) {
			if(txt[i] == ' ') continue;
			for(int r = 0; r < 6; r++) {
				uint8_t bits = MmcxCanvas::FontRow(txt[i], r);
				for(int col = 0; col < 4; col++) {
					if(bits & (8 >> col)) c.FillRect(x + i * 5 * scale + col * scale, y + r * scale, scale, scale, color, pal);
				}
			}
		}
	}

	void Render(MmcxCanvas& c)
	{
		c.Clear(0, 0);

		// Playfield texture: faint dither that brightens toward the top and a diagonal grid
		for(int y = 0; y < 240; y++) {
			int dens = (y < 70) ? 3 : 2;
			for(int x = 8; x < 164; x++) {
				bool grid = ((x + y) % 24 == 0) || ((x - y + 480) % 24 == 0);
				if(grid ? BayerLit(x, y, 9) : BayerLit(x, y, dens)) c.SetPixel(x, y, 1, 0, false);
			}
		}

		// Lit arrow inserts pointing at the lanes / saucer
		for(int i = 0; i < 3; i++) {
			int ax = 66 + i * 20;
			uint8_t col = _laneLit[i] ? 3 : 1;
			for(int k = 0; k < 5; k++) c.HLine(ax - k, ax + k, 48 + k, (k == 4) ? 2 : col, 2);
		}
		for(int k = 0; k < 6; k++) {
			bool lit = ((_frame >> 3) % 6) == (uint32_t)k;
			c.HLine(86 - k, 86 + k, 158 + k, lit ? 3 : 1, 2);
		}

		// Rails / walls
		for(int i = 0; i < _nseg; i++) {
			const Seg& s = _segs[i];
			if(s.kind == Gate && _inLane) continue;
			if(s.kind == Drop || s.kind == Standup) continue;
			uint8_t pal = (s.kind == Sling) ? 1 : 0;
			uint8_t col = (s.kind == Sling) ? (_slingFlash[s.id] > 0 ? 3 : 2) : 2;
			c.Line((int)s.x0, (int)s.y0, (int)s.x1, (int)s.y1, col, pal);
			if(s.kind == Wall && s.y0 < 62 && s.y1 < 62) c.Line((int)s.x0, (int)s.y0 + 1, (int)s.x1, (int)s.y1 + 1, 2, 0);
		}
		// Slingshot bodies
		for(int i = 0; i < 2; i++) {
			float sx = (i == 0) ? 24.0f : 148.0f;
			for(int y = 162; y < 186; y++) {
				float t = (y - 158) / 33.0f;
				float edge = (i == 0) ? 22.0f + 18.0f * t : 150.0f - 18.0f * t;
				int a = (int)std::min(sx, edge), b = (int)std::max(sx, edge);
				for(int x = a + 1; x < b; x++) {
					if(BayerLit(x, y, _slingFlash[i] > 0 ? 12 : 6)) c.SetPixel(x, y, 1, 1);
				}
			}
		}

		// Pop bumpers
		for(int i = 0; i < 3; i++) {
			const Bumper& b = _bump[i];
			FillCircle(c, b.x, b.y, b.r, 2, 1);
			FillCircle(c, b.x, b.y, b.r - 2.0f, 1, 1);
			FillCircle(c, b.x, b.y, b.r - 5.0f, b.flash > 0 ? 3 : 2, 1);
		}

		// Drop targets and standup
		for(int i = 0; i < 4; i++) {
			int y = 92 + i * 11;
			if(_dropUp[i]) {
				c.FillRect(148, y, 3, 9, (_dropFlash > 0 && (_frame & 4)) ? 3 : 2, 2);
				c.VLine(147, y, y + 8, 3, 2);
			} else {
				c.HLine(147, 151, y + 4, 1, 2);
			}
		}
		c.FillRect(14, 100, 3, 19, _standFlash > 0 ? 3 : 2, 2);

		// Lane separators & rollover lamps
		for(int i = 0; i < 3; i++) {
			int lx = 66 + i * 20;
			uint8_t col = _laneLit[i] ? ((_laneFlash > 0 && (_frame & 4)) ? 2 : 3) : 1;
			c.FillRect(lx - 1, 34, 3, 3, col, 2);
		}

		// Saucer
		FillCircle(c, 86, 146, 6.5f, 2, 2);
		FillCircle(c, 86, 146, 4.0f, (_saucerHold > 0 && (_frame & 4)) ? 3 : 0, 2);

		// Plunger spring
		{
			int top = 232 + (int)(_plunge * 6.0f);
			c.FillRect(168, top, 7, 2, 2, 3);
			for(int y = top + 2; y < 240; y += 2) c.HLine(169 + ((y >> 1) & 1), 173 + ((y >> 1) & 1), y, 2, 3);
		}

		// Flippers
		for(int i = 0; i < 2; i++) {
			const Flipper& f = _flip[i];
			DrawCapsule(c, f.px, f.py, f.px + cosf(f.ang) * f.len, f.py + sinf(f.ang) * f.len, 4.2f, 3);
		}

		// Ball: black rim then white body (color 3 is white in every palette)
		if(_state != 3) {
			FillCircle(c, _bx, _by, BallR + 1.0f, 0, 0, false);
			FillCircle(c, _bx, _by, BallR, 3, 0, false);
			c.SetPixel((int)(_bx - 1.0f), (int)(_by - 1.5f), 1, 0, false);
		}

		// ---- Side panel ----
		c.FillRect(TableRight + 2, 0, 256 - TableRight - 2, 240, 0, 3);
		c.VLine(TableRight + 2, 0, 239, 1, 3);
		BigText(c, 190, 6, "NEON", 3, 3, 1);
		c.DrawText(196, 27, "PINBALL", 2, 3);

		char buf[32];
		c.DrawText(190, 44, "SCORE", 2, 3);
		snprintf(buf, sizeof(buf), "%7u", (unsigned)std::min<uint32_t>(_score, 9999999));
		BigText(c, 186, 53, buf, 2, 3, 3);
		c.DrawText(190, 72, "HIGH", 2, 3);
		snprintf(buf, sizeof(buf), "%7u", (unsigned)std::min<uint32_t>(_hiScore, 9999999));
		c.DrawText(204, 80, buf, 3, 3);

		snprintf(buf, sizeof(buf), "BALL %u/3", (unsigned)std::min<uint8_t>(_ball, 3));
		c.DrawText(190, 96, buf, 3, 3);
		snprintf(buf, sizeof(buf), "MULT X%u", (unsigned)_mult);
		c.DrawText(190, 106, buf, (_mult > 1) ? 3 : 2, 1);
		c.DrawText(190, 118, "LANES", 2, 3);
		for(int i = 0; i < 3; i++) c.FillRect(222 + i * 8, 118, 5, 6, _laneLit[i] ? 3 : 1, 2);
		c.DrawText(190, 128, "TARGETS", 2, 3);
		for(int i = 0; i < 4; i++) c.FillRect(190 + i * 8, 137, 5, 6, _dropUp[i] ? 2 : 1, 2);

		if(_msgTimer > 0 && (_msgTimer > 30 || (_frame & 4))) {
			c.DrawText(190, 154, _msg, 3, 1);
		}
		if(_ballSave > 0 && _state == 1 && (_frame & 8)) c.DrawText(190, 164, "BALL SAVE", 2, 2);

		if(_autoplay) {
			if(_frame & 32) c.DrawText(190, 180, "DEMO PLAY", 3, 1);
			c.DrawText(190, 192, "PRESS A OR B", 2, 3);
		} else if(_state == 0) {
			c.DrawText(190, 180, "HOLD DOWN", 2, 3);
			c.DrawText(190, 188, "TO PLUNGE", 2, 3);
		}
		c.DrawText(190, 212, "B/LEFT FLIP", 1, 3);
		c.DrawText(190, 220, "A/RIGHT FLIP", 1, 3);
		c.DrawText(190, 228, "SEL:DEMO", 1, 3);

		if(_state == 3) {
			c.FillRect(30, 104, 124, 28, 0, 3);
			c.DrawRect(30, 104, 124, 28, 2, 3);
			BigText(c, 39, 108, "GAME OVER", 2, 3, 3);
		}
	}

	void SetupMusic()
	{
		// Driving 16-step riff in E minor; the arp channel doubles as the bumper "sting" voice
		static constexpr uint8_t bass[32] = {
			40, 0, 52, 0, 40, 0, 52, 0, 36, 0, 48, 0, 36, 0, 48, 0,
			43, 0, 55, 0, 43, 0, 55, 0, 38, 0, 50, 0, 42, 0, 54, 0 };
		static constexpr uint8_t lead[32] = {
			64, 0, 0, 67, 0, 71, 0, 0, 72, 0, 71, 0, 67, 0, 0, 0,
			67, 0, 0, 71, 0, 74, 0, 0, 76, 0, 74, 0, 71, 0, 69, 0 };
		static constexpr uint8_t drum[32] = {
			1, 3, 3, 3, 2, 3, 3, 1, 1, 3, 1, 3, 2, 3, 3, 3,
			1, 3, 3, 3, 2, 3, 3, 1, 1, 3, 1, 3, 2, 3, 2, 2 };
		_music.Clear();
		_music.SetTempo(7);
		_music.SetVoice(0, 2, 12, 0);
		_music.SetVoice(1, 0, 7, 3);
		_music.SetVoice(2, 1, 0, 0); // arp silent; used only for stings
		for(int i = 0; i < 32; i++) _music.Add(bass[i], lead[i], 0, drum[i]);
	}

public:
	void Reset()
	{
		_frame = 0;
		_rng = 0x1234ABCD;
		_autoplay = true;
		_hiScore = 25000;
		_msgTimer = 0;
		_combo = 0;
		_comboTimer = 0;
		for(int i = 0; i < 2; i++) _slingFlash[i] = 0;
		_dropFlash = _laneFlash = _standFlash = 0;
		BuildTable();
		NewGame();
		SetupMusic();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		_sfx = 0;
		_frame++;

		if(padNew & MmcxPad::Select) {
			_autoplay = !_autoplay;
			NewGame();
			Message(_autoplay ? "DEMO ON" : "PLAYER UP");
			_sfx |= 0x02;
		}

		if(_state == 3) {
			// Game over: wait, then return to attract
			for(Flipper& f : _flip) f.held = false;
			if(++_stateTimer > 240 || (!_autoplay && _stateTimer > 60 && (padNew & MmcxPad::Start))) {
				_autoplay = _stateTimer > 240 ? true : _autoplay;
				NewGame();
			}
		} else {
			Pilot(pad, padNew);
		}

		if(_state == 0) {
			_bx = 171.0f;
			_by = 228.0f + _plunge * 6.0f;
		}

		if(_state == 1) {
			for(int s = 0; s < Substeps; s++) PhysicsSubstep();
			_ballAge++;
			if(_ballSave > 0) _ballSave--;
			if(_saucerHold > 0 && --_saucerHold == 0) {
				_bvx = (Rand01() - 0.5f) * 5.0f;
				_bvy = -7.5f;
				_by -= 7.0f;
				_sfx |= 0x04;
			}
			if(_by > 246.0f) {
				if(_ballSave > 0) {
					Message("BALL SAVED");
					_saveUsed = true;
					ServeBall();
					Launch(0.7f);
				} else {
					_state = 2;
					_stateTimer = 0;
					_sfx |= 0x08;
					_music.Sting(52, 45, 0, -2);
				}
			}
			// Weak launch rolled back onto the plunger: serve it again
			if(_inLane && _by > 218.0f && fabsf(_bvy) < 0.6f) {
				_state = 0;
				_plunge = 0;
			}
			// Stuck-ball rescue: nudge if almost motionless outside the saucer for a while
			if(_saucerHold == 0 && fabsf(_bvx) + fabsf(_bvy) < 0.05f && _ballAge > 120 && !_inLane) {
				_bvy = -3.0f;
				_bvx = (Rand01() - 0.5f) * 3.0f;
			}
		} else if(_state == 2) {
			for(Flipper& f : _flip) f.held = false;
			if(++_stateTimer > 70) {
				if(_ball >= 3) {
					_state = 3;
					_stateTimer = 0;
					_sfx |= 0x04;
				} else {
					_ball++;
					_mult = 1;
					_saveUsed = false;
					ServeBall();
				}
			}
		}

		if(_comboTimer > 0 && --_comboTimer == 0) _combo = 0;
		for(Bumper& b : _bump) if(b.flash > 0) b.flash--;
		for(int& f : _slingFlash) if(f > 0) f--;
		if(_dropFlash > 0) _dropFlash--;
		if(_laneFlash > 0) _laneFlash--;
		if(_standFlash > 0) _standFlash--;
		if(_msgTimer > 0) _msgTimer--;

		// Flippers still animate while not rolling (plunger / drain)
		if(_state != 1) {
			for(Flipper& f : _flip) {
				float target = f.held ? f.up : f.rest;
				f.ang += std::clamp(target - f.ang, -0.4f, 0.4f);
			}
		}

		Render(canvas);
		_music.Step(mailbox, _sfx);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = _sfx;
		mailbox[0x11] = _ball;
		mailbox[0x12] = (uint8_t)(_score & 0xFF);
		mailbox[0x13] = (uint8_t)((_score >> 8) & 0xFF);
		mailbox[0x14] = (uint8_t)((_score >> 16) & 0xFF);
	}
};
