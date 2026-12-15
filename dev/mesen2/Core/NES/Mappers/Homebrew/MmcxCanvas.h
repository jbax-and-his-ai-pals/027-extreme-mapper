#pragma once
#include "pch.h"

// Double-buffered 256x240 8x1-sliver PPU-coherent canvas.
// Every 8x1 pixel sliver has 2 planar CHR bytes (lo, hi) and a 2-bit palette index (0..3).
class MmcxCanvas
{
public:
	static constexpr int Width = 256;
	static constexpr int Height = 240;
	static constexpr int Cols = 32;

	struct Buffer {
		uint8_t lo[Height][Cols] = {};
		uint8_t hi[Height][Cols] = {};
		uint8_t attr[Height][Cols] = {};
	};

	Buffer _buf[2];
	uint8_t _front = 0;

	Buffer& Back() { return _buf[_front ^ 1]; }
	const Buffer& Front() const { return _buf[_front]; }

	void Swap() { _front ^= 1; }

	void Clear(uint8_t color = 0, uint8_t pal = 0)
	{
		Buffer& b = Back();
		uint8_t loByte = (color & 1) ? 0xFF : 0x00;
		uint8_t hiByte = (color & 2) ? 0xFF : 0x00;
		uint8_t atByte = pal & 0x03;
		memset(b.lo, loByte, sizeof(b.lo));
		memset(b.hi, hiByte, sizeof(b.hi));
		memset(b.attr, atByte, sizeof(b.attr));
	}

	inline void SetPixel(int x, int y, uint8_t color, uint8_t pal, bool setAttr = true)
	{
		if((unsigned)x >= Width || (unsigned)y >= Height) {
			return;
		}
		Buffer& b = Back();
		int col = x >> 3;
		uint8_t bit = (uint8_t)(0x80 >> (x & 7));
		if(color & 1) b.lo[y][col] |= bit; else b.lo[y][col] &= ~bit;
		if(color & 2) b.hi[y][col] |= bit; else b.hi[y][col] &= ~bit;
		if(setAttr && color != 0) {
			b.attr[y][col] = pal & 0x03;
		}
	}

	inline void SetSliverAttr(int col, int y, uint8_t pal)
	{
		if((unsigned)col < Cols && (unsigned)y < Height) {
			Back().attr[y][col] = pal & 0x03;
		}
	}

	void HLine(int x0, int x1, int y, uint8_t color, uint8_t pal)
	{
		if((unsigned)y >= Height) return;
		if(x0 > x1) std::swap(x0, x1);
		if(x1 < 0 || x0 >= Width) return;
		x0 = std::max(0, x0);
		x1 = std::min(Width - 1, x1);
		for(int x = x0; x <= x1; x++) {
			SetPixel(x, y, color, pal);
		}
	}

	void VLine(int x, int y0, int y1, uint8_t color, uint8_t pal)
	{
		if((unsigned)x >= Width) return;
		if(y0 > y1) std::swap(y0, y1);
		if(y1 < 0 || y0 >= Height) return;
		y0 = std::max(0, y0);
		y1 = std::min(Height - 1, y1);
		for(int y = y0; y <= y1; y++) {
			SetPixel(x, y, color, pal);
		}
	}

	void DrawRect(int x, int y, int w, int h, uint8_t color, uint8_t pal)
	{
		if(w <= 0 || h <= 0) return;
		HLine(x, x + w - 1, y, color, pal);
		HLine(x, x + w - 1, y + h - 1, color, pal);
		VLine(x, y, y + h - 1, color, pal);
		VLine(x + w - 1, y, y + h - 1, color, pal);
	}

	void FillRect(int x, int y, int w, int h, uint8_t color, uint8_t pal)
	{
		int x1 = std::min(Width - 1, x + w - 1);
		int y1 = std::min(Height - 1, y + h - 1);
		int x0 = std::max(0, x);
		int y0 = std::max(0, y);
		for(int py = y0; py <= y1; py++) {
			for(int px = x0; px <= x1; px++) {
				SetPixel(px, py, color, pal);
			}
		}
	}

	void Line(int x0, int y0, int x1, int y1, uint8_t color, uint8_t pal)
	{
		int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
		int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
		int err = dx + dy;
		for(;;) {
			SetPixel(x0, y0, color, pal);
			if(x0 == x1 && y0 == y1) break;
			int e2 = 2 * err;
			if(e2 >= dy) { err += dy; x0 += sx; }
			if(e2 <= dx) { err += dx; y0 += sy; }
		}
	}

