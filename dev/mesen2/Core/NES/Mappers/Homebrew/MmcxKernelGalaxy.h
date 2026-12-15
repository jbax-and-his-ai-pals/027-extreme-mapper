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
// Kernel 9: Colliding-Galaxy N-Body Sandbox ("Galaxy Forge")
// 4096 stars orbit 2-3 massive cores (restricted 3-body / Toomre-style), so
// tidal tails, bridges and ring galaxies form on their own.
// Scenarios (Select): MERGER, FLYBY, RING, TRIPLE. Auto-advances in attract.
// Palettes (each 8x1 sliver takes the palette of the galaxy that owns most of its stars):
//   Pal 0: Galaxy A (blue / sky / white)
//   Pal 1: Galaxy B (crimson / orange / pale gold)
//   Pal 2: Mixed tidal matter & galaxy C (violet / pink / white)
//   Pal 3: Deep-field background stars & HUD (gray / white)
// ============================================================================
class MmcxKernelGalaxy
{
private:
	static constexpr int MaxStars = 4096;
	static constexpr int MaxCores = 3;
	static constexpr int ViewY0 = 12;
	static constexpr int NumBg = 170;
	static constexpr int ScenarioFrames = 1500;
	static constexpr float CamDist = 320.0f;
	static constexpr float Focal = 320.0f;
	static constexpr float StarSoft2 = 16.0f; // Plummer softening (core-star)

	struct Star { float x, y, z, vx, vy, vz; uint8_t owner; };
	struct Core { float x, y, z, vx, vy, vz, m; };
	struct BgStar { uint8_t x, y, c; };

	Star _s[MaxStars];
	int _n = 0;
	Core _c[MaxCores];
	int _nc = 0;
	BgStar _bg[NumBg];

	uint8_t _shade[MmcxCanvas::Height][MmcxCanvas::Width];
	uint16_t _vote[MmcxCanvas::Height][MmcxCanvas::Cols][3];

	uint32_t _rng = 0x9E3779B9;
	uint32_t _frame = 0;
	uint32_t _simFrame = 0;
	uint8_t _scenario = 0;
	bool _paused = false;
	float _yaw = 0.0f, _pitch = 0.62f, _zoom = 1.0f;
	float _camX = 0, _camY = 0, _camZ = 0;
	int _idle = 0;
	float _prevPair = 1e9f;
	bool _closePass = false;
	int _flash = 0;

	MmcxMusic _music;

	float Rand01()
	{
		_rng ^= _rng << 13;
		_rng ^= _rng >> 17;
		_rng ^= _rng << 5;
		return (float)(_rng & 0xFFFFFF) / 16777216.0f;
	}

	int AddCore(float x, float y, float z, float vx, float vy, float vz, float m)
	{
		if(_nc >= MaxCores) return _nc - 1;
		_c[_nc] = { x, y, z, vx, vy, vz, m };
		return _nc++;
	}

	// Spiral disk of `count` stars bound to core `ci`, tilted by incl (about X) then node (about Y)
	void AddDisk(int ci, int count, float rmin, float rmax, float incl, float node, float spin, uint8_t owner)
	{
		const Core& c = _c[ci];
		float ci_ = cosf(incl), si = sinf(incl), cn = cosf(node), sn = sinf(node);
		for(int i = 0; i < count && _n < MaxStars; i++) {
			float u = Rand01();
			float r = rmin + (rmax - rmin) * powf(u, 1.35f);
			float th;
			if(Rand01() < 0.62f) {
				// two logarithmic spiral arms
				float arm = (Rand01() < 0.5f) ? 0.0f : 3.14159265f;
				th = arm + 2.6f * logf(r / rmin + 1.0f) * spin + (Rand01() - 0.5f) * 0.7f;
			} else {
				th = Rand01() * 6.2831853f;
			}
			float lx = r * cosf(th), lz = r * sinf(th);
			float ly = (Rand01() - 0.5f) * 2.2f * (1.0f - u * 0.6f);
			float soft2 = StarSoft2;
			float vc = sqrtf(c.m * r * r / powf(r * r + soft2, 1.5f));
			float lvx = -sinf(th) * vc * spin, lvz = cosf(th) * vc * spin, lvy = 0.0f;

			// tilt about X
			float y1 = ly * ci_ - lz * si, z1 = ly * si + lz * ci_;
			float vy1 = lvy * ci_ - lvz * si, vz1 = lvy * si + lvz * ci_;
			// rotate about Y
			float x2 = lx * cn + z1 * sn, z2 = -lx * sn + z1 * cn;
			float vx2 = lvx * cn + vz1 * sn, vz2 = -lvx * sn + vz1 * cn;

			_s[_n++] = { c.x + x2, c.y + y1, c.z + z2, c.vx + vx2, c.vy + vy1, c.vz + vz2, owner };
		}
	}

