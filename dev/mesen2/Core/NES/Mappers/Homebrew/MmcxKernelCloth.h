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
// Kernel 12: Tearable 3D Verlet Cloth ("Cloth Lab")
// 33x21 particle cloth, 8 constraint iterations per frame, wind gusts, grab/drag,
// cut and stretch-tearing. Rendered as perspective-projected, flat-shaded,
// Bayer-dithered triangles sorted back to front; front and back faces use
// different palettes so folds flip between velvet and lining.
// Scenes (Select): CURTAIN, FLAG, LAUNDRY.  Start: wind OFF / BREEZE / GALE.
// Palettes:
//   Pal 0: Room (navy / slate / steel)
//   Pal 1: Cloth front (maroon / crimson / rose)
//   Pal 2: Cloth back (olive / gold / cream)
//   Pal 3: Props, cursor & HUD (gray / silver / white)
// ============================================================================
class MmcxKernelCloth
{
private:
	static constexpr int W = 33;
	static constexpr int H = 21;
	static constexpr int N = W * H;
	static constexpr int Iter = 8;
	static constexpr float Focal = 300.0f;
	static constexpr float Floor = 226.0f;
	static constexpr float TearRatio = 3.0f;

	struct P { float x, y, z, px, py, pz; bool pinned; };

	P _p[N];
	bool _hAlive[H][W - 1];
	bool _vAlive[H - 1][W];
	float _restH = 6.0f, _restV = 6.0f;

	struct Cell { float z; int16_t idx; };
	Cell _order[(W - 1) * (H - 1)];

	uint8_t _scene = 0;
	uint8_t _wind = 1;
	float _cx = 128, _cy = 120;
	int _grab = -1;
	bool _grabWasPinned = false;
	int _idle = 100000;
	int _sceneFrames = 0;
	int _cutFx = 0;

	// attract-mode cursor pilot
	int _aiPhase = 0;
	int _aiTimer = 0;
	float _aiTx = 128, _aiTy = 120;
	int _aiCycle = 0;

	uint32_t _frame = 0;
	uint32_t _rng = 0xBADC0DE5;
	float _t = 0;
	uint8_t _sfx = 0;
	int _tearCount = 0;
	MmcxMusic _music;

	float Rand01()
	{
		_rng ^= _rng << 13;
		_rng ^= _rng >> 17;
		_rng ^= _rng << 5;
		return (float)(_rng & 0xFFFFFF) / 16777216.0f;
	}

	P& At(int i, int j) { return _p[j * W + i]; }

	void SetupScene(uint8_t scene)
	{
		_scene = (uint8_t)(scene % 3);
		_grab = -1;
		_sceneFrames = 0;
		_tearCount = 0;
		for(int j = 0; j < H; j++) {
			for(int i = 0; i < W; i++) {
				P& p = At(i, j);
				float x, y, z = 0;
				switch(_scene) {
					case 0: // CURTAIN: hangs from a rod across the top
						x = 32.0f + i * 6.0f; y = 34.0f + j * 8.6f;
						break;
					case 1: // FLAG: pinned along the pole on the left
						x = 52.0f + i * 5.2f; y = 40.0f + j * 5.2f;
						break;
					default: // LAUNDRY: sheet held by five pegs on a line
						x = 36.0f + i * 5.8f; y = 46.0f + j * 6.4f; z = (float)(j % 2) * 0.3f;
						break;
				}
				p = { x, y, z, x, y, z, false };
			}
		}
		if(_scene == 0) {
			_restH = 6.0f; _restV = 8.6f;
			for(int i = 0; i < W; i++) At(i, 0).pinned = true;
		} else if(_scene == 1) {
			_restH = 5.2f; _restV = 5.2f;
			for(int j = 0; j < H; j++) At(0, j).pinned = true;
		} else {
			_restH = 5.8f; _restV = 6.4f;
			for(int k = 0; k < 5; k++) At(k * 8, 0).pinned = true;
		}
		for(int j = 0; j < H; j++) for(int i = 0; i < W - 1; i++) _hAlive[j][i] = true;
		for(int j = 0; j < H - 1; j++) for(int i = 0; i < W; i++) _vAlive[j][i] = true;
	}

	bool Project(const P& p, float& sx, float& sy) const
	{
		float d = Focal + p.z;
		if(d < 40.0f) d = 40.0f;
		float f = Focal / d;
		sx = 128.0f + (p.x - 128.0f) * f;
		sy = 120.0f + (p.y - 120.0f) * f;
		return true;
	}

