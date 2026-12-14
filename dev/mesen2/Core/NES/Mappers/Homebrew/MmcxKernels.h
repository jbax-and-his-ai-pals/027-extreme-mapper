#pragma once
#include "pch.h"
#include "NES/Mappers/Homebrew/MmcxCanvas.h"
#include <cmath>
#include <algorithm>
#include <vector>

// Pad1 bitmasks (standard NES controller order written by 6502 to $6000/$6001)
namespace MmcxPad {
	static constexpr uint8_t A      = 0x80;
	static constexpr uint8_t B      = 0x40;
	static constexpr uint8_t Select = 0x20;
	static constexpr uint8_t Start  = 0x10;
	static constexpr uint8_t Up     = 0x08;
	static constexpr uint8_t Down   = 0x04;
	static constexpr uint8_t Left   = 0x02;
	static constexpr uint8_t Right  = 0x01;
}

// ============================================================================
// Kernel 1: 60fps 3D Polygon & Starflight Showcase ("Gfx3D")
// Palette convention:
//   Pal 0: Cyan/Blue (player ship, gates, HUD)
//   Pal 1: Red/Orange (enemies, explosions, alerts)
//   Pal 2: Green/Teal (lasers, radar, terrain)
//   Pal 3: Gray/White (stars, asteroids, highlights)
// ============================================================================
class MmcxKernel3D
{
private:
	struct Vec3 { float x, y, z; };
	struct Tri { int a, b, c; uint8_t pal; int baseShade; };
	struct RenderTri {
		int x0, y0, x1, y1, x2, y2;
		float zAvg;
		uint8_t shade, pal;
	};
	struct Enemy {
		float x, y, z, vx, vy, vz, rot;
		uint8_t kind; // 0=fighter, 1=asteroid
		bool active;
	};
	struct Laser {
		float x, y, z, vx, vy;
		bool active;
	};
	struct Spark {
		float x, y, z, vx, vy, vz;
		uint8_t life;
	};

	uint32_t _frame = 0;
	uint32_t _rng = 0x12345678;
	float _shipX = 0, _shipY = 0;
	float _shipBank = 0, _shipPitch = 0;
	int _fireCd = 0;
	int _boostTimer = 0;
	int _hitFlash = 0;
	uint16_t _score = 0;
	uint8_t _shield = 100;
	uint8_t _wave = 1;
	bool _paused = false;

	Vec3 _stars[64];
	Enemy _enemies[10];
	Laser _lasers[8];
	Spark _sparks[24];

	float RandF()
	{
		_rng = _rng * 1664525u + 1013904223u;
		return (float)((_rng >> 8) & 0xFFFF) / 65535.0f;
	}

	void SpawnEnemy(int idx)
	{
		_enemies[idx].x = (RandF() - 0.5f) * 14.0f;
		_enemies[idx].y = (RandF() - 0.5f) * 9.0f;
		_enemies[idx].z = 38.0f + RandF() * 26.0f;
		_enemies[idx].vx = (RandF() - 0.5f) * 0.06f;
		_enemies[idx].vy = (RandF() - 0.5f) * 0.04f;
		_enemies[idx].vz = -(0.22f + 0.03f * std::min<int>(_wave, 10));
		_enemies[idx].rot = RandF() * 6.28f;
		_enemies[idx].kind = (idx % 3 == 0) ? 1 : 0;
		_enemies[idx].active = true;
	}

	static Vec3 RotXYZ(Vec3 v, float rx, float ry, float rz)
	{
		float cy = cosf(ry), sy = sinf(ry);
		float x1 = v.x * cy + v.z * sy;
		float z1 = -v.x * sy + v.z * cy;
		float cx = cosf(rx), sx = sinf(rx);
		float y2 = v.y * cx - z1 * sx;
		float z2 = v.y * sx + z1 * cx;
		float cz = cosf(rz), sz = sinf(rz);
		return { x1 * cz - y2 * sz, x1 * sz + y2 * cz, z2 };
	}

	static void Project(Vec3 v, int& sx, int& sy)
	{
		float invZ = 190.0f / std::max(0.5f, v.z);
		sx = 128 + (int)(v.x * invZ);
		sy = 112 - (int)(v.y * invZ);
	}