	void Setup(uint8_t scenario)
	{
		_scenario = (uint8_t)(scenario & 3);
		_n = 0;
		_nc = 0;
		_simFrame = 0;
		_prevPair = 1e9f;
		_closePass = false;
		_rng = 0x9E3779B9u + _scenario * 7919u;

		switch(_scenario) {
			case 0: { // MERGER: two equal spirals on a bound, off-axis orbit
				int a = AddCore(-110, 0, -70, 1.1f, 0, 0, 1000);
				int b = AddCore(110, 0, 70, -1.1f, 0, 0, 1000);
				AddDisk(a, 2048, 6, 46, 0.30f, 0.0f, 1.0f, 0);
				AddDisk(b, 2048, 6, 46, 1.05f, 0.9f, -1.0f, 1);
				break;
			}
			case 1: { // FLYBY: big spiral, small prograde companion -> long tidal tails
				int a = AddCore(0, 0, 0, 0.35f, 0, 0.18f, 1500);
				int b = AddCore(130, 18, 85, -2.55f, -0.25f, -1.25f, 380);
				AddDisk(a, 3400, 6, 60, 0.18f, 0.0f, 1.0f, 0);
				AddDisk(b, 696, 3, 17, 0.9f, 0.4f, 1.0f, 1);
				break;
			}
			case 2: { // RING: compact intruder drops through the disk center
				int a = AddCore(0, 0, 0, 0, 0.45f, 0, 1200);
				int b = AddCore(6, 150, 10, 0, -4.3f, 0, 950);
				AddDisk(a, 3700, 5, 56, 0.0f, 0.0f, 1.0f, 0);
				AddDisk(b, 396, 2, 9, 1.3f, 0.0f, 1.0f, 1);
				break;
			}
			default: { // TRIPLE: three small spirals in a collapsing triangle
				for(int i = 0; i < 3; i++) {
					float ang = i * 2.0943951f;
					float R = 92.0f;
					float vx = -sinf(ang) * 1.45f, vz = cosf(ang) * 1.45f;
					int ci = AddCore(cosf(ang) * R, (i - 1) * 8.0f, sinf(ang) * R, vx, 0, vz, 700);
					AddDisk(ci, 1365, 4, 32, 0.4f + i * 0.55f, i * 1.3f, (i == 1) ? -1.0f : 1.0f, (uint8_t)i);
				}
				break;
			}
		}
		CenterOfMass(_camX, _camY, _camZ);
		SetupMusic();
	}

	void CenterOfMass(float& x, float& y, float& z) const
	{
		float m = 0;
		x = y = z = 0;
		for(int i = 0; i < _nc; i++) {
			x += _c[i].x * _c[i].m;
			y += _c[i].y * _c[i].m;
			z += _c[i].z * _c[i].m;
			m += _c[i].m;
		}
		if(m > 0) { x /= m; y /= m; z /= m; }
	}