	void Simulate()
	{
		// Wind is an air velocity (px/frame); cloth is dragged toward it, so it can never run away
		static constexpr float windLevels[3] = { 0.0f, 1.4f, 3.2f };
		float wind = windLevels[_wind];
		const float drag = (_scene == 1) ? 0.05f : 0.055f;
		float gravity = (_scene == 1) ? 0.045f : 0.13f;

		for(int k = 0; k < N; k++) {
			P& p = _p[k];
			if(p.pinned || k == _grab) continue;
			int i = k % W, j = k / W;
			float vx = (p.x - p.px) * 0.985f;
			float vy = (p.y - p.py) * 0.985f;
			float vz = (p.z - p.pz) * 0.985f;
			p.px = p.x; p.py = p.y; p.pz = p.z;
			// Gusty, travelling wind field
			float gust = 0.55f + 0.45f * sinf(_t * 0.021f + i * 0.21f - j * 0.09f) * sinf(_t * 0.053f + j * 0.17f);
			float wx, wz;
			if(_scene == 1) {
				wx = wind * gust * 1.2f;
				wz = wind * 0.8f * sinf(_t * 0.13f + i * 0.45f + j * 0.12f);
			} else {
				wx = wind * 0.25f * gust;
				wz = wind * gust * (0.8f + 0.5f * sinf(i * 0.4f + _t * 0.07f));
			}
			float ax = (wind > 0.0f) ? (wx - vx) * drag : 0.0f;
			float az = (wind > 0.0f) ? (wz - vz) * drag : 0.0f;
			p.x += vx + ax;
			p.y += vy + gravity;
			p.z += vz + az;
			if(p.y > Floor) {
				p.y = Floor;
				p.px = p.x - (p.x - p.px) * 0.5f; // floor friction
			}
		}

		for(int it = 0; it < Iter; it++) {
			for(int j = 0; j < H; j++) {
				for(int i = 0; i < W - 1; i++) {
					if(_hAlive[j][i] && !Relax(j * W + i, j * W + i + 1, _restH)) _hAlive[j][i] = false;
				}
			}
			for(int j = 0; j < H - 1; j++) {
				for(int i = 0; i < W; i++) {
					if(_vAlive[j][i] && !Relax(j * W + i, (j + 1) * W + i, _restV)) _vAlive[j][i] = false;
				}
			}
		}
	}

	// Returns false when the link snaps
	bool Relax(int a, int b, float rest)
	{
		P& p = _p[a];
		P& q = _p[b];
		float dx = q.x - p.x, dy = q.y - p.y, dz = q.z - p.z;
		float d = sqrtf(dx * dx + dy * dy + dz * dz);
		if(d < 1e-4f) return true;
		if(d > rest * TearRatio) {
			_tearCount++;
			return false;
		}
		bool pa = p.pinned || a == _grab;
		bool pb = q.pinned || b == _grab;
		if(pa && pb) return true;
		float diff = (d - rest) / d;
		float wa = pa ? 0.0f : (pb ? 1.0f : 0.5f);
		float wb = pb ? 0.0f : (pa ? 1.0f : 0.5f);
		p.x += dx * diff * wa; p.y += dy * diff * wa; p.z += dz * diff * wa;
		q.x -= dx * diff * wb; q.y -= dy * diff * wb; q.z -= dz * diff * wb;
		return true;
	}

	int NearestPoint(float sx, float sy, float maxDist) const
	{
		int best = -1;
		float bd = maxDist * maxDist;
		for(int k = 0; k < N; k++) {
			float px, py;
			Project(_p[k], px, py);
			float d2 = (px - sx) * (px - sx) + (py - sy) * (py - sy);
			if(d2 < bd) { bd = d2; best = k; }
		}
		return best;
	}

	void Cut(float sx, float sy, float r)
	{
		float r2 = r * r;
		int cut = 0;
		for(int j = 0; j < H; j++) {
			for(int i = 0; i < W; i++) {
				float ax, ay;
				Project(At(i, j), ax, ay);
				if(i < W - 1 && _hAlive[j][i]) {
					float bx, by; Project(At(i + 1, j), bx, by);
					float mx = (ax + bx) * 0.5f - sx, my = (ay + by) * 0.5f - sy;
					if(mx * mx + my * my < r2) { _hAlive[j][i] = false; cut++; }
				}
				if(j < H - 1 && _vAlive[j][i]) {
					float bx, by; Project(At(i, j + 1), bx, by);
					float mx = (ax + bx) * 0.5f - sx, my = (ay + by) * 0.5f - sy;
					if(mx * mx + my * my < r2) { _vAlive[j][i] = false; cut++; }
				}
			}
		}
		if(cut) { _cutFx = 6; _sfx |= 0x04; }
	}

