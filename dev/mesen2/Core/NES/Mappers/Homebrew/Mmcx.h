#pragma once
#include "pch.h"
#include "NES/Mappers/Nintendo/MMC3.h"
#include "NES/NesConsole.h"
#include "NES/NesCpu.h"
#include "NES/NesMemoryManager.h"
#include "NES/BaseNesPpu.h"
#include "NES/NesTypes.h"
#include "Utilities/Serializer.h"
#include "NES/Mappers/Homebrew/MmcxAudio.h"
#include "NES/Mappers/Homebrew/MmcxCanvas.h"
#include "NES/Mappers/Homebrew/MmcxKernels.h"
#include "NES/Mappers/Homebrew/MmcxKernelRaycaster.h"
#include "NES/Mappers/Homebrew/MmcxKernelRacer.h"
#include "NES/Mappers/Homebrew/MmcxKernelFractal.h"
#include "NES/Mappers/Homebrew/MmcxKernelVoxel.h"
#include "NES/Mappers/Homebrew/MmcxKernelTracker.h"
#include "NES/Mappers/Homebrew/MmcxKernelGalaxy.h"
#include "NES/Mappers/Homebrew/MmcxKernelPinball.h"
#include "NES/Mappers/Homebrew/MmcxKernelFlock.h"
#include "NES/Mappers/Homebrew/MmcxKernelCloth.h"

// MMCX: Extreme PPU-Coherent Coprocessor Mapper (NES 2.0 Mapper 3841)
// Obeys the 72-pin connector rule (docs/spec-v0.1.md):
//   - Only observes CPU/PPU bus signals and forwards $2000-$3FFF to PPU.
//   - Never touches internal PPU/CPU state.
class Mmcx : public MMC3
{
private:
	static constexpr uint8_t IdValue = 0x58; // 'X'

	// $5000 MMCX_CTRL bits
	static constexpr uint8_t CtrlCanvasEn = 0x01;
	static constexpr uint8_t CtrlSwapReq  = 0x02;
	static constexpr uint8_t CtrlAutoTick = 0x04;
	static constexpr uint8_t CtrlIrqEn    = 0x80;

	// $5001 MMCX_STATUS bits
	static constexpr uint8_t StatusIrq     = 0x01;
	static constexpr uint8_t StatusInFrame = 0x40;
	static constexpr uint8_t StatusVblank  = 0x80;

	// --- PPU-bus tracking (connector-legal) ---
	bool _inFrame = false;
	int16_t _line = 0;
	uint8_t _n = 0;
	uint8_t _ppuIdleCounter = 0;
	uint8_t _ntReadCounter = 0;
	uint16_t _lastPpuReadAddr = 0;

	// --- Registers & Banking ---
	uint8_t _ctrl = 0;
	uint8_t _status = 0;
	uint8_t _mode = 0;
	uint8_t _irqLine = 0;
	uint8_t _prgBanks[3] = { 0, 1, 2 };
	uint8_t _chrBank = 0;
	bool _swapPending = false;

	// Direct canvas ports (Mode 0)
	uint8_t _canX = 0;
	uint8_t _canY = 0;
	uint8_t _canAttr = 0;
	uint8_t _planeLo = 0;
	uint8_t _overlayCtrl = 0;

	// Shared mailbox & RAM ($6000-$7FFF)
	uint8_t _mailbox[0x2000] = {};

	// Subsystems
	unique_ptr<MmcxAudio> _audio;
	MmcxCanvas _canvas;
	MmcxKernel3D _k3d;
	MmcxKernelColony _kColony;
	MmcxKernelWorld _kWorld;
	MmcxKernelRaycaster _kRay;
	MmcxKernelRacer _kRacer;
	MmcxKernelFractal _kFractal;
	MmcxKernelVoxel _kVoxel;
	MmcxKernelTracker _kTracker;
	MmcxKernelGalaxy _kGalaxy;
	MmcxKernelPinball _kPinball;
	MmcxKernelFlock _kFlock;
	MmcxKernelCloth _kCloth;

	bool IsBgFetch() const { return (_n >= 1 && _n <= 32) || _n == 41 || _n == 42; }
	int FetchLine() const { return _n >= 41 ? _line + 1 : _line; }
	int FetchColumn() const { return (_n + 1) % 42; }

