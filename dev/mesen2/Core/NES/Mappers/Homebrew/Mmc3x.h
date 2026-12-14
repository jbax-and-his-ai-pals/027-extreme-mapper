#pragma once
#include "pch.h"
#include "NES/Mappers/Nintendo/MMC3.h"
#include "NES/NesConsole.h"
#include "NES/NesCpu.h"
#include "NES/NesMemoryManager.h"
#include "NES/BaseNesPpu.h"
#include "NES/NesTypes.h"
#include "Utilities/Serializer.h"

//Mmc3x: hypothetical cartridge sprite compositor (MMC3x).
//Implements spec v0.2 (docs/spec-v0.2.md) on an MMC3 core:
//PRG/CHR banking, WRAM, A12 scanline IRQ, CPU/PPU bus snooping, line rescue & whole-sprite
//compositing, palette policy, no-draw window, extended OAM, cart NT RAM + copy engine,
//16x16/16/8 math unit, 1 KB CHR banking, and scanline IRQ.
//
//Connector rule (spec section 1): this class may only use signals a real 72-pin cartridge sees.
//It calls into the PPU object only to forward ReadRam/WriteRam/PeekRam from its CPU-bus snoop
//handlers. tools/check-connector.py enforces this at build time.
class Mmc3x : public MMC3
{
private:
	static constexpr int LineCap = 32;      //N_LINE: composite entries kept per line
	static constexpr uint8_t IdValue = 0x4D;

	//CTRL bits ($5000 write)
	static constexpr uint8_t CtrlMaster = 0x01;
	static constexpr uint8_t CtrlRescue = 0x02;
	static constexpr uint8_t CtrlExtOam = 0x04;
	static constexpr uint8_t CtrlPalOverride = 0x08;
	static constexpr uint8_t CtrlWholeSprite = 0x10;

	//STATUS bits ($5001 read)
	static constexpr uint8_t StatusVblank = 0x80;
	static constexpr uint8_t StatusInFrame = 0x40;
	static constexpr uint8_t StatusLineCap = 0x20;
	static constexpr uint8_t StatusOamUntrusted = 0x10;
	static constexpr uint8_t StatusIrq = 0x01;

	//Line buffer entry layout: bits 0-1 color (0 = empty), 2-3 sprite palette, 4 behind-BG, 8-12 owner (index in C(L))
	static constexpr uint16_t BufColorMask = 0x03;
	static constexpr uint16_t BufBehind = 0x10;

	//--- Snooped CPU-bus state (writes/reads to $2000-$3FFF, decoded by addr & 7) ---
	bool _w = false;              //PPU write toggle, tracked from $2005/$2006 writes and $2002 reads
	uint8_t _fineX = 0;           //from the first $2005 write
	uint8_t _oamAddr = 0;         //$2003, incremented by $2004 writes, zeroed at n = 33
	uint8_t _oam[256] = {};       //OAM shadow, built from $2004 writes (OAM DMA arrives as $2004 writes)
	bool _largeSprites = false;   //$2000 bit 5
	bool _spriteTable = false;    //$2000 bit 3
	bool _bgTable = false;        //$2000 bit 4 (recorded per spec; merging uses the address the PPU asks for)
	uint8_t _mask = 0;            //$2001 (bits 1-4 used)

	//--- PPU-bus tracking (spec 3.1, Rainbow's convention) ---
	bool _inFrame = false;
	int16_t _line = 0;
	uint8_t _n = 0;               //nametable fetch counter within the line
	uint8_t _ppuIdleCounter = 0;  //CPU cycles left before "no PPU read for 3 M2 cycles" drops in-frame
	uint8_t _ntReadCounter = 0;
	uint16_t _lastPpuReadAddr = 0;
	bool _nmiSinceDrop = false;   //an NMI vector fetch happened since in-frame last dropped
	bool _lineKnown = false;      //false when rendering came back on mid-frame (line number unknown)
	bool _oamUntrustedFrame = false; //$2004 written while in-frame; compositing off until the next V-blank

	//--- Line buffer (one buffer is enough: buffer L is last used at n = 32 of line L, and
	//    buffer L+1 is built at n = 33 of line L) ---
	uint16_t _buf[256] = {};
	int16_t _bufLine = -1;        //screen line the buffer holds, -1 = none

	//--- Registers ---
	uint8_t _ctrl = 0;
	uint8_t _status = 0;          //sticky bits 7, 5, 4 (bit 6 is live)
	uint8_t _winTop = 0;
	uint8_t _winBottom = 239;
	uint8_t _palMap[4] = {};
	uint8_t _palRemap[4] = { 0x39, 0x39, 0x39, 0x39 };
	uint8_t _extOam[256] = {};

	//--- Whole-sprite mode [Opt] (spec section 7) ---
	uint8_t _shadowPage = 0x02;
	uint8_t _shadowOam[256] = {};
	uint8_t _oamOut[256] = {};
	uint8_t _demotedOam[256] = {};
	bool _demoted[64] = {};

	//--- Scanline IRQ [Opt] (spec section 8) ---
	uint8_t _irqLine = 0;
	uint8_t _irqCtrl = 0;

	//--- Cart nametable RAM & Copy engine [Res] ($5010-$5017) ---
	uint8_t _ntCtrl = 0;
	uint8_t _cartNt[4096] = {};
	uint16_t _copySrc = 0;
	uint16_t _copyDst = 0;
	uint16_t _copyLen = 0;
	bool _copyPending = false;
	bool _copyDone = false;

	//--- Math unit [Res] ($5020-$502A) ---
	uint16_t _mathA = 0;
	uint16_t _mathB = 0;

