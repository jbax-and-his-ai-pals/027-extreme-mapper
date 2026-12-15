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
// Kernel 4: 60fps First-Person Dungeon Raycaster ("Crypt 3D")
// Palettes:
//   Pal 0: Crystal / Plasma / HUD (cyan/blue)
//   Pal 1: Crimson Temple / Wraiths / Fire (red/orange)
//   Pal 2: Mossy Pillars / Gems / Minimap (green/teal)
//   Pal 3: Stone Bricks / HUD text (gray/white)
// ============================================================================
class MmcxKernelRaycaster
{
private:
	static constexpr int MapW = 16;
	static constexpr int MapH = 16;

	struct Entity {
		float x, y;
		float vx, vy;
		uint8_t kind; // 0=wraith, 1=gem, 2=bolt
		uint8_t hp;
		bool active;
	};

	uint32_t _frame = 0;
	float _px = 3.5f, _py = 3.5f;
	float _angle = 0.25f;
	float _bobPhase = 0.0f;
	int _recoil = 0;
	int _muzzle = 0;
	int _fireCd = 0;
	int _hurtFlash = 0;
	uint8_t _hp = 100;
	uint16_t _score = 0;
	uint8_t _gems = 0;
	bool _showMap = true;
	bool _paused = false;

	Entity _entities[16];
	float _zBuf[256];