	void EmitMesh(std::vector<RenderTri>& out, const Vec3* verts, int nVerts, const Tri* tris, int nTris,
		Vec3 pos, float rx, float ry, float rz, float scale)
	{
		Vec3 tv[16];
		int sx[16], sy[16];
		for(int i = 0; i < nVerts; i++) {
			Vec3 r = RotXYZ({ verts[i].x * scale, verts[i].y * scale, verts[i].z * scale }, rx, ry, rz);
			tv[i] = { r.x + pos.x, r.y + pos.y, r.z + pos.z };
			if(tv[i].z < 0.8f) return;
			Project(tv[i], sx[i], sy[i]);
		}

		for(int i = 0; i < nTris; i++) {
			const Tri& t = tris[i];
			Vec3 a = tv[t.a], b = tv[t.b], c = tv[t.c];
			Vec3 ab = { b.x - a.x, b.y - a.y, b.z - a.z };
			Vec3 ac = { c.x - a.x, c.y - a.y, c.z - a.z };
			Vec3 n = {
				ab.y * ac.z - ab.z * ac.y,
				ab.z * ac.x - ab.x * ac.z,
				ab.x * ac.y - ab.y * ac.x
			};
			// Backface cull in view space (camera at origin looking +Z)
			float viewDot = n.x * a.x + n.y * a.y + n.z * a.z;
			if(viewDot >= 0.0f) continue;

			float len = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
			if(len < 1e-5f) continue;
			// Light from top-left-front (-0.4, 0.7, -0.6)
			float ndotl = (-0.4f * n.x + 0.7f * n.y - 0.58f * n.z) / len;
			int shade = std::clamp((int)(t.baseShade + ndotl * 8.0f), 1, 15);
			float zAvg = (a.z + b.z + c.z) * 0.3333f;
			out.push_back({ sx[t.a], sy[t.a], sx[t.b], sy[t.b], sx[t.c], sy[t.c], zAvg, (uint8_t)shade, t.pal });
		}
	}

public:
	void Reset()
	{
		_frame = 0;
		_rng = 0x51A7F00Du;
		_shipX = 0; _shipY = -1.2f;
		_shipBank = 0; _shipPitch = 0;
		_fireCd = 0; _boostTimer = 0; _hitFlash = 0;
		_score = 0; _shield = 100; _wave = 1;
		_paused = false;
		for(int i = 0; i < 64; i++) {
			_stars[i] = { (RandF() - 0.5f) * 32.0f, (RandF() - 0.5f) * 24.0f, 2.0f + RandF() * 48.0f };
		}
		for(int i = 0; i < 10; i++) SpawnEnemy(i);
		for(auto& l : _lasers) l.active = false;
		for(auto& s : _sparks) s.life = 0;
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Start) {
			if(_shield == 0) Reset();
			else _paused = !_paused;
		}

		if(!_paused && _shield > 0) {
			_frame++;
			float speedMul = (_boostTimer > 0) ? 2.0f : 1.0f;
			if(_boostTimer > 0) _boostTimer--;
			if((padNew & MmcxPad::B) && _boostTimer == 0) {
				_boostTimer = 24;
				sfx |= 0x08;
			}

			float targetBank = 0, targetPitch = 0;
			if(pad & MmcxPad::Left)  { _shipX -= 0.17f; targetBank =  0.48f; }
			if(pad & MmcxPad::Right) { _shipX += 0.17f; targetBank = -0.48f; }
			if(pad & MmcxPad::Up)    { _shipY += 0.13f; targetPitch =  0.30f; }
			if(pad & MmcxPad::Down)  { _shipY -= 0.13f; targetPitch = -0.30f; }
			_shipX = std::clamp(_shipX, -5.2f, 5.2f);
			_shipY = std::clamp(_shipY, -3.2f, 2.8f);
			_shipBank += (targetBank - _shipBank) * 0.22f;
			_shipPitch += (targetPitch - _shipPitch) * 0.22f;

			if(_fireCd > 0) _fireCd--;
			if((pad & MmcxPad::A) && _fireCd == 0) {
				_fireCd = 7;
				for(int side = -1; side <= 1; side += 2) {
					for(auto& l : _lasers) {
						if(!l.active) {
							l = { _shipX + side * 0.55f, _shipY - 0.1f, 4.6f, side * -0.01f, 0.0f, true };
							break;
						}
					}
				}
				sfx |= 0x01;
			}

			for(auto& st : _stars) {
				st.z -= 0.45f * speedMul;
				if(st.z < 1.5f) {
					st.x = (RandF() - 0.5f) * 32.0f;
					st.y = (RandF() - 0.5f) * 24.0f;
					st.z = 48.0f;
				}
			}

			for(auto& l : _lasers) {
				if(!l.active) continue;
				l.z += 1.45f;
				l.x += l.vx;
				if(l.z > 46.0f) l.active = false;
			}

			for(int i = 0; i < 10; i++) {
				Enemy& e = _enemies[i];
				if(!e.active) { SpawnEnemy(i); continue; }
				e.x += e.vx;
				e.y += e.vy;
				e.z += e.vz * speedMul;
				e.rot += (e.kind == 1) ? 0.05f : 0.03f;

				// Check laser hits
				for(auto& l : _lasers) {
					if(!l.active) continue;
					if(fabsf(l.z - e.z) < 1.8f && fabsf(l.x - e.x) < 1.4f && fabsf(l.y - e.y) < 1.2f) {
						l.active = false;
						_score += (e.kind == 0) ? 25 : 15;
						_wave = (uint8_t)(1 + _score / 250);
						sfx |= 0x04;
						for(int k = 0; k < 8; k++) {
							for(auto& sp : _sparks) {
								if(sp.life == 0) {
									sp = { e.x, e.y, e.z, (RandF() - 0.5f) * 0.35f, (RandF() - 0.5f) * 0.35f, (RandF() - 0.5f) * 0.35f, 18 };
									break;
								}
							}
						}
						SpawnEnemy(i);
						break;
					}
				}

				// Check ship collision or pass
				if(e.z < 4.5f) {
					if(fabsf(e.x - _shipX) < 1.2f && fabsf(e.y - _shipY) < 1.0f) {
						_shield = (_shield > 20) ? (uint8_t)(_shield - 20) : 0;
						_hitFlash = 8;
						sfx |= 0x02;
					}
					SpawnEnemy(i);
				}
			}

			for(auto& sp : _sparks) {
				if(sp.life > 0) {
					sp.x += sp.vx; sp.y += sp.vy; sp.z += sp.vz;
					sp.life--;
				}
			}
			if(_hitFlash > 0) _hitFlash--;
		}