	// 4x4 Bayer dithering: maps brightness 0..15 into 2-bit palette color 1..3 (or 0..3)
	static inline uint8_t Dither4x4(int x, int y, int shade0to15)
	{
		static constexpr uint8_t bayer[4][4] = {
			{  0,  8,  2, 10 },
			{ 12,  4, 14,  6 },
			{  3, 11,  1,  9 },
			{ 15,  7, 13,  5 }
		};
		// Map 0..15 across 2 transitions: [1..2] and [2..3]
		int scaled = std::clamp(shade0to15, 0, 15) * 2; // 0..30
		int level = scaled / 16;                         // 0 or 1 -> base color 1 or 2
		int frac = scaled % 16;                          // 0..15
		uint8_t base = (uint8_t)(1 + level);             // 1 or 2
		if(frac > bayer[y & 3][x & 3] && base < 3) {
			base++;
		}
		return base;
	}

	void DrawTriDithered(int x0, int y0, int x1, int y1, int x2, int y2, int shade0to15, uint8_t pal)
	{
		if(y0 > y1) { std::swap(x0, x1); std::swap(y0, y1); }
		if(y0 > y2) { std::swap(x0, x2); std::swap(y0, y2); }
		if(y1 > y2) { std::swap(x1, x2); std::swap(y1, y2); }
		if(y0 == y2) return;

		int totalH = y2 - y0;
		for(int y = std::max(0, y0); y <= std::min(Height - 1, y2); y++) {
			bool secondHalf = y > y1 || y1 == y0;
			int segH = secondHalf ? (y2 - y1) : (y1 - y0);
			if(segH <= 0) segH = 1;
			float alpha = (float)(y - y0) / (float)totalH;
			float beta = secondHalf ? (float)(y - y1) / (float)segH : (float)(y - y0) / (float)segH;
			int ax = x0 + (int)((x2 - x0) * alpha);
			int bx = secondHalf ? (x1 + (int)((x2 - x1) * beta)) : (x0 + (int)((x1 - x0) * beta));
			if(ax > bx) std::swap(ax, bx);
			ax = std::max(0, ax);
			bx = std::min(Width - 1, bx);
			for(int x = ax; x <= bx; x++) {
				SetPixel(x, y, Dither4x4(x, y, shade0to15), pal);
			}
		}
	}