	void Grab(bool held)
	{
		if(held && _grab < 0) {
			_grab = NearestPoint(_cx, _cy, 14.0f);
			if(_grab >= 0) {
				_grabWasPinned = _p[_grab].pinned;
				_p[_grab].pinned = false;
				_sfx |= 0x02;
			}
		} else if(!held && _grab >= 0) {
			P& p = _p[_grab];
			p.pinned = _grabWasPinned;
			p.px = p.x; p.py = p.y; p.pz = p.z;
			_grab = -1;
		}
		if(_grab >= 0) {
			// Pull the grabbed particle to the cursor (cursor lives on the z = 0 plane)
			P& p = _p[_grab];
			p.px = p.x; p.py = p.y; p.pz = p.z;
			p.x += (_cx - p.x) * 0.5f;
			p.y += (_cy - p.y) * 0.5f;
			p.z *= 0.8f;
		}
	}

	void Pilot(bool& aHeld, bool& bHeld)
	{
		// Attract mode: pick a cloth point, grab it, swing it around, let go; every third pass, slash
		aHeld = bHeld = false;
		_aiTimer++;
		switch(_aiPhase) {
			case 0: { // choose a target on the cloth
				int k = (int)(Rand01() * N);
				int j = k / W;
				if(j < 4) k += W * 6;
				float sx, sy;
				Project(_p[std::min(k, N - 1)], sx, sy);
				_aiTx = sx; _aiTy = sy;
				_aiPhase = 1; _aiTimer = 0;
				break;
			}
			case 1: // glide over
				_cx += (_aiTx - _cx) * 0.08f;
				_cy += (_aiTy - _cy) * 0.08f;
				if(_aiTimer > 50) { _aiPhase = (_aiCycle % 3 == 2 && _scene != 1) ? 3 : 2; _aiTimer = 0; }
				break;
			case 2: // grab and swing
				aHeld = true;
				_cx = _aiTx + sinf(_aiTimer * 0.07f) * 36.0f;
				_cy = _aiTy - 18.0f * sinf(_aiTimer * 0.035f);
				if(_aiTimer > 110) { _aiPhase = 4; _aiTimer = 0; }
				break;
			case 3: // slash downward
				bHeld = true;
				_cy += 1.4f;
				_cx += sinf(_aiTimer * 0.2f) * 0.8f;
				if(_aiTimer > 40) { _aiPhase = 4; _aiTimer = 0; }
				break;
			default: // rest
				if(_aiTimer > 70) { _aiPhase = 0; _aiCycle++; }
				break;
		}
		_cx = std::clamp(_cx, 4.0f, 251.0f);
		_cy = std::clamp(_cy, 14.0f, 235.0f);
	}