		// --- Render ---
		canvas.Clear(0, _hitFlash ? 1 : 0);

		// Perspective horizon floor grid (subtle cyber-trench)
		for(int gz = 1; gz <= 6; gz++) {
			float z = 4.0f + gz * 6.0f - fmodf(_frame * 0.35f, 6.0f);
			int sxL, syL, sxR, syR;
			Project({ -14.0f - _shipX * 0.3f, -4.2f - _shipY * 0.2f, z }, sxL, syL);
			Project({  14.0f - _shipX * 0.3f, -4.2f - _shipY * 0.2f, z }, sxR, syR);
			canvas.Line(sxL, syL, sxR, syR, 1, 0);
		}

		// Stars
		for(const auto& st : _stars) {
			int sx, sy;
			Project({ st.x - _shipX * 0.2f, st.y - _shipY * 0.2f, st.z }, sx, sy);
			uint8_t c = (st.z < 18.0f) ? 3 : (st.z < 34.0f ? 2 : 1);
			canvas.SetPixel(sx, sy, c, 3);
		}

		// Build triangle list
		std::vector<RenderTri> triList;
		triList.reserve(96);

		// Enemy fighter mesh (delta dart, 5 verts, 6 tris)
		static constexpr Vec3 fighterV[5] = {
			{ 0.0f,  0.0f, -1.2f }, // nose toward camera
			{-1.1f, -0.1f,  0.7f }, // left wing
			{ 1.1f, -0.1f,  0.7f }, // right wing
			{ 0.0f,  0.5f,  0.6f }, // top fin
			{ 0.0f, -0.35f, 0.6f }  // belly
		};
		static constexpr Tri fighterT[6] = {
			{0, 3, 1, 1, 8}, {0, 2, 3, 1, 8},
			{0, 1, 4, 1, 6}, {0, 4, 2, 1, 6},
			{1, 3, 2, 1, 10}, {1, 2, 4, 1, 5}
		};

		// Asteroid octahedron (6 verts, 8 tris)
		static constexpr Vec3 rockV[6] = {
			{0, 1, 0}, {0, -1, 0}, {-1, 0, 0}, {1, 0, 0}, {0, 0, -1}, {0, 0, 1}
		};
		static constexpr Tri rockT[8] = {
			{0,4,2, 3, 8}, {0,3,4, 3, 8}, {0,2,5, 3, 7}, {0,5,3, 3, 7},
			{1,2,4, 3, 6}, {1,4,3, 3, 6}, {1,5,2, 3, 5}, {1,3,5, 3, 5}
		};

		for(const auto& e : _enemies) {
			if(!e.active) continue;
			Vec3 rel = { e.x - _shipX * 0.35f, e.y - _shipY * 0.35f, e.z };
			if(e.kind == 0) {
				EmitMesh(triList, fighterV, 5, fighterT, 6, rel, sinf(e.rot) * 0.25f, 0.2f, cosf(e.rot) * 0.35f, 0.95f);
			} else {
				EmitMesh(triList, rockV, 6, rockT, 8, rel, e.rot, e.rot * 0.7f, 0.2f, 0.9f);
			}
		}

		// Player Arwing-style ship at z = 4.5
		static constexpr Vec3 shipV[5] = {
			{ 0.0f,  0.0f,  1.4f }, // nose forward (+Z)
			{-1.2f, -0.15f,-0.6f }, // left wing
			{ 1.2f, -0.15f,-0.6f }, // right wing
			{ 0.0f,  0.45f,-0.4f }, // canopy
			{ 0.0f, -0.25f,-0.5f }  // fuselage bottom
		};
		static constexpr Tri shipT[6] = {
			{0, 1, 3, 0, 9}, {0, 3, 2, 0, 9},
			{0, 4, 1, 0, 7}, {0, 2, 4, 0, 7},
			{1, 2, 3, 0, 12}, {1, 4, 2, 0, 5}
		};
		float roll = _shipBank + ((_boostTimer > 0) ? (_boostTimer * 0.26f) : 0.0f);
		EmitMesh(triList, shipV, 5, shipT, 6, { _shipX * 0.65f, _shipY * 0.65f, 4.5f }, _shipPitch, 0.0f, roll, 0.85f);