	// Compact 4x6 uppercase + digit bitmap font for crisp HUDs
	static uint8_t FontRow(char c, int row)
	{
		if(c >= 'a' && c <= 'z') c -= 32;
		switch(c) {
			case '0': { static const uint8_t g[6]={0x6,0x9,0xB,0xD,0x9,0x6}; return g[row]; }
			case '1': { static const uint8_t g[6]={0x2,0x6,0x2,0x2,0x2,0x7}; return g[row]; }
			case '2': { static const uint8_t g[6]={0x6,0x9,0x2,0x4,0x8,0xF}; return g[row]; }
			case '3': { static const uint8_t g[6]={0xE,0x1,0x6,0x1,0x1,0xE}; return g[row]; }
			case '4': { static const uint8_t g[6]={0x2,0x6,0xA,0xF,0x2,0x2}; return g[row]; }
			case '5': { static const uint8_t g[6]={0xF,0x8,0xE,0x1,0x1,0xE}; return g[row]; }
			case '6': { static const uint8_t g[6]={0x6,0x8,0xE,0x9,0x9,0x6}; return g[row]; }
			case '7': { static const uint8_t g[6]={0xF,0x1,0x2,0x4,0x4,0x4}; return g[row]; }
			case '8': { static const uint8_t g[6]={0x6,0x9,0x6,0x9,0x9,0x6}; return g[row]; }
			case '9': { static const uint8_t g[6]={0x6,0x9,0x7,0x1,0x1,0x6}; return g[row]; }
			case 'A': { static const uint8_t g[6]={0x6,0x9,0xF,0x9,0x9,0x9}; return g[row]; }
			case 'B': { static const uint8_t g[6]={0xE,0x9,0xE,0x9,0x9,0xE}; return g[row]; }
			case 'C': { static const uint8_t g[6]={0x7,0x8,0x8,0x8,0x8,0x7}; return g[row]; }
			case 'D': { static const uint8_t g[6]={0xE,0x9,0x9,0x9,0x9,0xE}; return g[row]; }
			case 'E': { static const uint8_t g[6]={0xF,0x8,0xE,0x8,0x8,0xF}; return g[row]; }
			case 'F': { static const uint8_t g[6]={0xF,0x8,0xE,0x8,0x8,0x8}; return g[row]; }
			case 'G': { static const uint8_t g[6]={0x7,0x8,0xB,0x9,0x9,0x7}; return g[row]; }
			case 'H': { static const uint8_t g[6]={0x9,0x9,0xF,0x9,0x9,0x9}; return g[row]; }
			case 'I': { static const uint8_t g[6]={0x7,0x2,0x2,0x2,0x2,0x7}; return g[row]; }
			case 'J': { static const uint8_t g[6]={0x3,0x1,0x1,0x9,0x9,0x6}; return g[row]; }
			case 'K': { static const uint8_t g[6]={0x9,0xA,0xC,0xA,0x9,0x9}; return g[row]; }
			case 'L': { static const uint8_t g[6]={0x8,0x8,0x8,0x8,0x8,0xF}; return g[row]; }
			case 'M': { static const uint8_t g[6]={0x9,0xF,0xF,0x9,0x9,0x9}; return g[row]; }
			case 'N': { static const uint8_t g[6]={0x9,0xD,0xB,0x9,0x9,0x9}; return g[row]; }
			case 'O': { static const uint8_t g[6]={0x6,0x9,0x9,0x9,0x9,0x6}; return g[row]; }
			case 'P': { static const uint8_t g[6]={0xE,0x9,0xE,0x8,0x8,0x8}; return g[row]; }
			case 'Q': { static const uint8_t g[6]={0x6,0x9,0x9,0xB,0x6,0x1}; return g[row]; }
			case 'R': { static const uint8_t g[6]={0xE,0x9,0xE,0xA,0x9,0x9}; return g[row]; }
			case 'S': { static const uint8_t g[6]={0x7,0x8,0x6,0x1,0x1,0xE}; return g[row]; }
			case 'T': { static const uint8_t g[6]={0xF,0x4,0x4,0x4,0x4,0x4}; return g[row]; }
			case 'U': { static const uint8_t g[6]={0x9,0x9,0x9,0x9,0x9,0x6}; return g[row]; }
			case 'V': { static const uint8_t g[6]={0x9,0x9,0x9,0x9,0x6,0x6}; return g[row]; }
			case 'W': { static const uint8_t g[6]={0x9,0x9,0x9,0xF,0xF,0x9}; return g[row]; }
			case 'X': { static const uint8_t g[6]={0x9,0x9,0x6,0x6,0x9,0x9}; return g[row]; }
			case 'Y': { static const uint8_t g[6]={0x9,0x9,0x6,0x2,0x2,0x2}; return g[row]; }
			case 'Z': { static const uint8_t g[6]={0xF,0x1,0x2,0x4,0x8,0xF}; return g[row]; }
			case ':': { static const uint8_t g[6]={0x0,0x4,0x0,0x0,0x4,0x0}; return g[row]; }
			case '-': { static const uint8_t g[6]={0x0,0x0,0xE,0x0,0x0,0x0}; return g[row]; }
			case '+': { static const uint8_t g[6]={0x0,0x4,0xE,0x4,0x0,0x0}; return g[row]; }
			case '/': { static const uint8_t g[6]={0x1,0x2,0x2,0x4,0x4,0x8}; return g[row]; }
			case '.': { static const uint8_t g[6]={0x0,0x0,0x0,0x0,0x0,0x4}; return g[row]; }
			case '!': { static const uint8_t g[6]={0x4,0x4,0x4,0x4,0x0,0x4}; return g[row]; }
			case '#': { static const uint8_t g[6]={0xA,0xF,0xA,0xA,0xF,0xA}; return g[row]; }
			case '>': { static const uint8_t g[6]={0x8,0x4,0x2,0x4,0x8,0x0}; return g[row]; }
			case '<': { static const uint8_t g[6]={0x2,0x4,0x8,0x4,0x2,0x0}; return g[row]; }
			case '%': { static const uint8_t g[6]={0x9,0x2,0x2,0x4,0x4,0x9}; return g[row]; }
			case '=': { static const uint8_t g[6]={0x0,0xF,0x0,0xF,0x0,0x0}; return g[row]; }
			case '(': { static const uint8_t g[6]={0x2,0x4,0x4,0x4,0x4,0x2}; return g[row]; }
			case ')': { static const uint8_t g[6]={0x4,0x2,0x2,0x2,0x2,0x4}; return g[row]; }
			case '*': { static const uint8_t g[6]={0x0,0xA,0x4,0xA,0x0,0x0}; return g[row]; }
			default:  return 0;
		}
	}

	void DrawText(int x, int y, const char* txt, uint8_t color, uint8_t pal)
	{
		for(int i = 0; txt[i]; i++) {
			char c = txt[i];
			if(c != ' ') {
				for(int r = 0; r < 6; r++) {
					uint8_t bits = FontRow(c, r);
					for(int col = 0; col < 4; col++) {
						if(bits & (8 >> col)) {
							SetPixel(x + i * 5 + col, y + r, color, pal);
						}
					}
				}
			}
		}
	}
};