	//--- 1 KB CHR banking [Res] ($5030-$5038) ---
	uint8_t _chrCtrl = 0;
	uint8_t _chrBanks[8] = {};
	uint8_t _chrBanksPending[8] = {};
	bool _chrPending = false;

	//--- Tier 2A: Hardware particle & camera-synced parallax engine ($500F, $5300-$53FF) ---
	uint8_t _extCtrl = 0;         //bit 0: autoStep, bit 1: autoParallax, bit 2: autoFlutter
	uint8_t _extPhys[256] = {};   //64 x 4 bytes: vx (1/16 px), vy (1/16 px), flags, sub (lo=X, hi=Y)
	uint8_t _ntSelect = 0;        //snooped $2000 bits 0-1
	uint8_t _scrollX = 0;         //snooped $2005 first write
	uint8_t _scrollY = 0;         //snooped $2005 second write
	int16_t _prevCamX = 0;
	int16_t _prevCamY = 0;
	bool _camValid = false;
	uint16_t _lfsr = 0xACE1;

	//--- Tier 2B: Cart-side metasprite expander ($5040-$5046) ---
	uint8_t _metaCursor = 0;
	uint16_t _metaSrc = 0;
	uint8_t _metaX = 0;
	uint8_t _metaY = 0;
	uint8_t _metaAttr = 0;

	//--- Debug counters (current frame, and latched "last frame" at each NMI vector fetch) ---
	uint16_t _dbgRows = 0;
	uint8_t _dbgMaxDrop = 0;
	uint8_t _dbgCapLines = 0;
	uint8_t _dropCount[240] = {};
	uint16_t _dbgRowsLast = 0;
	uint8_t _dbgMaxDropLast = 0;
	uint8_t _dbgCapLinesLast = 0;
	uint8_t _dropCountLast[240] = {};

	bool IsSuppressed() { return !_lineKnown || _oamUntrustedFrame; }

	//Compositing is on for screen line L right now (spec 4.3 / 4.4)
	bool IsCompositingActive(int line)
	{
		return (_ctrl & CtrlMaster) && !IsSuppressed() && (_mask & 0x10) && line >= _winTop && line <= _winBottom;
	}

	bool IsBgFetch() { return (_n >= 1 && _n <= 32) || _n == 41 || _n == 42; }
	int FetchLine() { return _n >= 41 ? _line + 1 : _line; }
	int FetchColumn() { return (_n + 1) % 42; }

	void BuildWholeSpriteOam()
	{
		if(!(_ctrl & CtrlWholeSprite)) {
			return;
		}
		memcpy(_oamOut, _shadowOam, sizeof(_oamOut));
		memset(_demoted, 0, sizeof(_demoted));

		uint8_t lineCount[240] = {};
		int height = _largeSprites ? 16 : 8;

		//Entry 0 stays in hardware OAM to protect sprite-0 hit
		for(int i = 0; i < 64; i++) {
			uint8_t y = _oamOut[i << 2];
			if(y >= 0xEF) {
				continue;
			}
			int top = y + 1;
			int bot = std::min(240, top + height);
			bool fits = (i == 0);
			if(!fits) {
				fits = true;
				for(int l = top; l < bot; l++) {
					if(lineCount[l] >= 8) {
						fits = false;
						break;
					}
				}
			}
			if(fits) {
				for(int l = top; l < bot; l++) {
					if(lineCount[l] < 255) {
						lineCount[l]++;
					}
				}
			} else {
				_demoted[i] = true;
				memcpy(&_demotedOam[i << 2], &_oamOut[i << 2], 4);
				_oamOut[i << 2] = 0xFF;
			}
		}
	}

	void ApplyCartNtMapping()
	{
		if(!(_ntCtrl & 0x01)) {
			return;
		}
		if(_ntCtrl & 0x02) {
			for(int i = 0; i < 4; i++) {
				SetPpuMemoryMapping(0x2000 + i * 0x400, 0x2000 + i * 0x400 + 0x3FF, &_cartNt[i * 0x400], 0, 0x400, MemoryAccessType::ReadWrite);
			}
		} else {
			uint8_t map[4] = { 0, 1, 0, 1 };
			switch(GetMirroringType()) {
				case MirroringType::Horizontal: map[0] = 0; map[1] = 0; map[2] = 1; map[3] = 1; break;
				case MirroringType::Vertical: map[0] = 0; map[1] = 1; map[2] = 0; map[3] = 1; break;
				case MirroringType::ScreenAOnly: map[0] = 0; map[1] = 0; map[2] = 0; map[3] = 0; break;
				case MirroringType::ScreenBOnly: map[0] = 1; map[1] = 1; map[2] = 1; map[3] = 1; break;
				default: break;
			}
			for(int i = 0; i < 4; i++) {
				SetPpuMemoryMapping(0x2000 + i * 0x400, 0x2000 + i * 0x400 + 0x3FF, &_cartNt[map[i] * 0x400], 0, 0x400, MemoryAccessType::ReadWrite);
			}
		}
	}

	void ApplyChr1kMapping()
	{
		if(!(_chrCtrl & 0x01)) {
			return;
		}
		uint32_t chrSize = _chrRomSize > 0 ? _chrRomSize : _chrRamSize;
		if(chrSize < 0x400) {
			return;
		}
		for(int i = 0; i < 8; i++) {
			uint32_t offset = ((uint32_t)_chrBanks[i] * 0x400) % chrSize;
			SetPpuMemoryMapping(i * 0x400, i * 0x400 + 0x3FF, ChrMemoryType::Default, offset, -1);
		}
	}