	// ---------------- Rendering ----------------
	void Render(MmcxCanvas& c)
	{
		static constexpr uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
		c.Clear(0, 0);

		// Room: striped wallpaper, wainscot, floorboards
		for(int y = 12; y < 240; y++) {
			for(int x = 0; x < 256; x++) {
				uint8_t col = 0;
				if(y < 190) {
					bool stripe = ((x + 4) % 20) < 2;
					int dens = stripe ? 5 : (((x / 10 + y / 14) & 1) ? 2 : 1);
					if(bayer[y & 3][x & 3] < dens) col = 1;
				} else if(y < 196) {
					col = 2;
				} else {
					int dens = 3 + (y - 196) / 6;
					bool seam = ((x + (y / 8) * 37) % 48) == 0 || (y % 8) == 0;
					col = seam ? 2 : (bayer[y & 3][x & 3] < dens ? 1 : 0);
				}
				if(col) c.SetPixel(x, y, col, 0, false);
			}
		}

		// Props behind the cloth
		if(_scene == 0) {
			c.FillRect(24, 30, 208, 3, 2, 3);
			c.FillRect(20, 28, 5, 7, 3, 3);
			c.FillRect(231, 28, 5, 7, 3, 3);
		} else if(_scene == 1) {
			c.FillRect(48, 28, 3, 198, 2, 3);
			c.FillRect(46, 24, 7, 5, 3, 3);
			c.FillRect(40, 220, 19, 6, 2, 3);
		} else {
			c.Line(10, 44, 246, 44, 2, 3);
			c.FillRect(6, 30, 4, 196, 2, 3);
			c.FillRect(246, 30, 4, 196, 2, 3);
		}

		// Depth-sort live cells (far first)
		int nc = 0;
		for(int j = 0; j < H - 1; j++) {
			for(int i = 0; i < W - 1; i++) {
				if(!(_hAlive[j][i] && _hAlive[j + 1][i] && _vAlive[j][i] && _vAlive[j][i + 1])) continue;
				float z = At(i, j).z + At(i + 1, j).z + At(i, j + 1).z + At(i + 1, j + 1).z;
				_order[nc++] = { z, (int16_t)(j * (W - 1) + i) };
			}
		}
		std::sort(_order, _order + nc, [](const Cell& a, const Cell& b) { return a.z > b.z; });

		const float lx = -0.35f, ly = -0.55f, lz = -0.76f;
		for(int k = 0; k < nc; k++) {
			int i = _order[k].idx % (W - 1), j = _order[k].idx / (W - 1);
			const P& a = At(i, j);
			const P& b = At(i + 1, j);
			const P& d = At(i, j + 1);
			const P& e = At(i + 1, j + 1);
			// Normal from the cell diagonals
			float ux = e.x - a.x, uy = e.y - a.y, uz = e.z - a.z;
			float vx = d.x - b.x, vy = d.y - b.y, vz = d.z - b.z;
			float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
			float nl = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-5f;
			nx /= nl; ny /= nl; nz /= nl;
			bool front = nz > 0.0f;
			float lit = fabsf(nx * lx + ny * ly + nz * lz);
			// Horizontal bunching reads as a fold: darken compressed cells
			float spread = fabsf(b.x - a.x) / _restH;
			int shade = (int)(2.0f + lit * 12.0f - (spread < 0.6f ? 3.0f : 0.0f));
			shade = std::clamp(shade, 1, 15);
			uint8_t pal = front ? 1 : 2;
			float ax, ay, bx, by, dx, dy, ex, ey;
			Project(a, ax, ay); Project(b, bx, by); Project(d, dx, dy); Project(e, ex, ey);
			c.DrawTriDithered((int)ax, (int)ay, (int)bx, (int)by, (int)ex, (int)ey, shade, pal);
			c.DrawTriDithered((int)ax, (int)ay, (int)ex, (int)ey, (int)dx, (int)dy, shade, pal);
		}

		// Loose threads: links that survive without a whole cell around them
		for(int j = 0; j < H; j++) {
			for(int i = 0; i < W; i++) {
				float ax, ay;
				Project(At(i, j), ax, ay);
				if(i < W - 1 && _hAlive[j][i]) {
					bool inCell = (j > 0 && _vAlive[j - 1][i] && _vAlive[j - 1][i + 1] && _hAlive[j - 1][i]) ||
					              (j < H - 1 && _vAlive[j][i] && _vAlive[j][i + 1] && _hAlive[j + 1][i]);
					if(!inCell) { float bx, by; Project(At(i + 1, j), bx, by); c.Line((int)ax, (int)ay, (int)bx, (int)by, 2, 1); }
				}
				if(j < H - 1 && _vAlive[j][i]) {
					bool inCell = (i > 0 && _hAlive[j][i - 1] && _hAlive[j + 1][i - 1] && _vAlive[j][i - 1]) ||
					              (i < W - 1 && _hAlive[j][i] && _hAlive[j + 1][i] && _vAlive[j][i + 1]);
					if(!inCell) { float bx, by; Project(At(i, j + 1), bx, by); c.Line((int)ax, (int)ay, (int)bx, (int)by, 2, 1); }
				}
			}
		}

		// Pegs / rings on pinned points
		for(int k = 0; k < N; k++) {
			if(!_p[k].pinned) continue;
			if(_scene == 0 && (k % 4) != 0) continue;
			float sx, sy;
			Project(_p[k], sx, sy);
			c.FillRect((int)sx - 1, (int)sy - 2, 3, 4, 3, 3);
		}

		// Cursor
		{
			int x = (int)_cx, y = (int)_cy;
			uint8_t col = (_cutFx > 0) ? 3 : (_grab >= 0 ? 3 : 2);
			if(_grab >= 0) {
				c.DrawRect(x - 3, y - 3, 7, 7, 3, 3);
			} else {
				c.HLine(x - 5, x - 2, y, col, 3);
				c.HLine(x + 2, x + 5, y, col, 3);
				c.VLine(x, y - 5, y - 2, col, 3);
				c.VLine(x, y + 2, y + 5, col, 3);
			}
		}

		// HUD
		static const char* scenes[3] = { "CURTAIN", "FLAG", "LAUNDRY" };
		static const char* winds[3] = { "OFF", "BREEZE", "GALE" };
		c.FillRect(0, 0, 256, 11, 0, 3);
		char hud[64];
		snprintf(hud, sizeof(hud), "CLOTH LAB  %s  WIND:%s  %s", scenes[_scene], winds[_wind], _idle > 300 ? "DEMO" : "");
		c.DrawText(3, 2, hud, 3, 3);
		if(_idle > 300 && (_frame & 32)) c.DrawText(150, 230, "A:GRAB  B:CUT", 3, 3);
	}