		std::sort(triList.begin(), triList.end(), [](const RenderTri& a, const RenderTri& b) {
			return a.zAvg > b.zAvg;
		});
		for(const auto& rt : triList) {
			canvas.DrawTriDithered(rt.x0, rt.y0, rt.x1, rt.y1, rt.x2, rt.y2, rt.shade, rt.pal);
		}

		// Lasers
		for(const auto& l : _lasers) {
			if(!l.active) continue;
			int x0, y0, x1, y1;
			Project({ l.x - _shipX * 0.35f, l.y - _shipY * 0.35f, l.z }, x0, y0);
			Project({ l.x - _shipX * 0.35f, l.y - _shipY * 0.35f, l.z + 2.2f }, x1, y1);
			canvas.Line(x0, y0, x1, y1, 3, 2);
		}

		// Sparks
		for(const auto& sp : _sparks) {
			if(sp.life == 0) continue;
			int sx, sy;
			Project({ sp.x - _shipX * 0.35f, sp.y - _shipY * 0.35f, sp.z }, sx, sy);
			canvas.FillRect(sx - 1, sy - 1, 2, 2, (sp.life > 9) ? 3 : 2, 1);
		}

		// Crosshair reticle
		int rx, ry;
		Project({ _shipX * 0.65f, _shipY * 0.65f, 16.0f }, rx, ry);
		canvas.Line(rx - 5, ry, rx - 2, ry, 3, 2);
		canvas.Line(rx + 2, ry, rx + 5, ry, 3, 2);
		canvas.Line(rx, ry - 5, rx, ry - 2, 3, 2);
		canvas.Line(rx, ry + 2, rx, ry + 5, 3, 2);

		// Top HUD bar
		canvas.FillRect(0, 0, 256, 12, 0, 0);
		canvas.HLine(0, 255, 12, 1, 0);
		char hud[64];
		snprintf(hud, sizeof(hud), "SCORE:%04u  W:%u  SHLD:%3u", _score, _wave, _shield);
		canvas.DrawText(8, 3, hud, 3, 0);
		if(_shield == 0) {
			canvas.DrawText(78, 108, "GAME OVER - START", 3, 1);
		} else if(_paused) {
			canvas.DrawText(104, 108, "PAUSED", 3, 0);
		}

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = (uint8_t)(_score & 0xFF);
		mailbox[0x12] = (uint8_t)((_score >> 8) & 0xFF);
		mailbox[0x13] = _shield;
	}
};

// ============================================================================
// Kernel 2: Deep Colony & Cellular Automata Sim ("ColonySim")
// World: 96 x 72 cells, rendered at 3x3 px (85x72 visible or 80x70 viewport + HUD)
// Palettes:
//   Pal 0: Earth/Stone/HUD (dark brown, tan, white)
//   Pal 1: Lava/Fire/Ore (red, orange, yellow)
//   Pal 2: Water/Moss/Colonists (teal, cyan, bright green)
//   Pal 3: Sand/Obsidian/Stockpile (purple-gray, gold, white)
// ============================================================================
class MmcxKernelColony
{
public:
	static constexpr int W = 96;
	static constexpr int H = 72;

	enum Cell : uint8_t {
		Air = 0, Dirt, Rock, Ore, Water, Lava, Obsidian, Sand, Wall, Stockpile, Moss
	};

	struct Colonist {
		int x, y;
		int8_t dir;
		bool carrying;
		uint8_t cooldown;
	};

private:
	uint8_t _grid[H][W] = {};
	Colonist _cols[12] = {};
	int _colCount = 6;
	int _curX = 48, _curY = 24;
	int _camX = 8, _camY = 0;
	uint8_t _tool = 0; // 0=DIG, 1=WATER, 2=LAVA, 3=SAND, 4=WALL, 5=SPAWN
	uint16_t _oreStored = 0;
	uint32_t _frame = 0;
	uint32_t _rng = 0xC0104E01u;
	bool _paused = false;

	uint32_t Rand() { _rng = _rng * 1664525u + 1013904223u; return _rng; }