	void ExecuteCopy()
	{
		uint16_t len = _copyLen;
		if(len > 4096) {
			len = 4096;
		}
		for(uint16_t i = 0; i < len; i++) {
			uint16_t src = (uint16_t)(_copySrc + i);
			uint8_t val = src >= 0x6000 ? DebugReadRam(src) : 0;
			uint16_t dst = (uint16_t)(_copyDst + i);
			if(dst < 0x2000) {
				if(_chrRamSize > 0) {
					InternalWriteVram(dst, val);
				}
			} else if(dst < 0x3000) {
				_cartNt[dst & 0x0FFF] = val;
			}
		}
		_copyPending = false;
		_copyDone = true;
	}

	void StepExtParticles()
	{
		int camX = ((_ntSelect & 0x01) << 8) | _scrollX;
		int camY = ((_ntSelect & 0x02) ? 240 : 0) + _scrollY;
		int dCamX = 0;
		int dCamY = 0;
		if(_camValid && (_extCtrl & 0x02)) {
			dCamX = camX - _prevCamX;
			if(dCamX > 256) dCamX -= 512;
			else if(dCamX < -256) dCamX += 512;
			if(dCamX > 32 || dCamX < -32) dCamX = 0;

			dCamY = camY - _prevCamY;
			if(dCamY > 240) dCamY -= 480;
			else if(dCamY < -240) dCamY += 480;
			if(dCamY > 32 || dCamY < -32) dCamY = 0;
		}
		_prevCamX = (int16_t)camX;
		_prevCamY = (int16_t)camY;
		_camValid = true;

		if(!(_extCtrl & 0x01)) {
			return;
		}

		//Advance 16-bit Galois LFSR once per frame
		uint16_t lsb = _lfsr & 1;
		_lfsr >>= 1;
		if(lsb) {
			_lfsr ^= 0xB400;
		}

		for(int i = 0; i < 64; i++) {
			int base = i << 2;
			uint8_t flags = _extPhys[base + 2];
			if(!(flags & 0x01)) {
				continue;
			}

			int8_t vx = (int8_t)_extPhys[base + 0];
			int8_t vy = (int8_t)_extPhys[base + 1];
			uint8_t sub = _extPhys[base + 3];
			int subX = (sub & 0x0F) + vx;
			int subY = (sub >> 4) + vy;

			if((_extCtrl & 0x02) && (dCamX != 0 || dCamY != 0)) {
				int shift = ((flags >> 4) & 0x03);
				static constexpr int ShiftMap[4] = { 1, 2, 3, 0 };
				int s = ShiftMap[shift];
				if(flags & 0x02) {
					subX -= (dCamX << (4 - s));
				}
				if(flags & 0x04) {
					subY -= (dCamY << (4 - s));
				}
			}

			int dx = subX >> 4;
			int dy = subY >> 4;
			subX &= 0x0F;
			subY &= 0x0F;

			if((_extCtrl & 0x04) && (flags & 0x08)) {
				if(((_lfsr + i * 17) & 0x07) == 0) {
					dx += (((_lfsr >> (i & 7)) & 1) ? 1 : -1);
				}
			}

			int x = (int)_extOam[base + 3] + dx;
			int y = (int)_extOam[base + 0] + dy;

			if(flags & 0x40) {
				if(y >= 239) {
					y -= 239;
					x = (int)((_lfsr ^ (i * 53)) & 0xFF);
				} else if(y < 0) {
					y += 239;
					x = (int)((_lfsr ^ (i * 53)) & 0xFF);
				}
			}

			_extOam[base + 0] = (uint8_t)(y & 0xFF);
			_extOam[base + 3] = (uint8_t)(x & 0xFF);
			_extPhys[base + 3] = (uint8_t)((subY << 4) | subX);
		}
	}

	void ExpandMetasprite(uint8_t cmd)
	{
		if(cmd & 0x40) {
			_metaCursor = 0;
		}
		uint16_t src = _metaSrc;
		int count = cmd & 0x1F;
		if(count == 0) {
			count = src >= 0x6000 ? DebugReadRam(src++) : 0;
		}
		uint8_t* dst = (cmd & 0x20) ? _oamOut : _extOam;
		int height = _largeSprites ? 16 : 8;
		bool hflip = (_metaAttr & 0x40) != 0;
		bool vflip = (_metaAttr & 0x80) != 0;

		int cursor = _metaCursor;
		for(int i = 0; i < count; i++) {
			if(cursor >= 256) {
				break;
			}
			int8_t dy = src >= 0x6000 ? (int8_t)DebugReadRam(src++) : 0;
			int8_t dx = src >= 0x6000 ? (int8_t)DebugReadRam(src++) : 0;
			uint8_t tile = src >= 0x6000 ? DebugReadRam(src++) : 0;
			uint8_t tattr = src >= 0x6000 ? DebugReadRam(src++) : 0;

			int px = (int)_metaX + (hflip ? (-dx - 8) : dx);
			int py = (int)_metaY + (vflip ? (-dy - height) : dy);
			if(px < 0 || px > 255 || py < 0 || py >= 239) {
				continue;
			}

			uint8_t outAttr = (tattr ^ (_metaAttr & 0xC0)) | (_metaAttr & 0x20);
			if(_metaAttr & 0x04) {
				outAttr = (outAttr & ~0x03) | (_metaAttr & 0x03);
			}

			dst[cursor + 0] = (uint8_t)py;
			dst[cursor + 1] = tile;
			dst[cursor + 2] = outAttr;
			dst[cursor + 3] = (uint8_t)px;
			cursor += 4;
		}

		if(cmd & 0x80) {
			for(int c = cursor; c < 256; c += 4) {
				dst[c] = 0xFF;
			}
		}
		_metaCursor = (uint8_t)(cursor >= 256 ? 252 : cursor);
	}