	void UpdatePrg()
	{
		SelectPrgPage(0, _prgBanks[0]);
		SelectPrgPage(1, _prgBanks[1]);
		SelectPrgPage(2, _prgBanks[2]);
		SelectPrgPage(3, -1); // Fixed last 8 KB bank at $E000-$FFFF
	}

	void StepActiveKernel()
	{
		switch(_mode) {
			case 1: _k3d.Step(_canvas, _mailbox); break;
			case 2: _kColony.Step(_canvas, _mailbox); break;
			case 3: _kWorld.Step(_canvas, _mailbox); break;
			case 4: _kRay.Step(_canvas, _mailbox); break;
			case 5: _kRacer.Step(_canvas, _mailbox); break;
			case 6: _kFractal.Step(_canvas, _mailbox); break;
			case 7: _kVoxel.Step(_canvas, _mailbox); break;
			case 8: _kTracker.Step(_canvas, _mailbox); break;
			case 9: _kGalaxy.Step(_canvas, _mailbox); break;
			case 10: _kPinball.Step(_canvas, _mailbox); break;
			case 11: _kFlock.Step(_canvas, _mailbox); break;
			case 12: _kCloth.Step(_canvas, _mailbox); break;
			default: break;
		}
	}

	void ResetActiveKernel()
	{
		switch(_mode) {
			case 1: _k3d.Reset(); break;
			case 2: _kColony.Reset(); break;
			case 3: _kWorld.Reset(); break;
			case 4: _kRay.Reset(); break;
			case 5: _kRacer.Reset(); break;
			case 6: _kFractal.Reset(); break;
			case 7: _kVoxel.Reset(); break;
			case 8: _kTracker.Reset(); break;
			case 9: _kGalaxy.Reset(); break;
			case 10: _kPinball.Reset(); break;
			case 11: _kFlock.Reset(); break;
			case 12: _kCloth.Reset(); break;
			default: _canvas.Clear(0, 0); break;
		}
	}