	bool IsSolid(int x, int y) const
	{
		if(x < 0 || x >= W || y < 0 || y >= H) return true;
		uint8_t c = _grid[y][x];
		return c != Air && c != Water && c != Lava && c != Stockpile;
	}

public:
	void Reset()
	{
		_frame = 0;
		_rng = 0xC0104E01u;
		_oreStored = 0;
		_colCount = 6;
		_curX = 48; _curY = 22;
		_camX = 8; _camY = 0;
		_tool = 0;
		_paused = false;

		for(int y = 0; y < H; y++) {
			for(int x = 0; x < W; x++) {
				if(y < 18) {
					_grid[y][x] = Air;
				} else if(y < 20) {
					_grid[y][x] = ((x + y) % 5 == 0) ? Moss : Dirt;
				} else if(y > 62) {
					_grid[y][x] = (y > 67 && x > 28 && x < 68) ? Lava : Rock;
				} else {
					uint32_t r = Rand() >> 16;
					if((r & 31) == 0) _grid[y][x] = Ore;
					else if((r & 63) == 1 && y > 35) _grid[y][x] = Water;
					else if((r & 15) < 3) _grid[y][x] = Rock;
					else _grid[y][x] = Dirt;
				}
			}
		}
		// Carve starting cavern + stockpile
		for(int y = 16; y <= 24; y++) {
			for(int x = 40; x <= 56; x++) _grid[y][x] = Air;
		}
		for(int x = 45; x <= 51; x++) _grid[25][x] = Wall;
		_grid[24][47] = Stockpile;
		_grid[24][48] = Stockpile;
		_grid[24][49] = Stockpile;

		for(int i = 0; i < 12; i++) {
			_cols[i] = { 43 + (i % 10), 23, (i & 1) ? 1 : -1, false, (uint8_t)(i * 2) };
		}
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Start) _paused = !_paused;
		if(padNew & MmcxPad::Select) { _tool = (_tool + 1) % 6; sfx |= 0x01; }
		if(padNew & MmcxPad::B) { _tool = (_tool + 1) % 6; sfx |= 0x01; }

		if((_frame & 1) == 0) {
			if(pad & MmcxPad::Left)  _curX = std::max(1, _curX - 1);
			if(pad & MmcxPad::Right) _curX = std::min(W - 2, _curX + 1);
			if(pad & MmcxPad::Up)    _curY = std::max(1, _curY - 1);
			if(pad & MmcxPad::Down)  _curY = std::min(H - 2, _curY + 1);
		}
		// Smooth camera follow (viewport is 64x54 cells @ 4px = 256x216, below 24px HUD)
		_camX = std::clamp(_curX - 32, 0, W - 64);
		_camY = std::clamp(_curY - 27, 0, H - 54);

		if(pad & MmcxPad::A) {
			if(_tool == 0) { // DIG 2x2
				for(int dy = 0; dy <= 1; dy++)
					for(int dx = 0; dx <= 1; dx++)
						if(_grid[_curY + dy][_curX + dx] != Stockpile) {
							if(_grid[_curY + dy][_curX + dx] == Ore) _oreStored += 5;
							_grid[_curY + dy][_curX + dx] = Air;
						}
				sfx |= 0x02;
			} else if(_tool == 1) {
				_grid[_curY][_curX] = Water;
			} else if(_tool == 2) {
				_grid[_curY][_curX] = Lava;
			} else if(_tool == 3) {
				_grid[_curY][_curX] = Sand;
			} else if(_tool == 4) {
				_grid[_curY][_curX] = Wall;
			} else if(_tool == 5 && (padNew & MmcxPad::A) && _colCount < 12) {
				_cols[_colCount++] = { _curX, _curY, 1, false, 0 };
				sfx |= 0x04;
			}
		}

		_frame++;
		if(!_paused) {
			// Cellular automata pass (bottom-up for falling elements)
			for(int y = H - 2; y >= 1; y--) {
				bool lr = (_frame & 1) != 0;
				for(int i = 1; i < W - 1; i++) {
					int x = lr ? i : (W - 1 - i);
					uint8_t c = _grid[y][x];
					if(c == Sand) {
						if(_grid[y + 1][x] == Air || _grid[y + 1][x] == Water) {
							std::swap(_grid[y][x], _grid[y + 1][x]);
						} else if(_grid[y + 1][x - 1] == Air) {
							std::swap(_grid[y][x], _grid[y + 1][x - 1]);
						} else if(_grid[y + 1][x + 1] == Air) {
							std::swap(_grid[y][x], _grid[y + 1][x + 1]);
						}
					} else if(c == Water || c == Lava) {
						if(c == Lava && (_grid[y + 1][x] == Water || _grid[y - 1][x] == Water || _grid[y][x - 1] == Water || _grid[y][x + 1] == Water)) {
							_grid[y][x] = Obsidian;
							continue;
						}
						if(c == Lava && (_frame & 3) != 0) continue; // lava flows slower
						if(_grid[y + 1][x] == Air) {
							_grid[y + 1][x] = c;
							_grid[y][x] = Air;
						} else {
							int d = ((Rand() >> 16) & 1) ? 1 : -1;
							if(_grid[y][x + d] == Air) {
								_grid[y][x + d] = c;
								_grid[y][x] = Air;
							} else if(_grid[y][x - d] == Air) {
								_grid[y][x - d] = c;
								_grid[y][x] = Air;
							}
						}
					}
				}
			}

			// Step autonomous colonists
			if((_frame % 4) == 0) {
				for(int i = 0; i < _colCount; i++) {
					Colonist& col = _cols[i];
					// Gravity
					if(!IsSolid(col.x, col.y + 1)) {
						col.y++;
						continue;
					}
					// If carrying ore and near stockpile (x=47..49, y=24)
					if(col.carrying) {
						if(abs(col.x - 48) <= 2 && abs(col.y - 24) <= 2) {
							col.carrying = false;
							_oreStored += 10;
							sfx |= 0x04;
						} else {
							col.dir = (col.x < 48) ? 1 : -1;
						}
					}
					int nx = col.x + col.dir;
					if(nx <= 1 || nx >= W - 2) { col.dir = -col.dir; continue; }
					uint8_t ahead = _grid[col.y][nx];
					if(ahead == Lava) { col.dir = -col.dir; continue; }
					if(IsSolid(nx, col.y)) {
						// Can step up 1 block?
						if(!IsSolid(nx, col.y - 1) && !IsSolid(col.x, col.y - 1)) {
							col.x = nx;
							col.y--;
						} else if(ahead == Dirt || ahead == Ore) {
							// Mine it!
							if(ahead == Ore) col.carrying = true;
							_grid[col.y][nx] = Air;
						} else {
							col.dir = -col.dir;
						}
					} else {
						col.x = nx;
						if((Rand() & 0x3F) == 0) col.dir = -col.dir;
					}
				}
			}
		}