	void FlushDeferredVblank()
	{
		if(_copyPending) {
			ExecuteCopy();
		}
		if(_chrPending) {
			memcpy(_chrBanks, _chrBanksPending, sizeof(_chrBanks));
			_chrPending = false;
			ApplyChr1kMapping();
		}
	}

	//--- CPU-bus snoop (spec section 3) ---
	void SnoopWrite(uint16_t addr, uint8_t value)
	{
		if(addr == 0x4014) {
			//Snapshot shadow OAM before DMA reads $5200-$52FF (or $0200-$02FF)
			BuildWholeSpriteOam();
			//OAM DMA starts; its 256 bytes arrive through the $2004 hook below
			return;
		}

		switch(addr & 0x07) {
			case 0:
				_ntSelect = value & 0x03;
				_spriteTable = (value & 0x08) != 0;
				_bgTable = (value & 0x10) != 0;
				_largeSprites = (value & 0x20) != 0;
				break;

			case 1: _mask = value; break;
			case 3: _oamAddr = value; break;

			case 4:
				_oam[_oamAddr] = value;
				_oamAddr++;
				if(_inFrame) {
					//The PPU's handling of $2004 writes during rendering can't be followed by the shadow
					_status |= StatusOamUntrusted;
					_oamUntrustedFrame = true;
				}
				break;

			case 5:
				if(!_w) {
					_scrollX = value;
					_fineX = value & 0x07;
				} else {
					_scrollY = value;
				}
				_w = !_w;
				break;

			case 6: _w = !_w; break;
		}
	}

	//--- V-blank start, seen as the NMI vector fetch on the CPU bus ---
	void OnNmiVectorFetch()
	{
		_status |= StatusVblank;
		_nmiSinceDrop = true;
		_oamUntrustedFrame = false;
		FlushDeferredVblank();
		StepExtParticles();

		_dbgRowsLast = _dbgRows;
		_dbgMaxDropLast = _dbgMaxDrop;
		_dbgCapLinesLast = _dbgCapLines;
		memcpy(_dropCountLast, _dropCount, sizeof(_dropCount));
		_dbgRows = 0;
		_dbgMaxDrop = 0;
		_dbgCapLines = 0;
		memset(_dropCount, 0, sizeof(_dropCount));
	}

	//--- Line start: three identical consecutive nametable reads (dots 337, 339 and 1) ---
	void DetectLineStart(uint16_t addr)
	{
		if(addr >= 0x2000 && addr <= 0x2FFF && addr == _lastPpuReadAddr) {
			_ntReadCounter++;
			if(_ntReadCounter >= 2) {
				if(!_inFrame) {
					_inFrame = true;
					_line = 0;
					//Without an NMI vector fetch since in-frame dropped, rendering came back on mid-frame
					_lineKnown = _nmiSinceDrop;
					_bufLine = -1;
				} else {
					_line++;
				}
				_n = 0;
				_ntReadCounter = 0;
				if(_lineKnown && _line == _irqLine && (_irqCtrl & 0x80)) {
					_status |= StatusIrq;
					_console->GetCpu()->SetIrqSource(IRQSource::External);
				}
			}
		} else {
			_ntReadCounter = 0;
		}
	}

	void DropOutOfFrame()
	{
		_inFrame = false;
		_nmiSinceDrop = false;
		_n = 0;
		_ntReadCounter = 0;
		_bufLine = -1;
	}

