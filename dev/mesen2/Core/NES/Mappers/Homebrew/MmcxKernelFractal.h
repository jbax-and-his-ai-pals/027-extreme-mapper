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
// Kernel 6: Interactive Fractal & Demoscene Explorer ("Fractal Scope")
// Modes (Select): 0=MANDEL, 1=JULIA, 2=PLASMA, 3=TUNNEL
// Palettes:
//   Pal 0: Deep Blue / Cyan / Ice
//   Pal 1: Magenta / Crimson / Gold
//   Pal 2: Emerald / Mint / Bright Green
//   Pal 3: Violet / Orchid / White
// ============================================================================
class MmcxKernelFractal
{
private:
	static constexpr int ViewY0 = 14;
	static constexpr int ViewY1 = 210;
	static constexpr int ViewH = ViewY1 - ViewY0; // 196

	uint32_t _frame = 0;
	uint8_t _visMode = 0; // 0=MANDEL, 1=JULIA, 2=PLASMA, 3=TUNNEL
	bool _autoPilot = true;

	double _cx = -0.743643;
	double _cy = 0.131825;
	double _scale = 1.4;
	float _t = 0.0f;

	uint8_t _bars[16] = {};
	uint8_t _prevDrum = 0;
	uint8_t _drumEnergy = 0;

	uint8_t _angleLUT[ViewH * 256];
	uint8_t _distLUT[ViewH * 256];
	bool _lutBuilt = false;

	void BuildTunnelLUT()
	{
		if(_lutBuilt) return;
		for(int y = 0; y < ViewH; y++) {
			float dy = (float)(y - ViewH / 2) + 0.5f;
			for(int x = 0; x < 256; x++) {
				float dx = (float)(x - 128) + 0.5f;
				float d = sqrtf(dx * dx + dy * dy);
				float a = atan2f(dy, dx);
				int idx = y * 256 + x;
				_angleLUT[idx] = (uint8_t)((a / 6.283185f + 0.5f) * 256.0f);
				_distLUT[idx] = (uint8_t)std::clamp((int)(1800.0f / (d + 4.0f)), 0, 255);
			}
		}
		_lutBuilt = true;
	}

	static int MandelIter(double x0, double y0)
	{
		// Cardioid & period-2 bulb early reject
		double q = (x0 - 0.25) * (x0 - 0.25) + y0 * y0;
		if(q * (q + (x0 - 0.25)) <= 0.25 * y0 * y0) return 28;
		if((x0 + 1.0) * (x0 + 1.0) + y0 * y0 <= 0.0625) return 28;

		double x = 0.0, y = 0.0, xx = 0.0, yy = 0.0;
		int iter = 0;
		while(xx + yy <= 4.0 && iter < 28) {
			y = 2.0 * x * y + y0;
			x = xx - yy + x0;
			xx = x * x;
			yy = y * y;
			iter++;
		}
		return iter;
	}

	static int JuliaIter(double x, double y, double jx, double jy)
	{
		double xx = x * x, yy = y * y;
		int iter = 0;
		while(xx + yy <= 4.0 && iter < 24) {
			double ny = 2.0 * x * y + jy;
			x = xx - yy + jx;
			y = ny;
			xx = x * x;
			yy = y * y;
			iter++;
		}
		return iter;
	}

public:
	void Reset()
	{
		_frame = 0;
		_visMode = 0;
		_autoPilot = true;
		_cx = -0.743643;
		_cy = 0.131825;
		_scale = 1.4;
		_t = 0.0f;
		_prevDrum = 0;
		_drumEnergy = 0;
		memset(_bars, 2, sizeof(_bars));
		BuildTunnelLUT();
	}