	void SetupMusic()
	{
		// Slow ambient progression, one key per scenario
		static constexpr uint8_t roots[4][4] = {
			{ 45, 41, 48, 43 }, // Am F C G
			{ 40, 36, 43, 38 }, // Em C G D
			{ 38, 46, 41, 45 }, // Dm Bb F A
			{ 42, 38, 45, 40 }  // F#m D A E
		};
		static constexpr int8_t third[4][4] = {
			{ 3, 4, 4, 4 }, { 3, 4, 4, 4 }, { 3, 4, 4, 4 }, { 3, 4, 4, 4 }
		};
		static constexpr int8_t melody[32] = {
			12, 0, 0, 15, 0, 19, 0, 0,   17, 0, 0, 16, 0, 12, 0, 0,
			19, 0, 0, 0, 22, 0, 19, 0,   17, 0, 15, 0, 14, 0, 0, 0
		};
		_music.Clear();
		_music.SetTempo(9);
		_music.SetVoice(0, 2, 11, 0);  // triangle bass, sustained
		_music.SetVoice(1, 3, 9, 4);   // organ lead, slow decay
		_music.SetVoice(2, 1, 6, 2);   // pulse arpeggio, plucky
		for(int bar = 0; bar < 4; bar++) {
			int root = roots[_scenario][bar];
			int th = third[_scenario][bar];
			for(int s = 0; s < 8; s++) {
				int i = bar * 8 + s;
				uint8_t bass = (s == 0 || s == 6) ? (uint8_t)root : 0;
				int m = melody[i];
				uint8_t lead = m ? (uint8_t)(root + 24 + m - 12) : 0;
				static constexpr int arpSteps[8] = { 0, 7, 12, 99, 19, 12, 7, 99 };
				int a = arpSteps[s];
				uint8_t arp = (a == 99) ? (uint8_t)(root + 24 + th) : (uint8_t)(root + 24 + a);
				uint8_t drum = (s == 0) ? 1 : (s == 4 ? 3 : (s == 6 && (bar & 1) ? 2 : 0));
				_music.Add(bass, lead, arp, drum);
			}
		}
	}

	void Physics(float dt)
	{
		// Core-core gravity with softening; fake dynamical friction once they are close
		float ax[MaxCores] = {}, ay[MaxCores] = {}, az[MaxCores] = {};
		for(int i = 0; i < _nc; i++) {
			for(int j = i + 1; j < _nc; j++) {
				float dx = _c[j].x - _c[i].x, dy = _c[j].y - _c[i].y, dz = _c[j].z - _c[i].z;
				float r2 = dx * dx + dy * dy + dz * dz + 100.0f;
				float inv = 1.0f / (r2 * sqrtf(r2));
				ax[i] += _c[j].m * dx * inv; ay[i] += _c[j].m * dy * inv; az[i] += _c[j].m * dz * inv;
				ax[j] -= _c[i].m * dx * inv; ay[j] -= _c[i].m * dy * inv; az[j] -= _c[i].m * dz * inv;
				if(r2 < 30.0f * 30.0f) {
					float mt = _c[i].m + _c[j].m;
					float cvx = (_c[i].vx * _c[i].m + _c[j].vx * _c[j].m) / mt;
					float cvy = (_c[i].vy * _c[i].m + _c[j].vy * _c[j].m) / mt;
					float cvz = (_c[i].vz * _c[i].m + _c[j].vz * _c[j].m) / mt;
					float k = 0.006f;
					_c[i].vx -= (_c[i].vx - cvx) * k; _c[i].vy -= (_c[i].vy - cvy) * k; _c[i].vz -= (_c[i].vz - cvz) * k;
					_c[j].vx -= (_c[j].vx - cvx) * k; _c[j].vy -= (_c[j].vy - cvy) * k; _c[j].vz -= (_c[j].vz - cvz) * k;
				}
			}
		}
		for(int i = 0; i < _nc; i++) {
			_c[i].vx += ax[i] * dt; _c[i].vy += ay[i] * dt; _c[i].vz += az[i] * dt;
			_c[i].x += _c[i].vx * dt; _c[i].y += _c[i].vy * dt; _c[i].z += _c[i].vz * dt;
		}

		for(int k = 0; k < _n; k++) {
			Star& s = _s[k];
			float sax = 0, say = 0, saz = 0;
			for(int i = 0; i < _nc; i++) {
				float dx = _c[i].x - s.x, dy = _c[i].y - s.y, dz = _c[i].z - s.z;
				float r2 = dx * dx + dy * dy + dz * dz + StarSoft2;
				float inv = _c[i].m / (r2 * sqrtf(r2));
				sax += dx * inv; say += dy * inv; saz += dz * inv;
			}
			s.vx += sax * dt; s.vy += say * dt; s.vz += saz * dt;
			s.x += s.vx * dt; s.y += s.vy * dt; s.z += s.vz * dt;
		}
	}