	//--- Building line L's buffer, at n = 33 of line L - 1 (spec 4.1, 4.2) ---
	void BuildLine(int line)
	{
		_bufLine = -1;
		if(!_lineKnown || line < 1 || line > 239) {
			return;
		}

		int height = _largeSprites ? 16 : 8;

		//C(L): D(L) in OAM order, then visible extended OAM entries. Values 0-63 = OAM, 64-127 = extended OAM.
		uint8_t list[128];
		int count = 0;
		int visible = 0;
		int drops = 0;
		bool rescue = (_ctrl & CtrlRescue) != 0;
		for(int i = 0; i < 64; i++) {
			int row = line - 1 - _oam[i << 2];
			if(row >= 0 && row < height) {
				if(visible >= 8) {
					drops++;
					if(rescue) {
						list[count++] = (uint8_t)i;
					}
				}
				visible++;
			}
		}

		if(!_oamUntrustedFrame) {
			_dropCount[line] = (uint8_t)drops;
			if(drops > _dbgMaxDrop) {
				_dbgMaxDrop = (uint8_t)drops;
			}
		}

		if(!(_ctrl & CtrlMaster) || IsSuppressed() || line < _winTop || line > _winBottom) {
			return;
		}

		if(_ctrl & CtrlWholeSprite) {
			for(int i = 0; i < 64; i++) {
				if(_demoted[i]) {
					int row = line - 1 - _demotedOam[i << 2];
					if(row >= 0 && row < height) {
						list[count++] = (uint8_t)(128 + i);
					}
				}
			}
		}

		if(_ctrl & CtrlExtOam) {
			for(int i = 0; i < 64; i++) {
				int row = line - 1 - _extOam[i << 2];
				if(row >= 0 && row < height) {
					list[count++] = (uint8_t)(64 + i);
				}
			}
		}

		if(count > LineCap) {
			count = LineCap;
			_status |= StatusLineCap;
			_dbgCapLines++;
		}

		if(count == 0) {
			return;
		}

		memset(_buf, 0, sizeof(_buf));
		for(int owner = 0; owner < count; owner++) {
			uint8_t entry = list[owner];
			uint8_t* spr = entry < 64 ? &_oam[entry << 2] : (entry < 128 ? &_extOam[(entry - 64) << 2] : &_demotedOam[(entry - 128) << 2]);
			uint8_t tile = spr[1];
			uint8_t attr = spr[2];
			uint8_t sprX = spr[3];

			int row = line - 1 - spr[0];
			if(attr & 0x80) {
				row = height - 1 - row;
			}

			//Pattern addressing identical to the PPU's (spec 4.2)
			uint16_t tileAddr;
			if(_largeSprites) {
				tileAddr = ((tile & 0x01) ? 0x1000 : 0x0000) | ((tile & 0xFE) << 4) | (row >= 8 ? 0x10 : 0) | (row & 0x07);
			} else {
				tileAddr = (_spriteTable ? 0x1000 : 0x0000) | (tile << 4) | row;
			}

			//Cart's private CHR copy (CHR-ROM, or CHR-RAM kept current by watching PPU /WR), with the
			//CHR banking in effect at this moment
			uint8_t lo = InternalReadVram(tileAddr);
			uint8_t hi = InternalReadVram(tileAddr + 8);
			if((lo | hi) == 0) {
				continue;
			}

			uint16_t info = ((attr & 0x03) << 2) | ((attr & 0x20) ? BufBehind : 0) | (owner << 8);
			bool hflip = (attr & 0x40) != 0;
			for(int p = 0; p < 8; p++) {
				int x = sprX + p;
				if(x > 255) {
					break;
				}
				int bit = hflip ? p : 7 - p;
				uint8_t color = ((lo >> bit) & 0x01) | (((hi >> bit) & 0x01) << 1);
				if(color && !(_buf[x] & BufColorMask)) {
					_buf[x] = info | color;
				}
			}
		}

		_dbgRows += (uint16_t)count;
		_bufLine = (int16_t)line;
	}

	//Sprite left-8 mask: $2001 bit 2 (spec 4.3 step 3)
	bool IsColumnDrawable(int x) { return x >= 0 && x < 256 && (x >= 8 || (_mask & 0x04)); }

	//--- Attribute override (spec section 5) ---
	uint8_t ReadAttribute(uint16_t addr)
	{
		uint8_t value = InternalReadVram(addr);
		int line = FetchLine();
		if(!(_ctrl & CtrlPalOverride) || _bufLine != line || !IsCompositingActive(line)) {
			return value;
		}

		int x0 = FetchColumn() * 8 - _fineX;
		int bestOwner = 0x100;
		uint8_t target = 0;
		for(int p = 0; p < 8; p++) {
			int x = x0 + p;
			if(!IsColumnDrawable(x)) {
				continue;
			}
			uint16_t e = _buf[x];
			if(e & BufColorMask) {
				uint8_t map = _palMap[(e >> 2) & 0x03];
				int owner = e >> 8;
				if((map & 0x80) && owner < bestOwner) {
					bestOwner = owner;
					target = map & 0x03;
				}
			}
		}

		return bestOwner < 0x100 ? (uint8_t)(target * 0x55) : value;
	}

	//--- Merging into background pattern fetches (spec 4.3) ---
	uint8_t ReadBgPattern(uint16_t addr)
	{
		int line = FetchLine();
		if(_bufLine != line || !IsCompositingActive(line)) {
			return InternalReadVram(addr);
		}

		int x0 = FetchColumn() * 8 - _fineX;
		bool any = false;
		for(int p = 0; p < 8; p++) {
			int x = x0 + p;
			if(IsColumnDrawable(x) && (_buf[x] & BufColorMask)) {
				any = true;
				break;
			}
		}
		if(!any) {
			return InternalReadVram(addr);
		}

		//Both planes of this slice, from the cart's CHR copy (bit 3 of a BG pattern address is the plane bit)
		uint16_t base = addr & ~0x08;
		uint8_t lo = InternalReadVram(base);
		uint8_t hi = InternalReadVram(base | 0x08);
		uint8_t outLo = 0;
		uint8_t outHi = 0;
		for(int p = 0; p < 8; p++) {
			int bit = 7 - p;
			uint8_t color = ((lo >> bit) & 0x01) | (((hi >> bit) & 0x01) << 1);
			int x = x0 + p;
			if(IsColumnDrawable(x)) {
				uint16_t e = _buf[x];
				uint8_t sprColor = e & BufColorMask;
				if(sprColor && (!(e & BufBehind) || color == 0)) {
					uint8_t pal = (e >> 2) & 0x03;
					color = (_palRemap[pal] >> ((sprColor - 1) * 2)) & 0x03;
				}
			}
			outLo |= (color & 0x01) << bit;
			outHi |= ((color >> 1) & 0x01) << bit;
		}

		return (addr & 0x08) ? outHi : outLo;
	}

