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
// Kernel 7: Real-Time Voxel Terrain Flight ("Voxel Flight")
// Palettes:
//   Pal 0: Ocean / Sky / HUD (blue/cyan)
//   Pal 1: Canyon / Mesa / Lava (red/amber)
//   Pal 2: Forest / Emerald Islands (green)
//   Pal 3: Mountain Peaks / Clouds / Rings (gray/white)
// ============================================================================
class MmcxKernelVoxel
{
private:
	static constexpr int MapSize = 256;

	struct Ring {
		float x, y, z;
		bool active;
	};

	uint8_t _height[MapSize * MapSize];
	uint8_t _biomeMap[MapSize * MapSize];
	int _yBuf[256];
	Ring _rings[8];

	uint32_t _frame = 0;
	float _px = 128.0f, _py = 128.0f, _pz = 88.0f;
	float _yaw = 0.4f;
	float _roll = 0.0f;
	float _speed = 0.55f;
	uint8_t _world = 0; // 0=ISLANDS, 1=CANYONS, 2=VOLCANO
	uint16_t _ringCount = 0;
	bool _paused = false;

	static float HashF(int x, int y, uint32_t seed)
	{
		uint32_t h = (uint32_t)(x & 255) * 374761393u + (uint32_t)(y & 255) * 668265263u + seed * 1442695041u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return (float)((h >> 8) & 0xFFFF) / 65535.0f;
	}

	static float SmoothNoise(float x, float y, int period, uint32_t seed)
	{
		int x0 = ((int)floorf(x)) % period; if(x0 < 0) x0 += period;
		int y0 = ((int)floorf(y)) % period; if(y0 < 0) y0 += period;
		int x1 = (x0 + 1) % period;
		int y1 = (y0 + 1) % period;
		float sx = x - floorf(x);
		float sy = y - floorf(y);
		sx = sx * sx * (3.0f - 2.0f * sx);
		sy = sy * sy * (3.0f - 2.0f * sy);
		float n00 = HashF(x0, y0, seed);
		float n10 = HashF(x1, y0, seed);
		float n01 = HashF(x0, y1, seed);
		float n11 = HashF(x1, y1, seed);
		float nx0 = n00 + (n10 - n00) * sx;
		float nx1 = n01 + (n11 - n01) * sx;
		return nx0 + (nx1 - nx0) * sy;
	}

	void BuildTerrain()
	{
		uint32_t seed = 101u + _world * 777u;
		for(int y = 0; y < MapSize; y++) {
			for(int x = 0; x < MapSize; x++) {
				float n1 = SmoothNoise(x * 0.03125f, y * 0.03125f, 8, seed);
				float n2 = SmoothNoise(x * 0.0625f,  y * 0.0625f,  16, seed + 13);
				float n3 = SmoothNoise(x * 0.125f,   y * 0.125f,   32, seed + 29);
				float v = n1 * 0.58f + n2 * 0.28f + n3 * 0.14f;

				int h = 0;
				uint8_t pal = 2;
				if(_world == 0) {
					// Emerald Islands & Ocean
					h = (int)(v * 115.0f);
					if(h < 42) { h = 42; pal = 0; }
					else if(h < 50) { pal = 1; } // sandy shore
					else if(h < 82) { pal = 2; } // emerald forest
					else { pal = 3; }            // rocky peaks
				} else if(_world == 1) {
					// Red Canyons & River
					float terraced = floorf(v * 7.0f) / 7.0f;
					h = 26 + (int)((v * 0.35f + terraced * 0.65f) * 95.0f);
					if(h < 46) { h = 46; pal = 0; } // river
					else if(h < 92) { pal = 1; }    // canyon walls
					else { pal = 3; }               // plateau rim
				} else {
					// Obsidian Volcano & Lava
					h = (int)(v * 124.0f);
					if(h < 40) { h = 40; pal = 1; } // glowing lava
					else if(h < 86) { pal = 3; }    // basalt
					else { pal = 1; }               // caldera glow
				}
				int idx = (y << 8) + x;
				_height[idx] = (uint8_t)std::clamp(h, 1, 130);
				_biomeMap[idx] = pal;
			}
		}
	}