		// --- Render (64x54 cells @ 4x4 px = 256x216, HUD at y=0..23) ---
		canvas.Clear(0, 0);

		// Subtle sky/cavern background: stars above ground, subtle rock strata underground
		for(int vy = 0; vy < 54; vy++) {
			int wy = _camY + vy;
			int py = 24 + vy * 4;
			for(int vx = 0; vx < 64; vx++) {
				int wx = _camX + vx;
				int px = vx * 4;
				uint8_t cell = _grid[wy][wx];
				if(cell == Air) {
					// Background: sparse stars in sky, faint cavern dots underground
					uint32_t bgH = (uint32_t)(wx * 73856093u ^ wy * 19349663u);
					if(wy < 19 && (bgH & 63) == 0) {
						canvas.SetPixel(px + 1, py + 1, 2, 3);
					} else if(wy >= 20 && (bgH & 31) == 0) {
						canvas.SetPixel(px + 2, py + 2, 1, 3);
					}
					continue;
				}

				bool airAbove = (wy > 0) && (_grid[wy - 1][wx] == Air);
				uint32_t h = (uint32_t)(wx * 2654435761u ^ wy * 2246822519u);

				if(cell == Dirt) {
					if(airAbove) {
						// Grassy/mossy top crust
						canvas.FillRect(px, py, 4, 2, 3, 2);
						canvas.FillRect(px, py + 2, 4, 2, 1, 0);
						if(h & 1) canvas.SetPixel(px + 1, py, 2, 2);
					} else {
						canvas.FillRect(px, py, 4, 4, 1, 0);
						canvas.SetPixel(px + (h & 3), py + ((h >> 2) & 3), 2, 0);
						if((h & 7) == 0) canvas.SetPixel(px + ((h >> 4) & 3), py + 2, 2, 0);
					}
				} else if(cell == Rock) {
					// Beveled stone block
					canvas.FillRect(px, py, 4, 4, 1, 3);
					canvas.HLine(px, px + 2, py, 2, 3);
					canvas.SetPixel(px, py + 1, 2, 3);
					canvas.SetPixel(px + 3, py + 3, 0, 3);
				} else if(cell == Ore) {
					// Stone host with sparkling gold nugget
					canvas.FillRect(px, py, 4, 4, 1, 3);
					uint8_t glint = (((_frame >> 3) + wx + wy) & 3) == 0 ? 3 : 2;
					canvas.FillRect(px + 1, py + 1, 2, 2, glint, 1);
					canvas.SetPixel(px + 1, py + 1, 3, 1);
				} else if(cell == Water) {
					int wave = ((wx + (_frame >> 3)) & 3);
					canvas.FillRect(px, py, 4, 4, 1, 2);
					if(airAbove) {
						canvas.HLine(px, px + 3, py, (wave < 2) ? 3 : 2, 2);
					} else if(wave == 0) {
						canvas.HLine(px + 1, px + 2, py + 1, 2, 2);
					}
				} else if(cell == Lava) {
					int pulse = ((wx + wy + (_frame >> 2)) & 3);
					canvas.FillRect(px, py, 4, 4, 2, 1);
					if(airAbove || pulse == 0) {
						canvas.HLine(px, px + 3, py + (pulse & 1), 3, 1);
					}
				} else if(cell == Obsidian) {
					canvas.FillRect(px, py, 4, 4, 1, 3);
					canvas.SetPixel(px + 1, py + 1, 3, 3);
					canvas.SetPixel(px + 2, py + 2, 2, 3);
				} else if(cell == Sand) {
					canvas.FillRect(px, py, 4, 4, 2, 3);
					canvas.SetPixel(px + (h & 3), py + ((h >> 2) & 3), 3, 3);
					canvas.SetPixel(px + ((h >> 3) & 3), py + ((h >> 5) & 3), 1, 3);
				} else if(cell == Wall) {
					// Brick masonry
					canvas.FillRect(px, py, 4, 4, 2, 0);
					canvas.HLine(px, px + 3, py, 3, 0);
					canvas.HLine(px, px + 3, py + 2, 1, 0);
					canvas.SetPixel(px + ((wy & 1) ? 1 : 3), py + 1, 1, 0);
				} else if(cell == Stockpile) {
					// Supply crate
					canvas.FillRect(px, py, 4, 4, 2, 1);
					canvas.HLine(px, px + 3, py, 3, 1);
					canvas.HLine(px, px + 3, py + 3, 3, 1);
					canvas.SetPixel(px + 1, py + 1, 3, 1);
				} else if(cell == Moss) {
					canvas.FillRect(px, py + 1, 4, 3, 2, 2);
					canvas.SetPixel(px + 1, py, 3, 2);
					canvas.SetPixel(px + 3, py, 3, 2);
				}
			}
		}