	uint8_t ReadMapperRegister(uint16_t addr, bool sideEffects)
	{
		if(addr >= 0x5100 && addr <= 0x51FF) {
			return _extOam[addr & 0xFF];
		}
		if(addr >= 0x5200 && addr <= 0x52FF) {
			return _oamOut[addr & 0xFF];
		}
		if(addr >= 0x5300 && addr <= 0x53FF) {
			return _extPhys[addr & 0xFF];
		}

		switch(addr) {
			case 0x5000: return IdValue;
			case 0x500F: return _extCtrl;
			case 0x5040: return _metaCursor;

			case 0x5001: {
				uint8_t value = _status | (_inFrame ? StatusInFrame : 0);
				if(sideEffects) {
					_status &= ~(StatusVblank | StatusLineCap | StatusOamUntrusted | StatusIrq);
					_console->GetCpu()->ClearIrqSource(IRQSource::External);
				}
				return value;
			}

			case 0x5017: return (_copyPending ? 0x01 : 0x00) | (_copyDone ? 0x80 : 0x00);

			case 0x5024: case 0x5025: case 0x5026: case 0x5027: {
				uint32_t prod = (uint32_t)_mathA * (uint32_t)_mathB;
				return (uint8_t)(prod >> ((addr - 0x5024) * 8));
			}
			case 0x5028: {
				uint8_t d = (uint8_t)(_mathB & 0xFF);
				uint16_t q = d ? (_mathA / d) : 0xFFFF;
				return (uint8_t)(q & 0xFF);
			}
			case 0x5029: {
				uint8_t d = (uint8_t)(_mathB & 0xFF);
				uint16_t q = d ? (_mathA / d) : 0xFFFF;
				return (uint8_t)(q >> 8);
			}
			case 0x502A: {
				uint8_t d = (uint8_t)(_mathB & 0xFF);
				return d ? (uint8_t)(_mathA % d) : 0xFF;
			}

			case 0x50F0: return (uint8_t)_dbgRowsLast;
			case 0x50F1: return (uint8_t)(_dbgRowsLast >> 8);
			case 0x50F2: return _dbgMaxDropLast;
			case 0x50F3: return _dbgCapLinesLast;
		}

		return sideEffects ? _console->GetMemoryManager()->GetOpenBus() : (uint8_t)(addr >> 8);
	}

	void WriteMapperRegister(uint16_t addr, uint8_t value)
	{
		if(addr >= 0x5100 && addr <= 0x51FF) {
			_extOam[addr & 0xFF] = value;
			return;
		}
		if(addr >= 0x5200 && addr <= 0x52FF) {
			return;
		}
		if(addr >= 0x5300 && addr <= 0x53FF) {
			_extPhys[addr & 0xFF] = value;
			return;
		}

		switch(addr) {
			case 0x5000: _ctrl = value & 0x1F; break;
			case 0x500F: _extCtrl = value & 0x07; break;
			case 0x5040: _metaCursor = value & 0xFC; break;
			case 0x5041: _metaSrc = (_metaSrc & 0xFF00) | value; break;
			case 0x5042: _metaSrc = (_metaSrc & 0x00FF) | ((uint16_t)value << 8); break;
			case 0x5043: _metaX = value; break;
			case 0x5044: _metaY = value; break;
			case 0x5045: _metaAttr = value; break;
			case 0x5046: ExpandMetasprite(value); break;
			case 0x5002: _winTop = value; break;
			case 0x5003: _winBottom = value; break;
			case 0x5004: case 0x5005: case 0x5006: case 0x5007: _palMap[addr & 0x03] = value & 0x83; break;
			case 0x5008: case 0x5009: case 0x500A: case 0x500B: _palRemap[addr & 0x03] = value & 0x3F; break;
			case 0x500C: _shadowPage = value; break;
			case 0x500D: _irqLine = value; break;
			case 0x500E:
				_irqCtrl = value & 0x80;
				if(!(_irqCtrl & 0x80)) {
					_status &= ~StatusIrq;
					_console->GetCpu()->ClearIrqSource(IRQSource::External);
				}
				break;

			case 0x5010:
				_ntCtrl = value & 0x03;
				UpdateState();
				break;
			case 0x5011: _copySrc = (_copySrc & 0xFF00) | value; break;
			case 0x5012: _copySrc = (_copySrc & 0x00FF) | ((uint16_t)value << 8); break;
			case 0x5013: _copyDst = (_copyDst & 0xFF00) | value; break;
			case 0x5014: _copyDst = (_copyDst & 0x00FF) | ((uint16_t)value << 8); break;
			case 0x5015: _copyLen = (_copyLen & 0xFF00) | value; break;
			case 0x5016: _copyLen = (_copyLen & 0x00FF) | ((uint16_t)value << 8); break;
			case 0x5017:
				_copyDone = false;
				if(value & 0x01) {
					ExecuteCopy();
				} else if(value & 0x02) {
					_copyPending = true;
				} else {
					_copyPending = false;
				}
				break;

			case 0x5020: _mathA = (_mathA & 0xFF00) | value; break;
			case 0x5021: _mathA = (_mathA & 0x00FF) | ((uint16_t)value << 8); break;
			case 0x5022: _mathB = (_mathB & 0xFF00) | value; break;
			case 0x5023: _mathB = (_mathB & 0x00FF) | ((uint16_t)value << 8); break;

			case 0x5030:
				if(!(_chrCtrl & 0x02) && (value & 0x02) && !_chrPending) {
					memcpy(_chrBanksPending, _chrBanks, sizeof(_chrBanks));
				}
				_chrCtrl = value & 0x03;
				if(!(_chrCtrl & 0x02) && _chrPending) {
					memcpy(_chrBanks, _chrBanksPending, sizeof(_chrBanks));
					_chrPending = false;
				}
				UpdateState();
				break;
			case 0x5031: case 0x5032: case 0x5033: case 0x5034:
			case 0x5035: case 0x5036: case 0x5037: case 0x5038: {
				int slot = addr - 0x5031;
				if(_chrCtrl & 0x02) {
					if(!_chrPending) {
						memcpy(_chrBanksPending, _chrBanks, sizeof(_chrBanks));
					}
					_chrBanksPending[slot] = value;
					_chrPending = true;
				} else {
					_chrBanks[slot] = value;
					_chrBanksPending[slot] = value;
					ApplyChr1kMapping();
				}
				break;
			}
		}
	}

protected:
	bool AllowRegisterRead() override { return true; }
	bool EnableCpuClockHook() override { return true; }
	bool EnableCustomVramRead() override { return true; }