	static uint8_t MapCell(int x, int y)
	{
		static constexpr uint8_t grid[MapH][MapW] = {
			{1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
			{1,0,0,0,0,2,0,0,0,0,3,0,0,0,4,1},
			{1,0,0,0,0,0,0,2,0,0,3,0,4,0,0,1},
			{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
			{1,0,2,0,0,4,0,0,0,3,0,0,2,0,0,1},
			{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
			{1,3,3,0,0,0,2,0,0,2,0,0,0,3,3,1},
			{1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
			{1,0,0,4,0,0,0,0,4,0,0,0,2,0,0,1},
			{1,0,0,0,0,3,0,0,0,0,3,0,0,0,0,1},
			{1,0,2,0,0,3,0,0,0,0,0,0,0,4,0,1},
			{1,0,0,0,0,0,0,2,0,0,0,2,0,0,0,1},
			{1,0,3,0,0,0,0,0,0,4,0,0,0,0,0,1},
			{1,0,3,0,2,0,0,0,0,0,0,3,3,0,0,1},
			{1,4,0,0,0,0,0,0,0,0,0,0,0,0,4,1},
			{1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
		};
		if(x < 0 || x >= MapW || y < 0 || y >= MapH) return 1;
		return grid[y][x];
	}

	static bool IsSolid(float x, float y)
	{
		return MapCell((int)x, (int)y) != 0;
	}

	static uint8_t WallTexShade(uint8_t wall, int tx, int ty, bool side)
	{
		int shade = 11;
		switch(wall) {
			case 1: { // Stone bricks
				bool mortar = (ty % 4 == 0) || (((tx + ((ty / 4) & 1) * 4) % 8) == 0);
				shade = mortar ? 3 : (9 + ((tx ^ ty) & 3));
				break;
			}
			case 2: { // Mossy pillar
				bool trim = (ty <= 1 || ty >= 14 || tx == 0 || tx == 15);
				bool vine = ((tx * 3 + ty) % 7) == 0;
				shade = trim ? 12 : (vine ? 14 : 7);
				break;
			}
			case 3: { // Crimson temple wall
				bool runes = (tx >= 5 && tx <= 10 && ty >= 4 && ty <= 11 && ((tx + ty) & 1));
				shade = runes ? 15 : ((ty == 0 || ty == 15) ? 4 : 9);
				break;
			}
			default: { // Crystal monolith
				bool facet = (abs(tx - 8) + abs(ty - 8)) < 6;
				shade = facet ? 15 : ((tx & 1) == (ty & 1) ? 10 : 6);
				break;
			}
		}
		if(side) shade = std::max(2, shade - 3);
		return (uint8_t)shade;
	}

	static uint8_t WallPal(uint8_t wall)
	{
		switch(wall) {
			case 1: return 3;
			case 2: return 2;
			case 3: return 1;
			default: return 0;
		}
	}

	void SpawnEntities()
	{
		for(int i = 0; i < 16; i++) _entities[i] = Entity{};
		// 6 wraiths placed in visible chambers around the player
		static constexpr float wx[6] = { 6.5f, 4.5f, 8.5f, 11.5f, 7.5f, 12.5f };
		static constexpr float wy[6] = { 3.5f, 7.5f, 5.5f, 3.5f, 10.5f, 12.5f };
		for(int i = 0; i < 6; i++) {
			_entities[i] = { wx[i], wy[i], (i & 1) ? 0.02f : -0.02f, (i & 2) ? 0.015f : -0.015f, 0, 2, true };
		}
		// 6 crystals
		static constexpr float gx[6] = { 5.2f, 2.5f, 8.5f, 13.5f, 6.5f, 11.5f };
		static constexpr float gy[6] = { 2.5f, 5.5f, 7.5f, 5.5f, 12.5f, 9.5f };
		for(int i = 0; i < 6; i++) {
			_entities[6 + i] = { gx[i], gy[i], 0.0f, 0.0f, 1, 1, true };
		}
	}

	void TryMove(float dx, float dy)
	{
		const float r = 0.25f;
		float nx = _px + dx;
		if(!IsSolid(nx - r, _py - r) && !IsSolid(nx + r, _py - r) &&
		   !IsSolid(nx - r, _py + r) && !IsSolid(nx + r, _py + r)) {
			_px = nx;
		}
		float ny = _py + dy;
		if(!IsSolid(_px - r, ny - r) && !IsSolid(_px + r, ny - r) &&
		   !IsSolid(_px - r, ny + r) && !IsSolid(_px + r, ny + r)) {
			_py = ny;
		}
	}

public:
	void Reset()
	{
		_frame = 0;
		_px = 3.5f;
		_py = 3.5f;
		_angle = 0.25f;
		_bobPhase = 0.0f;
		_recoil = 0;
		_muzzle = 0;
		_fireCd = 0;
		_hurtFlash = 0;
		_hp = 100;
		_score = 0;
		_gems = 0;
		_showMap = true;
		_paused = false;
		SpawnEntities();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Start) {
			if(_hp == 0) { Reset(); return; }
			_paused = !_paused;
		}
		if(padNew & MmcxPad::Select) {
			_showMap = !_showMap;
		}

		if(!_paused && _hp > 0) {
			_frame++;
			float dirX = cosf(_angle);
			float dirY = sinf(_angle);
			float strafeX = -dirY;
			float strafeY = dirX;
			bool moved = false;

			if(pad & MmcxPad::B) {
				if(pad & MmcxPad::Left)  { TryMove(-strafeX * 0.07f, -strafeY * 0.07f); moved = true; }
				if(pad & MmcxPad::Right) { TryMove(strafeX * 0.07f, strafeY * 0.07f); moved = true; }
			} else {
				if(pad & MmcxPad::Left)  _angle -= 0.045f;
				if(pad & MmcxPad::Right) _angle += 0.045f;
			}
			if(pad & MmcxPad::Up)   { TryMove(dirX * 0.085f, dirY * 0.085f); moved = true; }
			if(pad & MmcxPad::Down) { TryMove(-dirX * 0.065f, -dirY * 0.065f); moved = true; }
			if(moved) _bobPhase += 0.25f;

			if(_fireCd > 0) _fireCd--;
			if(_recoil > 0) _recoil--;
			if(_muzzle > 0) _muzzle--;
			if(_hurtFlash > 0) _hurtFlash--;

			if((pad & MmcxPad::A) && _fireCd == 0) {
				for(int i = 12; i < 16; i++) {
					if(!_entities[i].active) {
						_entities[i] = { _px + dirX * 0.35f, _py + dirY * 0.35f, dirX * 0.28f, dirY * 0.28f, 2, 1, true };
						_fireCd = 11;
						_recoil = 6;
						_muzzle = 3;
						sfx |= 0x01;
						break;
					}
				}
			}

			// Update entities
			for(int i = 0; i < 16; i++) {
				Entity& e = _entities[i];
				if(!e.active) continue;
				if(e.kind == 0) {
					// Patrol wraith
					float nx = e.x + e.vx;
					float ny = e.y + e.vy;
					if(IsSolid(nx, e.y)) e.vx = -e.vx; else e.x = nx;
					if(IsSolid(e.x, ny)) e.vy = -e.vy; else e.y = ny;

					float dx = _px - e.x, dy = _py - e.y;
					float d2 = dx * dx + dy * dy;
					if(d2 < 0.30f && _hurtFlash == 0) {
						_hp = (_hp > 12) ? (uint8_t)(_hp - 12) : 0;
						_hurtFlash = 18;
						sfx |= 0x08;
					}
				} else if(e.kind == 1) {
					float dx = _px - e.x, dy = _py - e.y;
					if(dx * dx + dy * dy < 0.36f) {
						e.active = false;
						_gems++;
						_score += 250;
						sfx |= 0x04;
					}
				} else if(e.kind == 2) {
					e.x += e.vx;
					e.y += e.vy;
					if(IsSolid(e.x, e.y)) {
						e.active = false;
						continue;
					}
					for(int w = 0; w < 6; w++) {
						if(!_entities[w].active) continue;
						float dx = _entities[w].x - e.x;
						float dy = _entities[w].y - e.y;
						if(dx * dx + dy * dy < 0.28f) {
							e.active = false;
							if(_entities[w].hp > 1) {
								_entities[w].hp--;
							} else {
								_entities[w].active = false;
								_score += 100;
								sfx |= 0x02;
							}
							break;
						}
					}
				}
			}
		}

		// --- Render ---
		canvas.Clear(0, 0);

		// Ceiling & floor gradient (sliver-aligned)
		for(int y = 14; y < 126; y++) {
			int d = (126 - y) >> 3;
			uint8_t sh = (uint8_t)std::clamp(d / 3, 0, 5);
			if(sh > 0) {
				for(int x = 0; x < 256; x++) {
					uint8_t c = MmcxCanvas::Dither4x4(x, y, sh);
					if(c > 1) canvas.SetPixel(x, y, 1, 3);
				}
			}
		}
		for(int y = 126; y < 240; y++) {
			int d = (y - 126) >> 2;
			uint8_t sh = (uint8_t)std::clamp(d / 3, 0, 8);
			for(int x = 0; x < 256; x++) {
				uint8_t c = MmcxCanvas::Dither4x4(x, y, sh);
				if(c > 1) canvas.SetPixel(x, y, (uint8_t)(c - 1), 3);
			}
		}

		float dirX = cosf(_angle);
		float dirY = sinf(_angle);
		float planeX = -dirY * 0.66f;
		float planeY = dirX * 0.66f;

		// 256-column DDA raycast
		for(int x = 0; x < 256; x++) {
			float camX = 2.0f * x / 256.0f - 1.0f;
			float rayDirX = dirX + planeX * camX;
			float rayDirY = dirY + planeY * camX;

			int mapX = (int)_px;
			int mapY = (int)_py;
			float deltaDistX = (rayDirX == 0.0f) ? 1e30f : fabsf(1.0f / rayDirX);
			float deltaDistY = (rayDirY == 0.0f) ? 1e30f : fabsf(1.0f / rayDirY);

			int stepX, stepY;
			float sideDistX, sideDistY;
			if(rayDirX < 0) {
				stepX = -1;
				sideDistX = (_px - mapX) * deltaDistX;
			} else {
				stepX = 1;
				sideDistX = (mapX + 1.0f - _px) * deltaDistX;
			}
			if(rayDirY < 0) {
				stepY = -1;
				sideDistY = (_py - mapY) * deltaDistY;
			} else {
				stepY = 1;
				sideDistY = (mapY + 1.0f - _py) * deltaDistY;
			}

			uint8_t hit = 0;
			bool side = false;
			for(int step = 0; step < 32; step++) {
				if(sideDistX < sideDistY) {
					sideDistX += deltaDistX;
					mapX += stepX;
					side = false;
				} else {
					sideDistY += deltaDistY;
					mapY += stepY;
					side = true;
				}
				hit = MapCell(mapX, mapY);
				if(hit > 0) break;
			}

			float perpDist = side ? (sideDistY - deltaDistY) : (sideDistX - deltaDistX);
			if(perpDist < 0.1f) perpDist = 0.1f;
			_zBuf[x] = perpDist;

			int lineH = (int)(220.0f / perpDist);
			int drawStart = std::max(14, 126 - lineH / 2);
			int drawEnd = std::min(239, 126 + lineH / 2);

			float wallX = side ? (_px + perpDist * rayDirX) : (_py + perpDist * rayDirY);
			wallX -= floorf(wallX);
			int tx = std::clamp((int)(wallX * 16.0f), 0, 15);
			uint8_t pal = WallPal(hit);
			int fog = std::min(11, (int)(perpDist * 1.4f));

			for(int y = drawStart; y <= drawEnd; y++) {
				int ty = std::clamp(((y - (126 - lineH / 2)) * 16) / std::max(1, lineH), 0, 15);
				int sh = (int)WallTexShade(hit, tx, ty, side) - fog;
				sh = std::clamp(sh, 1, 15);
				canvas.SetPixel(x, y, MmcxCanvas::Dither4x4(x, y, sh), pal);
			}
		}

		// Sort & draw billboarded entities back-to-front
		struct SprSort { int idx; float dist2; };
		SprSort order[16];
		int count = 0;
		for(int i = 0; i < 16; i++) {
			if(!_entities[i].active) continue;
			float dx = _entities[i].x - _px;
			float dy = _entities[i].y - _py;
			order[count++] = { i, dx * dx + dy * dy };
		}
		std::sort(order, order + count, [](const SprSort& a, const SprSort& b) {
			return a.dist2 > b.dist2;
		});

		float invDet = 1.0f / (planeX * dirY - dirX * planeY);
		for(int s = 0; s < count; s++) {
			const Entity& e = _entities[order[s].idx];
			float sx = e.x - _px;
			float sy = e.y - _py;
			float tx = invDet * (dirY * sx - dirX * sy);
			float ty = invDet * (-planeY * sx + planeX * sy);
			if(ty <= 0.25f) continue;

			int scrX = (int)(128.0f * (1.0f + tx / ty));
			int sprH = std::min(160, (int)(160.0f / ty));
			int sprW = std::max(4, sprH);
			int bobY = (e.kind == 1) ? (int)(sinf(_frame * 0.12f + order[s].idx) * (10.0f / ty)) : 0;
			int cy = 126 + bobY;

			if(e.kind == 2) {
				sprW = std::max(3, sprH / 3);
				sprH = sprW;
			}

			int x0 = std::max(0, scrX - sprW / 2);
			int x1 = std::min(255, scrX + sprW / 2);
			int y0 = std::max(14, cy - sprH / 2);
			int y1 = std::min(239, cy + sprH / 2);
			uint8_t pal = (e.kind == 0) ? 1 : (e.kind == 1 ? 2 : 0);

			for(int px = x0; px <= x1; px++) {
				if(ty >= _zBuf[px]) continue;
				int u = ((px - (scrX - sprW / 2)) * 8) / std::max(1, sprW);
				for(int py = y0; py <= y1; py++) {
					int v = ((py - (cy - sprH / 2)) * 8) / std::max(1, sprH);
					bool draw = false;
					uint8_t col = 2;
					if(e.kind == 0) {
						// Skull wraith shape
						int dx = abs(u - 4), dy = abs(v - 3);
						if(dx + dy <= 4 && !(v == 2 && (u == 2 || u == 5))) {
							draw = true;
							col = (v <= 1 || (v == 5 && (u & 1))) ? 3 : 2;
						}
					} else if(e.kind == 1) {
						// Diamond gem
						if(abs(u - 4) + abs(v - 4) <= 3) {
							draw = true;
							col = (u + v < 6) ? 3 : 2;
						}
					} else {
						// Plasma bolt
						if((u - 4) * (u - 4) + (v - 4) * (v - 4) <= 10) {
							draw = true;
							col = 3;
						}
					}
					if(draw) canvas.SetPixel(px, py, col, pal);
				}
			}
		}

		// First-person plasma blaster
		int gx = 128 + (int)(cosf(_bobPhase * 0.5f) * 3.0f);
		int gy = 204 + (int)(fabsf(sinf(_bobPhase)) * 4.0f) + _recoil * 2;
		if(_muzzle > 0) {
			canvas.FillRect(gx - 8, gy - 14, 16, 10, 3, 1);
			canvas.FillRect(gx - 4, gy - 18, 8, 6, 3, 0);
		}
		canvas.FillRect(gx - 9, gy, 18, 36, 1, 0);
		canvas.FillRect(gx - 5, gy - 6, 10, 8, 2, 0);
		canvas.FillRect(gx - 2, gy - 6, 4, 24, 3, 0);

		// Top-right minimap (sliver-aligned x=200..248 -> cols 25..30)
		if(_showMap) {
			int mx0 = 200, my0 = 18;
			canvas.FillRect(mx0, my0, 48, 48, 0, 2);
			for(int y = 0; y < MapH; y++) {
				for(int x = 0; x < MapW; x++) {
					if(MapCell(x, y) != 0) {
						canvas.FillRect(mx0 + x * 3, my0 + y * 3, 3, 3, 1, 2);
					}
				}
			}
			for(int i = 0; i < 6; i++) {
				if(_entities[i].active) {
					canvas.FillRect(mx0 + (int)(_entities[i].x * 3) - 1, my0 + (int)(_entities[i].y * 3) - 1, 2, 2, 3, 1);
				}
			}
			canvas.FillRect(mx0 + (int)(_px * 3) - 1, my0 + (int)(_py * 3) - 1, 3, 3, 3, 2);
			canvas.DrawRect(mx0, my0, 48, 48, 2, 2);
		}

		// Top HUD bar
		canvas.FillRect(0, 0, 256, 13, 0, 3);
		canvas.HLine(0, 255, 13, 2, 3);
		char hud[64];
		snprintf(hud, sizeof(hud), "HP:%3u SCORE:%04u GEMS:%u/6", _hp, _score, _gems);
		canvas.DrawText(8, 3, hud, 3, (_hurtFlash > 0) ? 1 : 3);

		if(_hp == 0) {
			canvas.DrawText(74, 114, "YOU DIED - START", 3, 1);
		} else if(_paused) {
			canvas.DrawText(108, 114, "PAUSED", 3, 0);
		}

		uint8_t activeWraiths = 0;
		for(int i = 0; i < 6; i++) if(_entities[i].active) activeWraiths++;

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = activeWraiths;
	}
};