	void DetectLineStart(uint16_t addr)
	{
		if(addr >= 0x2000 && addr <= 0x2FFF && addr == _lastPpuReadAddr) {
			_ntReadCounter++;
			if(_ntReadCounter >= 2) {
				if(!_inFrame) {
					_inFrame = true;
					_line = 0;
					if(_swapPending) {
						_canvas.Swap();
						_swapPending = false;
						_ctrl &= ~CtrlSwapReq;
					}
				} else {
					_line++;
				}
				_n = 0;
				_ntReadCounter = 0;
				if(_line == _irqLine && (_ctrl & CtrlIrqEn)) {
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
		_n = 0;
		_ntReadCounter = 0;
		_status |= StatusVblank;
		if(_ctrl & CtrlAutoTick) {
			StepActiveKernel();
			_swapPending = true;
		}
		if(_swapPending) {
			_canvas.Swap();
			_swapPending = false;
			_ctrl &= ~CtrlSwapReq;
		}
	}

protected:
	bool AllowRegisterRead() override { return true; }
	bool EnableCpuClockHook() override { return true; }
	bool EnableCustomVramRead() override { return true; }

	void InitMapper() override
	{
		MMC3::InitMapper();
		RemoveRegisterRange(0x8000, 0xFFFF, MemoryOperation::Read);
		_audio.reset(new MmcxAudio(_console));
		AddRegisterRange(0x5000, 0x503F, MemoryOperation::Any);
		AddRegisterRange(0x6000, 0x7FFF, MemoryOperation::Any);
		SelectPrgPage(0, 0);
		SelectPrgPage(1, 1);
		SelectPrgPage(2, -2);
		SelectPrgPage(3, -1);
		SelectChrPage8x(0, _chrBank * 8);
		SetMirroringType(MirroringType::Vertical);
		_k3d.Reset();
		_kColony.Reset();
		_kWorld.Reset();
		_kRay.Reset();
		_kRacer.Reset();
		_kFractal.Reset();
		_kVoxel.Reset();
		_kTracker.Reset();
		_kGalaxy.Reset();
		_kPinball.Reset();
		_kFlock.Reset();
		_kCloth.Reset();
		_canvas.Clear(0, 0);
		_canvas.Swap();
		_canvas.Clear(0, 0);
	}

	void Reset(bool softReset) override
	{
		MMC3::Reset(softReset);
		_inFrame = false;
		_line = 0;
		_n = 0;
		_ppuIdleCounter = 0;
		_ntReadCounter = 0;
		_lastPpuReadAddr = 0;
		_ctrl = 0;
		_status = 0;
		_mode = 0;
		_irqLine = 0;
		_swapPending = false;
		_prgBanks[0] = 0;
		_prgBanks[1] = 1;
		_prgBanks[2] = 2;
		_chrBank = 0;
		_overlayCtrl = _planeLo = 0;
		SelectPrgPage(0, 0);
		SelectPrgPage(1, 1);
		SelectPrgPage(2, -2);
		SelectPrgPage(3, -1);
		SelectChrPage8x(0, _chrBank * 8);
		_console->GetCpu()->ClearIrqSource(IRQSource::External);
		if(!softReset) {
			memset(_mailbox, 0, sizeof(_mailbox));
		}
		if(_audio) _audio->Reset();
		_k3d.Reset();
		_kColony.Reset();
		_kWorld.Reset();
		_kRay.Reset();
		_kRacer.Reset();
		_kFractal.Reset();
		_kVoxel.Reset();
		_kTracker.Reset();
		_kGalaxy.Reset();
		_kPinball.Reset();
		_kFlock.Reset();
		_kCloth.Reset();
		_canvas.Clear(0, 0);
		_canvas.Swap();
		_canvas.Clear(0, 0);
	}

	void OnAfterResetPowerOn() override
	{
		NesMemoryManager* mm = _console->GetMemoryManager();
		mm->RegisterReadHandler(this, 0x2000, 0x3FFF);
		mm->RegisterWriteHandler(this, 0x2000, 0x3FFF);
	}

	void ProcessCpuClock() override
	{
		BaseProcessCpuClock();
		if(_audio) {
			_audio->Clock();
		}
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
			return _console->GetPpu()->ReadRam(addr);
		}
		return MMC3::ReadRam(addr);
	}

	void WriteRam(uint16_t addr, uint8_t value) override
	{
		if(addr >= 0x2000 && addr <= 0x3FFF) {
			_console->GetPpu()->WriteRam(addr, value);
			return;
		}
		MMC3::WriteRam(addr, value);
	}

	uint8_t ReadRegister(uint16_t addr) override
	{
		if(addr >= 0x6000 && addr <= 0x7FFF) {
			return _mailbox[addr - 0x6000];
		}
		switch(addr) {
			case 0x5000: return _ctrl;
			case 0x5001: {
				uint8_t val = (_status & ~StatusInFrame) | (_inFrame ? StatusInFrame : 0);
				_status &= ~(StatusIrq | StatusVblank);
				_console->GetCpu()->ClearIrqSource(IRQSource::External);
				return val;
			}
			case 0x5002: return _mode;
			case 0x500F: return IdValue;
			default: return 0;
		}
	}

	void WriteRegister(uint16_t addr, uint8_t value) override
	{
		if(addr >= 0x8000) {
			MMC3::WriteRegister(addr, value);
			return;
		}
		if(addr >= 0x6000 && addr <= 0x7FFF) {
			_mailbox[addr - 0x6000] = value;
			return;
		}
		if(addr >= 0x5020 && addr <= 0x502F) {
			if(_audio) _audio->WriteRegister(addr, value);
			return;
		}
		switch(addr) {
			case 0x5000:
				_ctrl = value;
				if(value & CtrlSwapReq) {
					_swapPending = true;
					if(!_inFrame) {
						_canvas.Swap();
						_swapPending = false;
						_ctrl &= ~CtrlSwapReq;
					}
				}
				if(!(value & CtrlIrqEn)) {
					_status &= ~StatusIrq;
					_console->GetCpu()->ClearIrqSource(IRQSource::External);
				}
				break;
			case 0x5002:
				_mode = value;
				ResetActiveKernel();
				break;
			case 0x5003:
				if(value == 1) {
					StepActiveKernel();
					_swapPending = true;
					if(!_inFrame) {
						_canvas.Swap();
						_swapPending = false;
					}
				} else if(value == 2) {
					ResetActiveKernel();
				}
				break;
			case 0x5004:
				_irqLine = value;
				break;
			case 0x5005: _prgBanks[0] = value; UpdatePrg(); break;
			case 0x5006: _prgBanks[1] = value; UpdatePrg(); break;
			case 0x5007: _prgBanks[2] = value; UpdatePrg(); break;
			case 0x5008: _chrBank = value; SelectChrPage8x(0, _chrBank * 8); break;
			case 0x5009: _overlayCtrl = value & 3; break;
			case 0x5010: _canX = value; break;
			case 0x5011: _canY = value; break;
			case 0x5012: _canAttr = value & 0x03; break;
			case 0x5013:
				_canvas.SetPixel(_canX, _canY, value & 0x03, _canAttr);
				_canX++;
				break;
			case 0x5014:
				_canvas.Clear(value & 0x03, (value >> 2) & 0x03);
				break;
			case 0x5015: _planeLo = value; break;
			case 0x5016: {
				// Upload a whole 8x1 group, including transparent pixels.
				if(_canY < MmcxCanvas::Height) {
					auto& b = _canvas.Back();
					int col = _canX >> 3;
					b.lo[_canY][col] = _planeLo;
					b.hi[_canY][col] = value;
					b.attr[_canY][col] = _canAttr;
				}
				_canX += 8;
				if(_canX < 8) _canY++;
				break;
			}
		}
	}

	uint8_t MapperReadVram(uint16_t addr, MemoryOperationType type) override
	{
		if(type != MemoryOperationType::PpuRenderingRead) {
			return InternalReadVram(addr);
		}

		DetectLineStart(addr);
		_ppuIdleCounter = 3;
		_lastPpuReadAddr = addr;

		if(!_inFrame || !(_ctrl & CtrlCanvasEn)) {
			return InternalReadVram(addr);
		}

		// The ROM reserves pattern table 1 for sprites. Tile number and
		// row come from the PPU address, including its normal flip logic.
		if((_overlayCtrl & 1) && addr >= 0x1000 && addr < 0x2000 && !IsBgFetch()) {
			return _mailbox[0x1000 + ((_overlayCtrl & 2) << 10) + (addr & 0x7FF)];
		}

		if(addr >= 0x2000 && addr <= 0x2FFF) {
			if((addr & 0x3FF) < 0x3C0) {
				_n++;
				return InternalReadVram(addr);
			} else if(IsBgFetch()) {
				int line = FetchLine();
				int col = FetchColumn();
				if(line >= 0 && line < MmcxCanvas::Height && col >= 0 && col < MmcxCanvas::Cols) {
					return (uint8_t)(_canvas.Front().attr[line][col] * 0x55);
				}
			}
		} else if(addr < 0x2000 && IsBgFetch()) {
			int line = FetchLine();
			int col = FetchColumn();
			if(line >= 0 && line < MmcxCanvas::Height && col >= 0 && col < MmcxCanvas::Cols) {
				return (addr & 0x08) ? _canvas.Front().hi[line][col] : _canvas.Front().lo[line][col];
			}
		}

		return InternalReadVram(addr);
	}

	void Serialize(Serializer& s) override
	{
		MMC3::Serialize(s);
		SV(_inFrame); SV(_line); SV(_n); SV(_ppuIdleCounter);
		SV(_ntReadCounter); SV(_lastPpuReadAddr);
		SV(_ctrl); SV(_status); SV(_mode); SV(_irqLine); SV(_chrBank);
		SV(_swapPending); SV(_canX); SV(_canY); SV(_canAttr);
		SV(_planeLo); SV(_overlayCtrl);
		SVArray(_prgBanks, 3);
		SVArray(_mailbox, sizeof(_mailbox));
		SVArray(_canvas._buf[0].lo, sizeof(_canvas._buf[0].lo));
		SVArray(_canvas._buf[0].hi, sizeof(_canvas._buf[0].hi));
		SVArray(_canvas._buf[0].attr, sizeof(_canvas._buf[0].attr));
		SVArray(_canvas._buf[1].lo, sizeof(_canvas._buf[1].lo));
		SVArray(_canvas._buf[1].hi, sizeof(_canvas._buf[1].hi));
		SVArray(_canvas._buf[1].attr, sizeof(_canvas._buf[1].attr));
		SV(_canvas._front);
		if(_audio) SV(_audio);
	}
};