	void SpawnRings()
	{
		for(int i = 0; i < 8; i++) {
			float rx = fmodf(32.0f + i * 31.0f, 256.0f);
			float ry = fmodf(48.0f + i * 47.0f, 256.0f);
			int idx = (((int)ry & 255) << 8) + ((int)rx & 255);
			_rings[i] = { rx, ry, (float)_height[idx] + 28.0f, true };
		}
	}

public:
	void Reset()
	{
		_frame = 0;
		_px = 128.0f;
		_py = 128.0f;
		_pz = 92.0f;
		_yaw = 0.4f;
		_roll = 0.0f;
		_speed = 0.55f;
		_world = 0;
		_ringCount = 0;
		_paused = false;
		BuildTerrain();
		SpawnRings();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Start) _paused = !_paused;
		if(padNew & MmcxPad::Select) {
			_world = (uint8_t)((_world + 1) % 3);
			BuildTerrain();
			sfx |= 0x04;
		}

		if(!_paused) {
			_frame++;
			float turn = 0.0f;
			if(pad & MmcxPad::Left)  turn = -0.028f;
			if(pad & MmcxPad::Right) turn = 0.028f;
			_yaw += turn;
			_roll = _roll * 0.8f + turn * 240.0f;

			if(pad & MmcxPad::Up)   _pz += 0.9f;
			if(pad & MmcxPad::Down) _pz -= 0.9f;

			bool boosting = (pad & MmcxPad::A) != 0;
			bool slowing  = (pad & MmcxPad::B) != 0;
			_speed = boosting ? 1.05f : (slowing ? 0.30f : 0.60f);
			if(boosting && (_frame % 8) == 0) sfx |= 0x02;

			_px = fmodf(_px + cosf(_yaw) * _speed + 256.0f, 256.0f);
			_py = fmodf(_py + sinf(_yaw) * _speed + 256.0f, 256.0f);

			int gIdx = (((int)_py & 255) << 8) + ((int)_px & 255);
			float minAlt = (float)_height[gIdx] + 18.0f;
			_pz = std::clamp(_pz, minAlt, 155.0f);

			// Check ring collection
			for(int i = 0; i < 8; i++) {
				if(!_rings[i].active) continue;
				float dx = _rings[i].x - _px;
				float dy = _rings[i].y - _py;
				if(dx > 128.0f) dx -= 256.0f; else if(dx < -128.0f) dx += 256.0f;
				if(dy > 128.0f) dy -= 256.0f; else if(dy < -128.0f) dy += 256.0f;
				float dz = _rings[i].z - _pz;
				if(dx * dx + dy * dy < 36.0f && fabsf(dz) < 26.0f) {
					_ringCount++;
					sfx |= 0x01;
					_rings[i].x = fmodf(_rings[i].x + 73.0f, 256.0f);
					_rings[i].y = fmodf(_rings[i].y + 111.0f, 256.0f);
					int nIdx = (((int)_rings[i].y & 255) << 8) + ((int)_rings[i].x & 255);
					_rings[i].z = (float)_height[nIdx] + 28.0f;
				}
			}
		}

		// --- Render ---
		canvas.Clear(0, 0);

		// Sky gradient
		for(int y = 14; y < 96; y++) {
			int sh = (y - 14) / 8;
			for(int x = 0; x < 256; x++) {
				uint8_t c = MmcxCanvas::Dither4x4(x, y, std::clamp(sh, 1, 9));
				if(c > 1) canvas.SetPixel(x, y, (uint8_t)(c - 1), (_world == 2) ? 1 : 0);
			}
		}

		for(int x = 0; x < 256; x++) _yBuf[x] = 239;

		float sinY = sinf(_yaw), cosY = cosf(_yaw);
		float fov = 0.72f;
		float pLeftX  = cosY - sinY * fov;
		float pLeftY  = sinY + cosY * fov;
		float pRightX = cosY + sinY * fov;
		float pRightY = sinY - cosY * fov;
		// Swap left/right so Right turns clockwise
		std::swap(pLeftX, pRightX);
		std::swap(pLeftY, pRightY);

		float z = 1.5f;
		float dz = 0.85f;
		const int horizon = 92;