	void Step(MmcxCanvas& canvas, uint8_t* mailbox)
	{
		uint8_t pad = mailbox[0x00];
		uint8_t padNew = mailbox[0x01];
		uint8_t sfx = 0;

		if(padNew & MmcxPad::Select) {
			_visMode = (uint8_t)((_visMode + 1) & 3);
			sfx |= 0x01;
		}
		if(padNew & MmcxPad::Start) {
			_autoPilot = !_autoPilot;
			sfx |= 0x02;
		}

		_frame++;
		_t += 0.045f;

		// Manual controls
		double panSpd = _scale * 0.018;
		if(pad & MmcxPad::Left)  _cx -= panSpd;
		if(pad & MmcxPad::Right) _cx += panSpd;
		if(pad & MmcxPad::Up)    _cy -= panSpd;
		if(pad & MmcxPad::Down)  _cy += panSpd;
		if(pad & MmcxPad::A)     _scale *= 0.975;
		if(pad & MmcxPad::B)     _scale *= 1.028;

		if(_autoPilot && !(pad & (MmcxPad::A | MmcxPad::B))) {
			_scale *= 0.992;
		}
		if(_scale < 0.0025) _scale = 1.4;
		if(_scale > 3.2)    _scale = 3.2;

		// Read live audio state from 6502 ($6004-$6007)
		uint8_t bassNote = mailbox[0x04];
		uint8_t leadNote = mailbox[0x05];
		uint8_t arpNote  = mailbox[0x06];
		uint8_t drum     = mailbox[0x07];
		if(drum != 0 && drum != _prevDrum) {
			_drumEnergy = 18;
		} else if(_drumEnergy > 0) {
			_drumEnergy--;
		}
		_prevDrum = drum;

		for(int i = 0; i < 16; i++) {
			int target = 3 + ((bassNote * (i + 3) + leadNote * (17 - i) + arpNote * 5) & 15);
			if(i < 4 || i > 11) target = std::min(22, target + (_drumEnergy >> 1));
			if(_bars[i] < target) _bars[i] = (uint8_t)std::min(22, _bars[i] + 3);
			else if(_bars[i] > target) _bars[i]--;
		}

		// --- Render ---
		canvas.Clear(0, 0);

		if(_visMode == 0 || _visMode == 1) {
			double jx = 0.355 + 0.18 * cos((double)_t * 0.7);
			double jy = 0.355 + 0.18 * sin((double)_t * 0.91);
			double aspect = _scale / 128.0;
			double topY = _cy - (ViewH * 0.5) * aspect;
			double leftX = _cx - 128.0 * aspect;

			for(int y = ViewY0; y < ViewY1; y++) {
				double fy = topY + (y - ViewY0) * aspect;
				for(int col = 0; col < 32; col++) {
					int x0 = col * 8;
					double cxMid = leftX + (x0 + 4) * aspect;
					int itMid = (_visMode == 0) ? MandelIter(cxMid, fy) : JuliaIter(cxMid, fy, jx, jy);
					uint8_t pal = (uint8_t)((itMid >> 2) & 3);
					canvas.SetSliverAttr(col, y, pal);

					for(int lx = 0; lx < 8; lx++) {
						int x = x0 + lx;
						double fx = leftX + x * aspect;
						int it = (_visMode == 0) ? MandelIter(fx, fy) : JuliaIter(fx, fy, jx, jy);
						int maxIt = (_visMode == 0) ? 28 : 24;
						if(it >= maxIt) {
							canvas.SetPixel(x, y, 0, pal, false);
						} else {
							int sh = 2 + ((it * 5) % 13);
							canvas.SetPixel(x, y, MmcxCanvas::Dither4x4(x, y, sh), pal, false);
						}
					}
				}
			}
		} else if(_visMode == 2) {
			// Multi-sine Plasma + interference rings
			for(int y = ViewY0; y < ViewY1; y++) {
				float fy = (float)y * 0.045f;
				for(int col = 0; col < 32; col++) {
					int x0 = col * 8;
					float fxMid = (float)(x0 + 4) * 0.045f;
					float vMid = sinf(fxMid + _t) + sinf(fy - _t * 0.8f) + sinf((fxMid + fy) * 0.7f + _t * 0.5f);
					uint8_t pal = (uint8_t)(((int)((vMid + 3.5f) * 1.4f)) & 3);
					canvas.SetSliverAttr(col, y, pal);
					for(int lx = 0; lx < 8; lx++) {
						int x = x0 + lx;
						float fx = (float)x * 0.045f;
						float v = sinf(fx + _t) + sinf(fy - _t * 0.8f) + sinf((fx + fy) * 0.7f + _t * 0.5f)
						        + sinf(sqrtf((fx - 5.5f) * (fx - 5.5f) + (fy - 4.8f) * (fy - 4.8f)) * 1.8f - _t * 1.4f);
						int sh = std::clamp((int)((v + 4.0f) * 1.9f), 1, 15);
						canvas.SetPixel(x, y, MmcxCanvas::Dither4x4(x, y, sh), pal, false);
					}
				}
			}
		} else {
			// 3D Polar Warp Tunnel
			int uOff = (int)(_t * 28.0f);
			int vOff = (int)(_t * 48.0f);
			for(int y = ViewY0; y < ViewY1; y++) {
				int row = (y - ViewY0) * 256;
				for(int col = 0; col < 32; col++) {
					int x0 = col * 8;
					int idxMid = row + x0 + 4;
					uint8_t vMid = (uint8_t)(_distLUT[idxMid] + vOff);
					uint8_t pal = (uint8_t)((vMid >> 5) & 3);
					canvas.SetSliverAttr(col, y, pal);

					for(int lx = 0; lx < 8; lx++) {
						int x = x0 + lx;
						int idx = row + x;
						uint8_t u = (uint8_t)(_angleLUT[idx] + uOff);
						uint8_t v = (uint8_t)(_distLUT[idx] + vOff);
						bool chk = (((u >> 4) ^ (v >> 4)) & 1) != 0;
						int depth = (int)_distLUT[idx];
						int sh = std::clamp((chk ? 13 : 5) - (depth >> 5), 1, 15);
						canvas.SetPixel(x, y, MmcxCanvas::Dither4x4(x, y, sh), pal, false);
					}
				}
			}
		}

		// Top HUD
		static const char* mNames[4] = { "MANDEL", "JULIA ", "PLASMA", "TUNNEL" };
		canvas.FillRect(0, 0, 256, 13, 0, 0);
		canvas.HLine(0, 255, 13, 2, 0);
		char hud[64];
		double zoom = 1.4 / _scale;
		snprintf(hud, sizeof(hud), "%s Z:%05.1fX %s", mNames[_visMode], zoom, _autoPilot ? "AUTO" : "MAN ");
		canvas.DrawText(8, 3, hud, 3, 0);

		// Bottom Live Audio Visualizer (y=210..239)
		canvas.FillRect(0, ViewY1, 256, 30, 0, 2);
		canvas.HLine(0, 255, ViewY1, 2, 2);
		for(int i = 0; i < 16; i++) {
			int bx = 8 + i * 15;
			int bh = std::clamp((int)_bars[i], 2, 22);
			uint8_t bPal = (uint8_t)(i & 3);
			canvas.FillRect(bx, 237 - bh, 11, bh, (bh > 14) ? 3 : 2, bPal);
		}
		// Oscilloscope overlay line
		int prevOy = 224;
		for(int x = 0; x < 256; x += 2) {
			float phase = (float)x * 0.08f + _t * 3.0f;
			int amp = 3 + (_drumEnergy >> 2);
			int oy = 223 + (int)(sinf(phase) * (float)amp);
			oy = std::clamp(oy, ViewY1 + 2, 238);
			canvas.Line(std::max(0, x - 2), prevOy, x, oy, 3, 0);
			prevOy = oy;
		}

		mailbox[0x02] = (uint8_t)(_frame & 0xFF);
		mailbox[0x03] = (uint8_t)((_frame >> 8) & 0xFF);
		mailbox[0x10] = sfx;
		mailbox[0x11] = _visMode;
	}
};