	struct View { float cy, sy, cp, sp, zoom, cx, cyy, cz; };

	inline bool Project(const View& v, float x, float y, float z, int& sx, int& sy, float& f) const
	{
		x -= v.cx; y -= v.cyy; z -= v.cz;
		float x1 = x * v.cy - z * v.sy;
		float z1 = x * v.sy + z * v.cy;
		float y2 = y * v.cp + z1 * v.sp;
		float z2 = -y * v.sp + z1 * v.cp;
		float d = z2 + CamDist;
		if(d < 24.0f) return false;
		f = Focal * v.zoom / d;
		sx = 128 + (int)floorf(x1 * f);
		sy = 128 - (int)floorf(y2 * f);
		return true;
	}

public:
	void Reset()
	{
		_frame = 0;
		_paused = false;
		_yaw = 0.0f;
		_pitch = 0.62f;
		_zoom = 1.0f;
		_idle = 0;
		_flash = 0;
		_rng = 0x2545F491;
		for(int i = 0; i < NumBg; i++) {
			_bg[i].x = (uint8_t)(Rand01() * 256.0f);
			_bg[i].y = (uint8_t)(ViewY0 + 2 + Rand01() * (MmcxCanvas::Height - ViewY0 - 3));
			_bg[i].c = (Rand01() < 0.2f) ? 2 : 1;
		}
		Setup(0);
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;
		_frame++;

		if(padNew & MmcxPad::Select) { Setup((uint8_t)(_scenario + 1)); sfx |= 0x10; }
		if(padNew & MmcxPad::Start) { _paused = !_paused; sfx |= 0x02; }

		if(pad & (MmcxPad::Left | MmcxPad::Right | MmcxPad::Up | MmcxPad::Down | MmcxPad::A | MmcxPad::B)) {
			_idle = 0;
		} else if(_idle < 100000) {
			_idle++;
		}
		if(pad & MmcxPad::Left)  _yaw -= 0.035f;
		if(pad & MmcxPad::Right) _yaw += 0.035f;
		if(pad & MmcxPad::Up)    _pitch = std::min(1.45f, _pitch + 0.025f);
		if(pad & MmcxPad::Down)  _pitch = std::max(-1.45f, _pitch - 0.025f);
		if(pad & MmcxPad::A)     _zoom = std::min(3.5f, _zoom * 1.012f);
		if(pad & MmcxPad::B)     _zoom = std::max(0.35f, _zoom / 1.012f);
		if(_idle > 120) _yaw += 0.0032f;

		if(!_paused) {
			Physics(0.085f);
			Physics(0.085f);
			_simFrame++;
			if(_simFrame >= ScenarioFrames && _idle > 600) {
				Setup((uint8_t)(_scenario + 1));
			}
		}

		// Camera eases toward the system's center of mass
		float tx, ty, tz;
		CenterOfMass(tx, ty, tz);
		_camX += (tx - _camX) * 0.04f;
		_camY += (ty - _camY) * 0.04f;
		_camZ += (tz - _camZ) * 0.04f;

		// Close-pass detection drives a sting + rumble
		if(_nc >= 2) {
			float dx = _c[1].x - _c[0].x, dy = _c[1].y - _c[0].y, dz = _c[1].z - _c[0].z;
			float d = sqrtf(dx * dx + dy * dy + dz * dz);
			if(!_closePass && d < 34.0f && d < _prevPair) {
				_closePass = true;
				_flash = 20;
				sfx |= 0x04;
				_music.Sting(57, 40, 0, -2);
			} else if(_closePass && d > 60.0f) {
				_closePass = false;
			}
			_prevPair = d;
		}
		if(_flash > 0) _flash--;

		// --- Render: splat stars into shade + ownership buffers ---
		memset(_shade, 0, sizeof(_shade));
		memset(_vote, 0, sizeof(_vote));
		View v = { cosf(_yaw), sinf(_yaw), cosf(_pitch), sinf(_pitch), _zoom, _camX, _camY, _camZ };

		for(int k = 0; k < _n; k++) {
			const Star& s = _s[k];
			int sx, sy;
			float f;
			if(!Project(v, s.x, s.y, s.z, sx, sy, f)) continue;
			if((unsigned)sx >= 256u || sy < ViewY0 || sy >= MmcxCanvas::Height) continue;
			int add = (f > 1.6f) ? 6 : 4;
			_shade[sy][sx] = (uint8_t)std::min(15, _shade[sy][sx] + add);
			_vote[sy][sx >> 3][s.owner]++;
			// close stars get a 2-pixel smear for depth
			if(f > 1.6f && sx < 255) {
				_shade[sy][sx + 1] = (uint8_t)std::min(15, _shade[sy][sx + 1] + 2);
			}
		}

		// Core glows: dithered radial bulges in the owner's palette
		for(int i = 0; i < _nc; i++) {
			int cx, cy;
			float f;
			if(!Project(v, _c[i].x, _c[i].y, _c[i].z, cx, cy, f)) continue;
			float R = 9.0f * f * sqrtf(_c[i].m / 1000.0f) + (_flash > 0 ? _flash * 0.3f : 0.0f);
			int ri = (int)R + 1;
			uint8_t owner = (uint8_t)std::min(2, i);
			for(int y = std::max(ViewY0, cy - ri); y <= std::min(MmcxCanvas::Height - 1, cy + ri); y++) {
				for(int x = std::max(0, cx - ri); x <= std::min(255, cx + ri); x++) {
					float d = sqrtf((float)((x - cx) * (x - cx) + (y - cy) * (y - cy))) / R;
					if(d >= 1.0f) continue;
					float t = 1.0f - d;
					int g = (int)(t * t * 17.0f);
					if(g <= 0) continue;
					_shade[y][x] = (uint8_t)std::min(15, _shade[y][x] + g);
					_vote[y][x >> 3][owner] += 2;
				}
			}
		}

		canvas.Clear(0, 3);

		for(int y = ViewY0; y < MmcxCanvas::Height; y++) {
			for(int col = 0; col < 32; col++) {
				const uint16_t* vt = _vote[y][col];
				int total = vt[0] + vt[1] + vt[2];
				uint8_t pal = 3;
				if(total > 0) {
					int best = 0;
					if(vt[1] > vt[best]) best = 1;
					if(vt[2] > vt[best]) best = 2;
					int second = total - vt[best];
					pal = (uint8_t)best;
					if(best != 2 && total >= 4 && second * 100 >= total * 38) {
						pal = 2; // well-mixed tidal matter
					}
				}
				canvas.SetSliverAttr(col, y, pal);
				if(total == 0) continue;
				for(int lx = 0; lx < 8; lx++) {
					int x = col * 8 + lx;
					int sh = _shade[y][x];
					if(sh > 0) {
						canvas.SetPixel(x, y, MmcxCanvas::Dither4x4(x, y, sh), pal, false);
					}
				}
			}
		}

		// Deep-field stars only in empty slivers (pal 3)
		for(int i = 0; i < NumBg; i++) {
			int x = _bg[i].x, y = _bg[i].y;
			const uint16_t* vt = _vote[y][x >> 3];
			if(vt[0] + vt[1] + vt[2] != 0) continue;
			uint8_t c = _bg[i].c;
			if(((_frame + i * 13) % 97) < 3) c = 3; // twinkle
			canvas.SetPixel(x, y, c, 3, false);
		}

		// HUD
		static const char* names[4] = { "MERGER", "FLYBY ", "RING  ", "TRIPLE" };
		canvas.FillRect(0, 0, 256, ViewY0, 0, 3);
		canvas.HLine(0, 255, ViewY0 - 1, 1, 3);
		char hud[64];
		snprintf(hud, sizeof(hud), "GALAXY FORGE  %s  T+%04u  %d STARS%s", names[_scenario],
			(unsigned)(_simFrame / 6), _n, _paused ? "  PAUSE" : "");
		canvas.DrawText(4, 3, hud, 3, 3);
		if(_frame < 420 && _idle < 420) {
			canvas.DrawText(4, 230, "DPAD:ORBIT  A/B:ZOOM  SEL:SCENE  START:PAUSE", 2, 3);
		}

		_music.Step(mailbox, sfx);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = _scenario;
		mailbox[0x12] = (uint8_t)(_simFrame >> 4);
	}
};