		for(int step = 0; step < 86; step++) {
			float lx = _px + pLeftX * z;
			float ly = _py + pLeftY * z;
			float rx = _px + pRightX * z;
			float ry = _py + pRightY * z;
			float dx = (rx - lx) / 256.0f;
			float dy = (ry - ly) / 256.0f;
			float invZ = 140.0f / z;
			int fog = std::min(10, (int)(z * 0.085f));

			for(int x = 0; x < 256; x++) {
				int mx = ((int)lx) & 255;
				int my = ((int)ly) & 255;
				int idx = (my << 8) + mx;
				int h = _height[idx];
				int scrY = (int)((_pz - (float)h) * invZ) + horizon + (int)((x - 128) * (_roll * 0.015f));
				scrY = std::clamp(scrY, 14, 240);

				if(scrY < _yBuf[x]) {
					uint8_t pal = _biomeMap[idx];
					// Slope lighting from neighbor
					int hN = _height[((my << 8) + ((mx - 1) & 255))];
					int slope = std::clamp((h - hN) * 2 + 9, 2, 15);
					// Shimmer water/lava
					if((_world == 0 && pal == 0) || (_world == 2 && pal == 1 && h <= 40)) {
						slope = 7 + (((mx + my + (_frame >> 2)) & 3) ? 0 : 6);
					}
					int sh = std::clamp(slope - fog, 1, 15);
					for(int py = scrY; py < _yBuf[x]; py++) {
						canvas.SetPixel(x, py, MmcxCanvas::Dither4x4(x, py, sh), pal);
					}
					_yBuf[x] = scrY;
				}
				lx += dx;
				ly += dy;
			}
			z += dz;
			dz += 0.032f;
		}

		// Project checkpoint rings
		int nearestIdx = 0;
		float nearestDist2 = 1e9f;
		for(int i = 0; i < 8; i++) {
			if(!_rings[i].active) continue;
			float dx = _rings[i].x - _px;
			float dy = _rings[i].y - _py;
			if(dx > 128.0f) dx -= 256.0f; else if(dx < -128.0f) dx += 256.0f;
			if(dy > 128.0f) dy -= 256.0f; else if(dy < -128.0f) dy += 256.0f;
			float d2 = dx * dx + dy * dy;
			if(d2 < nearestDist2) { nearestDist2 = d2; nearestIdx = i; }

			float fwd = dx * cosY + dy * sinY;
			float right = -dx * sinY + dy * cosY;
			if(fwd < 3.0f || fwd > 110.0f) continue;

			int sx = 128 + (int)((right / (fwd * fov)) * 128.0f);
			int sy = horizon + (int)(((_pz - _rings[i].z) * (140.0f / fwd))) + (int)((sx - 128) * (_roll * 0.015f));
			int rad = std::clamp((int)(220.0f / fwd), 3, 28);
			if(sx + rad < 0 || sx - rad > 255 || sy + rad < 14 || sy - rad > 239) continue;

			canvas.DrawRect(sx - rad, sy - rad, rad * 2, rad * 2, 3, 3);
			if(rad > 5) canvas.DrawRect(sx - rad + 1, sy - rad + 1, rad * 2 - 2, rad * 2 - 2, 2, 3);
		}

		// Cockpit HUD & Compass
		canvas.FillRect(0, 0, 256, 13, 0, 0);
		canvas.HLine(0, 255, 13, 2, 0);
		static const char* wNames[3] = { "ISLANDS", "CANYONS", "VOLCANO" };
		char hud[64];
		snprintf(hud, sizeof(hud), "ALT:%3u SPD:%3u RNG:%02u %s", (unsigned)_pz, (unsigned)(_speed * 200.0f), _ringCount, wNames[_world]);
		canvas.DrawText(6, 3, hud, 3, 0);

		// Bottom artificial horizon & target compass pip
		canvas.HLine(108, 120, 124, 2, 3);
		canvas.HLine(136, 148, 124, 2, 3);
		float ndx = _rings[nearestIdx].x - _px;
		float ndy = _rings[nearestIdx].y - _py;
		if(ndx > 128.0f) ndx -= 256.0f; else if(ndx < -128.0f) ndx += 256.0f;
		if(ndy > 128.0f) ndy -= 256.0f; else if(ndy < -128.0f) ndy += 256.0f;
		float angDiff = atan2f(ndy, ndx) - _yaw;
		while(angDiff > 3.14159f) angDiff -= 6.28318f;
		while(angDiff < -3.14159f) angDiff += 6.28318f;
		int pipX = std::clamp(128 + (int)(angDiff * 40.0f), 8, 248);
		canvas.FillRect(pipX - 2, 232, 5, 5, 3, 1);

		if(_paused) canvas.DrawText(108, 114, "PAUSED", 3, 3);

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = (uint8_t)std::clamp((int)_pz, 0, 255);
	}
};