	void SetupMusic()
	{
		// Lazy chamber loop: triangle bass walk, organ melody, sparse percussion
		static constexpr uint8_t bass[16] = { 43, 0, 47, 0, 48, 0, 50, 0, 40, 0, 43, 0, 45, 0, 42, 0 };
		static constexpr uint8_t lead[16] = { 71, 0, 74, 72, 71, 0, 67, 0, 69, 0, 72, 71, 69, 0, 66, 0 };
		static constexpr uint8_t arp[16]  = { 0, 62, 0, 62, 0, 64, 0, 66, 0, 59, 0, 59, 0, 62, 0, 62 };
		static constexpr uint8_t drum[16] = { 1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 3, 3, 2, 0, 3, 0 };
		_music.Clear();
		_music.SetTempo(10);
		_music.SetVoice(0, 2, 11, 0);
		_music.SetVoice(1, 3, 8, 5);
		_music.SetVoice(2, 1, 5, 2);
		for(int i = 0; i < 16; i++) _music.Add(bass[i], lead[i], arp[i], drum[i]);
	}

public:
	void Reset()
	{
		_frame = 0;
		_rng = 0xBADC0DE5;
		_t = 0;
		_wind = 1;
		_idle = 100000;
		_cx = 128; _cy = 120;
		_aiPhase = 0; _aiTimer = 0; _aiCycle = 0;
		_cutFx = 0;
		SetupScene(0);
		SetupMusic();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		_sfx = 0;
		_frame++;
		_t += 1.0f;
		_sceneFrames++;

		if(pad) _idle = 0; else if(_idle < 100000) _idle++;

		if(padNew & MmcxPad::Select) { SetupScene((uint8_t)(_scene + 1)); _wind = (_scene == 1) ? 2 : 1; _sfx |= 0x10; }
		if(padNew & MmcxPad::Start) { _wind = (uint8_t)((_wind + 1) % 3); _sfx |= 0x02; }

		bool aHeld, bHeld;
		if(_idle > 300) {
			Pilot(aHeld, bHeld);
			if(_sceneFrames > 1800) {
				SetupScene((uint8_t)(_scene + 1));
				_wind = (_scene == 1) ? 2 : 1;
				_aiPhase = 0;
			}
		} else {
			float spd = (pad & MmcxPad::A) ? 2.0f : 2.6f;
			if(pad & MmcxPad::Left)  _cx -= spd;
			if(pad & MmcxPad::Right) _cx += spd;
			if(pad & MmcxPad::Up)    _cy -= spd;
			if(pad & MmcxPad::Down)  _cy += spd;
			_cx = std::clamp(_cx, 2.0f, 253.0f);
			_cy = std::clamp(_cy, 13.0f, 237.0f);
			aHeld = (pad & MmcxPad::A) != 0;
			bHeld = (pad & MmcxPad::B) != 0;
		}

		int tearsBefore = _tearCount;
		Grab(aHeld);
		if(bHeld) Cut(_cx, _cy, 4.5f);
		Simulate();
		if(_tearCount > tearsBefore && (_frame & 3) == 0) {
			_sfx |= 0x04;
			_music.Sting(50 + (int)(Rand01() * 12), 8, 0, -3);
		}
		if(_cutFx > 0) _cutFx--;

		Render(canvas);
		_music.Step(mailbox, _sfx);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = _sfx;
		mailbox[0x11] = _scene;
		mailbox[0x12] = _wind;
	}
};