	void InitMapper() override
	{
		MMC3::InitMapper();

		//MMC3 registers $8000-$FFFF for write; reads must keep going to PRG-ROM
		RemoveRegisterRange(0x8000, 0xFFFF, MemoryOperation::Read);
		//NMI vector fetch (low byte), the V-blank signal on the CPU bus
		AddRegisterRange(0xFFFA, 0xFFFA, MemoryOperation::Read);
		//ID/CTRL/STATUS, window, palette maps, expansion blocks, debug counters, extended OAM, OAM_OUT, EXT_PHYS
		AddRegisterRange(0x5000, 0x53FF, MemoryOperation::Any);

		//Extended OAM and OAM_OUT power on hidden (Y = $FF)
		memset(_extOam, 0xFF, sizeof(_extOam));
		memset(_oamOut, 0xFF, sizeof(_oamOut));
		memset(_shadowOam, 0xFF, sizeof(_shadowOam));
	}

	void UpdateMirroring() override
	{
		MMC3::UpdateMirroring();
		ApplyCartNtMapping();
	}

	void UpdateState() override
	{
		MMC3::UpdateState();
		ApplyCartNtMapping();
		ApplyChr1kMapping();
	}

	vector<MapperStateEntry> GetMapperStateEntries() override
	{
		vector<MapperStateEntry> entries = MMC3::GetMapperStateEntries();

		entries.push_back(MapperStateEntry("", "Compositor"));
		entries.push_back(MapperStateEntry("$5000", "CTRL", _ctrl, MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("$5000.0", "Master Enable", (_ctrl & CtrlMaster) != 0));
		entries.push_back(MapperStateEntry("$5000.1", "Line Rescue", (_ctrl & CtrlRescue) != 0));
		entries.push_back(MapperStateEntry("$5000.2", "Extended OAM", (_ctrl & CtrlExtOam) != 0));
		entries.push_back(MapperStateEntry("$5000.3", "Palette Override", (_ctrl & CtrlPalOverride) != 0));
		entries.push_back(MapperStateEntry("$5000.4", "Whole-Sprite Mode", (_ctrl & CtrlWholeSprite) != 0));
		entries.push_back(MapperStateEntry("$5001", "STATUS", _status | (_inFrame ? StatusInFrame : 0), MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("$5002", "WIN_TOP", _winTop, MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("$5003", "WIN_BOTTOM", _winBottom, MapperStateValueType::Number8));
		for(int i = 0; i < 4; i++) {
			entries.push_back(MapperStateEntry("$500" + std::to_string(4 + i), "PALMAP" + std::to_string(i), _palMap[i], MapperStateValueType::Number8));
		}
		for(int i = 0; i < 4; i++) {
			entries.push_back(MapperStateEntry(i < 2 ? "$500" + std::to_string(8 + i) : (i == 2 ? "$500A" : "$500B"), "PALREMAP" + std::to_string(i), _palRemap[i], MapperStateValueType::Number8));
		}

		entries.push_back(MapperStateEntry("", "Snooped state"));
		entries.push_back(MapperStateEntry("", "In Frame", _inFrame));
		entries.push_back(MapperStateEntry("", "Line Known", _lineKnown));
		entries.push_back(MapperStateEntry("", "OAM Untrusted (frame)", _oamUntrustedFrame));
		entries.push_back(MapperStateEntry("", "Line", (int64_t)_line, MapperStateValueType::Number16));
		entries.push_back(MapperStateEntry("", "Fetch Counter n", _n, MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("", "Fine X", _fineX, MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("", "Write Toggle w", _w));
		entries.push_back(MapperStateEntry("", "OAMADDR", _oamAddr, MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("", "8x16 Sprites", _largeSprites));
		entries.push_back(MapperStateEntry("", "Sprite Table $1000", _spriteTable));
		entries.push_back(MapperStateEntry("", "$2001", _mask, MapperStateValueType::Number8));

		entries.push_back(MapperStateEntry("", "Debug (last frame)"));
		entries.push_back(MapperStateEntry("$50F0", "Rows Composited", (int64_t)_dbgRowsLast, MapperStateValueType::Number16));
		entries.push_back(MapperStateEntry("$50F2", "Max Drop", _dbgMaxDropLast, MapperStateValueType::Number8));
		entries.push_back(MapperStateEntry("$50F3", "Cap Lines", _dbgCapLinesLast, MapperStateValueType::Number8));
		for(int i = 0; i < 240; i += 8) {
			string values;
			for(int j = 0; j < 8; j++) {
				values += (j ? " " : "") + std::to_string(_dropCountLast[i + j]);
			}
			char name[32];
			snprintf(name, sizeof(name), "Drops %03d-%03d", i, i + 7);
			entries.push_back(MapperStateEntry("", name, values));
		}
		return entries;
	}

	void Serialize(Serializer& s) override
	{
		MMC3::Serialize(s);

		SV(_w); SV(_fineX); SV(_oamAddr); SVArray(_oam, 256);
		SV(_largeSprites); SV(_spriteTable); SV(_bgTable); SV(_mask);

		SV(_inFrame); SV(_line); SV(_n); SV(_ppuIdleCounter); SV(_ntReadCounter); SV(_lastPpuReadAddr);
		SV(_nmiSinceDrop); SV(_lineKnown); SV(_oamUntrustedFrame);

		SVArray(_buf, 256); SV(_bufLine);

		SV(_ctrl); SV(_status); SV(_winTop); SV(_winBottom);
		SVArray(_palMap, 4); SVArray(_palRemap, 4); SVArray(_extOam, 256);

		SV(_dbgRows); SV(_dbgMaxDrop); SV(_dbgCapLines); SVArray(_dropCount, 240);
		SV(_dbgRowsLast); SV(_dbgMaxDropLast); SV(_dbgCapLinesLast); SVArray(_dropCountLast, 240);

		SV(_shadowPage); SVArray(_shadowOam, 256); SVArray(_oamOut, 256); SVArray(_demotedOam, 256); SVArray(_demoted, 64);
		SV(_irqLine); SV(_irqCtrl);
		SV(_ntCtrl); SVArray(_cartNt, 4096); SV(_copySrc); SV(_copyDst); SV(_copyLen); SV(_copyPending); SV(_copyDone);
		SV(_mathA); SV(_mathB);
		SV(_chrCtrl); SVArray(_chrBanks, 8); SVArray(_chrBanksPending, 8); SV(_chrPending);
		SV(_extCtrl); SVArray(_extPhys, 256); SV(_ntSelect); SV(_scrollX); SV(_scrollY);
		SV(_prevCamX); SV(_prevCamY); SV(_camValid); SV(_lfsr);
		SV(_metaCursor); SV(_metaSrc); SV(_metaX); SV(_metaY); SV(_metaAttr);

		if(!s.IsSaving()) {
			UpdateState();
		}
	}

	uint8_t MapperReadVram(uint16_t addr, MemoryOperationType type) override
	{
		if(type != MemoryOperationType::PpuRenderingRead) {
			//A $2007 read. Derivable: a real cart sees the matching $2007 access on the CPU bus.
			return InternalReadVram(addr);
		}

		DetectLineStart(addr);
		_ppuIdleCounter = 3;
		_lastPpuReadAddr = addr;

		if(!_inFrame) {
			return InternalReadVram(addr);
		}

		if(addr >= 0x2000 && addr <= 0x2FFF) {
			if((addr & 0x3FF) < 0x3C0) {
				//Nametable fetch
				_n++;
				if(_n == 33) {
					//Sprite-fetch phase: the PPU zeroes OAMADDR, and fetches line + 1's sprite patterns now
					_oamAddr = 0;
					BuildLine(_line + 1);
				}
				return InternalReadVram(addr);
			} else if(IsBgFetch()) {
				return ReadAttribute(addr);
			}
		} else if(addr < 0x2000 && IsBgFetch()) {
			return ReadBgPattern(addr);
		}

		//n = 33-40 (sprite phase, incl. the PPU's own 8 sprites) and n = 43-44: untouched
		return InternalReadVram(addr);
	}

public:
	void OnAfterResetPowerOn() override
	{
		//CPU-bus snoop: internal RAM writes (for whole-sprite shadow), PPU register mirrors, and OAM DMA
		NesMemoryManager* mm = _console->GetMemoryManager();
		mm->RegisterWriteHandler(this, 0x0000, 0x1FFF);
		mm->RegisterReadHandler(this, 0x2000, 0x3FFF);
		mm->RegisterWriteHandler(this, 0x2000, 0x3FFF);
		mm->RegisterWriteHandler(this, 0x4014, 0x4014);
	}

	void ProcessCpuClock() override
	{
		BaseProcessCpuClock();

		//"No PPU read for 3 CPU cycles": V-blank, or rendering switched off
		if(_ppuIdleCounter && --_ppuIdleCounter == 0) {
			if(_inFrame) {
				DropOutOfFrame();
			}
			_ntReadCounter = 0;
		}
	}

	uint8_t ReadRam(uint16_t addr) override
	{
		if(addr >= 0x2000 && addr <= 0x3FFF) {
			uint8_t value = _console->GetPpu()->ReadRam(addr);
			if((addr & 0x07) == 0x02) {
				_w = false;
			}
			return value;
		}
		return MMC3::ReadRam(addr);
	}

	uint8_t PeekRam(uint16_t addr) override
	{
		if(addr >= 0x2000 && addr <= 0x3FFF) {
			return _console->GetPpu()->PeekRam(addr);
		} else if(addr >= 0x5000 && addr <= 0x53FF) {
			return ReadMapperRegister(addr, false);
		}
		return MMC3::PeekRam(addr);
	}

	void WriteRam(uint16_t addr, uint8_t value) override
	{
		if(addr < 0x2000) {
			_console->GetMemoryManager()->GetInternalRam()[addr & 0x07FF] = value;
			if(((addr & 0x07FF) >> 8) == (_shadowPage & 0x07)) {
				_shadowOam[addr & 0xFF] = value;
			}
			return;
		}
		if(addr < 0x4020) {
			//$2000-$3FFF and $4014: record, then forward unchanged
			SnoopWrite(addr, value);
			_console->GetPpu()->WriteRam(addr, value);
			return;
		}
		MMC3::WriteRam(addr, value);
	}

	uint8_t ReadRegister(uint16_t addr) override
	{
		if(addr == 0xFFFA) {
			OnNmiVectorFetch();
			return DebugReadRam(addr);
		}
		return ReadMapperRegister(addr, true);
	}

	void WriteRegister(uint16_t addr, uint8_t value) override
	{
		if(addr >= 0x8000) {
			MMC3::WriteRegister(addr, value);
		} else {
			WriteMapperRegister(addr, value);
		}
	}
};