		// Animated 4x7 Colonists (miner helmet, body, animated stride, carried ore)
		for(int i = 0; i < _colCount; i++) {
			int vx = _cols[i].x - _camX;
			int vy = _cols[i].y - _camY;
			if(vx >= 0 && vx < 64 && vy >= 1 && vy < 54) {
				int px = vx * 4;
				int py = 24 + vy * 4 - 3;
				int step = ((_frame >> 2) + i) & 1;
				// Helmet + face
				canvas.HLine(px, px + 3, py, 3, 1);
				canvas.HLine(px + 1, px + 2, py + 1, 3, 0);
				// Tunic
				canvas.FillRect(px, py + 2, 4, 3, 2, 2);
				// Animated legs
				canvas.SetPixel(px + (step ? 0 : 1), py + 5, 1, 0);
				canvas.SetPixel(px + (step ? 3 : 2), py + 5, 1, 0);
				// Carried gold ore overhead
				if(_cols[i].carrying) {
					canvas.FillRect(px + 1, py - 2, 2, 2, 3, 1);
				}
			}
		}

		// Crisp corner-bracket cursor
		{
			int cx = (_curX - _camX) * 4;
			int cy = 24 + (_curY - _camY) * 4;
			uint8_t cCol = ((_frame & 8) == 0) ? 3 : 2;
			int sz = (_tool == 0) ? 8 : 4;
			canvas.HLine(cx - 1, cx + 1, cy - 1, cCol, 0);
			canvas.SetPixel(cx - 1, cy, cCol, 0);
			canvas.HLine(cx + sz - 2, cx + sz, cy - 1, cCol, 0);
			canvas.SetPixel(cx + sz, cy, cCol, 0);
			canvas.HLine(cx - 1, cx + 1, cy + sz, cCol, 0);
			canvas.SetPixel(cx - 1, cy + sz - 1, cCol, 0);
			canvas.HLine(cx + sz - 2, cx + sz, cy + sz, cCol, 0);
			canvas.SetPixel(cx + sz, cy + sz - 1, cCol, 0);
		}

		// Top HUD
		static const char* toolNames[6] = { "DIG", "WTR", "LAVA", "SAND", "WALL", "SIM" };
		canvas.FillRect(0, 0, 256, 22, 0, 0);
		canvas.HLine(0, 255, 22, 2, 0);
		char hud[64];
		snprintf(hud, sizeof(hud), "ORE:%03u  POP:%02d  TOOL:%s", _oreStored, _colCount, toolNames[_tool]);
		canvas.DrawText(8, 5, hud, 3, 0);
		canvas.DrawText(8, 13, "A:USE  B:TOOL  START:PAUSE", 2, 3);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = (uint8_t)(_oreStored & 0xFF);
		mailbox[0x12] = (uint8_t)_colCount;
		mailbox[0x13] = _tool;
	}
};

// ============================================================================
// Kernel 3: Seamless Multi-Biome Open World Streamer ("WorldStream")
// Continuous 4096x4096 pixel world with 5 biomes, parallax sky/clouds,
// animated water/lava/crystals, and zero loading screens.
// ============================================================================
class MmcxKernelWorld
{
private:
	float _px = 512.0f, _py = 512.0f;
	uint32_t _frame = 0;
	uint8_t _biome = 0;
	uint8_t _sonar = 0;
	uint8_t _facing = 0; // 0=R,1=L

	static uint32_t Hash2(int x, int y)
	{
		uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return h ^ (h >> 16);
	}

	static uint8_t BiomeAt(int wx, int wy)
	{
		// Smooth deterministic regions across 4096x4096
		int rx = (wx >> 9) & 7;
		int ry = (wy >> 9) & 7;
		return (uint8_t)((rx * 3 + ry * 5) % 5);
	}

public:
	void Reset()
	{
		_px = 400.0f;
		_py = 400.0f;
		_frame = 0;
		_biome = 0;
		_sonar = 0;
		_facing = 0;
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		float spd = (pad & MmcxPad::B) ? 3.5f : 1.8f;
		bool moving = false;
		if(pad & MmcxPad::Left)  { _px -= spd; _facing = 1; moving = true; }
		if(pad & MmcxPad::Right) { _px += spd; _facing = 0; moving = true; }
		if(pad & MmcxPad::Up)    { _py -= spd; moving = true; }
		if(pad & MmcxPad::Down)  { _py += spd; moving = true; }
		if(padNew & MmcxPad::A)  { _sonar = 32; sfx |= 0x04; }
		if(moving && (_frame % 12) == 0) sfx |= 0x01;
		if(_sonar > 0) _sonar--;

		_frame++;
		int camX = (int)_px - 128;
		int camY = (int)_py - 120;
		_biome = BiomeAt((int)_px, (int)_py);

		canvas.Clear(0, 0);

		// Stream unique per-pixel / per-sliver world terrain
		for(int sy = 16; sy < 240; sy++) {
			int wy = camY + sy;
			for(int sx = 0; sx < 256; sx++) {
				int wx = camX + sx;
				uint8_t b = BiomeAt(wx, wy);
				uint32_t h = Hash2(wx >> 3, wy >> 3);
				int lx = wx & 7, ly = wy & 7;

				uint8_t col = 0, pal = 0;
				if(b == 0) {
					// Emerald Coast: water waves & mossy ruins
					if((h & 7) < 3) {
						int wave = ((wx + (_frame >> 2)) >> 3) & 1;
						col = (ly == 3 && wave) ? 3 : 2;
						pal = 2; // Water/teal
					} else {
						col = ((h & 31) == 10 && lx > 1 && lx < 6 && ly > 1 && ly < 6) ? 3 : 1;
						pal = 0;
					}
				} else if(b == 1) {
					// Amber Canyon: stratified mesa & cacti
					col = ((wy & 7) == 0 || (h & 3) == 0) ? 2 : 1;
					pal = 1;
					if((h & 63) == 7 && lx >= 3 && lx <= 4) { col = 3; pal = 2; }
				} else if(b == 2) {
					// Crystal Cavern: glowing shards
					col = ((h & 15) == 3 && (lx + ly == 7 || lx == ly)) ? 3 : ((h & 3) ? 1 : 0);
					pal = ((h & 15) == 3) ? 2 : 3;
				} else if(b == 3) {
					// Obsidian Magma Spire: lava cracks
					bool crack = ((wx ^ wy) & 15) == 0 && (h & 3) == 0;
					col = crack ? (((_frame >> 3) & 1) ? 3 : 2) : 1;
					pal = crack ? 1 : 3;
				} else {
					// Astral Citadel: geometric energy grid
					bool grid = (wx & 15) == 0 || (wy & 15) == 0;
					col = grid ? 2 : ((h & 31) == 0 ? 3 : 0);
					pal = 0;
				}

				// Sonar pulse ring
				if(_sonar > 0) {
					int dx = sx - 128, dy = sy - 120;
					int dist = (int)sqrtf((float)(dx * dx + dy * dy));
					int r = (32 - _sonar) * 4;
					if(abs(dist - r) <= 2) { col = 3; pal = 2; }
				}

				if(col != 0) canvas.SetPixel(sx, sy, col, pal);
			}
		}

		// Hero + orbiting companion orb at screen center
		int bob = ((_frame >> 3) & 1) && moving ? -1 : 0;
		canvas.FillRect(125, 114 + bob, 6, 10, 3, 0);
		canvas.FillRect(126, 116 + bob, 4, 4, 2, 1);
		int orbX = 128 + (int)(cosf(_frame * 0.08f) * 14.0f);
		int orbY = 120 + (int)(sinf(_frame * 0.08f) * 10.0f);
		canvas.FillRect(orbX - 1, orbY - 1, 3, 3, 3, 2);

		// Top HUD
		static const char* bNames[5] = { "COAST", "CANYON", "CRYSTAL", "MAGMA", "CITADEL" };
		canvas.FillRect(0, 0, 256, 15, 0, 0);
		canvas.HLine(0, 255, 15, 2, 0);
		char hud[64];
		snprintf(hud, sizeof(hud), "BIOME:%-7s X:%04d Y:%04d", bNames[_biome], (int)_px, (int)_py);
		canvas.DrawText(8, 4, hud, 3, 0);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = _biome;
	}
};
