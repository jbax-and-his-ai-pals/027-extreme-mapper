#pragma once
#include "pch.h"
#include "NES/APU/BaseExpansionAudio.h"
#include "NES/APU/NesApu.h"
#include "NES/NesConsole.h"
#include "NES/NesTypes.h"

// 4-channel cartridge expansion synthesizer for MMCX:
//   Ch 0..2: 32-step 4-bit wavetable channels (Saw, Pulse25, Triangle, Organ)
//   Ch 3:    Percussion/Noise channel (Kick, Snare, HiHat)
class MmcxAudio : public BaseExpansionAudio
{
private:
	struct WaveChannel {
		uint16_t period = 200;
		uint16_t timer = 0;
		uint8_t phase = 0;
		uint8_t wave = 0;
		uint8_t volume = 0;
		bool enabled = false;

		int16_t Sample() const
		{
			if(!enabled || volume == 0 || period < 4) {
				return 0;
			}
			uint8_t s = 0;
			switch(wave & 0x03) {
				case 0: // Sawtooth (0..15)
					s = phase >> 1;
					break;
				case 1: // 25% Pulse
					s = (phase < 8) ? 15 : 0;
					break;
				case 2: // Triangle
					s = (phase < 16) ? phase : (31 - phase);
					break;
				case 3: // Organ (fundamental + 2nd harmonic)
					s = (uint8_t)(((phase < 16 ? 10 : 2) + ((phase & 8) ? 5 : 0)));
					break;
			}
			return ((int16_t)s - 7) * (int16_t)volume;
		}
	};

	WaveChannel _ch[3];
	uint8_t _percType = 0;     // 0=off, 1=kick, 2=snare, 3=hihat
	uint8_t _percVol = 0;
	uint16_t _percTimer = 0;
	uint16_t _percEnv = 0;
	uint16_t _percPitch = 0;
	uint16_t _lfsr = 0xACE1;

	bool _masterEnable = false;
	uint8_t _masterVol = 12;
	int16_t _lastOutput = 0;
	uint8_t _div = 0;

	int16_t StepPercussion()
	{
		if(_percEnv == 0 || _percType == 0) {
			return 0;
		}
		if(_percTimer > 0) {
			_percTimer--;
		} else {
			if(_percType == 1) {
				// Kick: pitch-swept triangle-like thump
				_percPitch = std::min<uint16_t>(180, _percPitch + 3);
				_percTimer = _percPitch;
				_lfsr ^= 1;
			} else {
				// Snare / HiHat: LFSR noise
				uint16_t bit = ((_lfsr >> 0) ^ (_lfsr >> 2) ^ (_lfsr >> 3) ^ (_lfsr >> 5)) & 1;
				_lfsr = (_lfsr >> 1) | (bit << 15);
				_percTimer = (_percType == 2) ? 14 : 5;
			}
		}

		// Decay envelope every ~512 CPU clocks
		if((_div & 0x3F) == 0 && _percEnv > 0) {
			_percEnv--;
		}

		int16_t raw = (_percType == 1) ? ((_lfsr & 1) ? 12 : -12) : ((_lfsr & 1) ? 8 : -8);
		return (raw * (int16_t)_percVol * (int16_t)_percEnv) >> 7;
	}

protected:
	void Serialize(Serializer& s) override
	{
		BaseExpansionAudio::Serialize(s);
		for(int i = 0; i < 3; i++) {
			SV(_ch[i].period); SV(_ch[i].timer); SV(_ch[i].phase);
			SV(_ch[i].wave); SV(_ch[i].volume); SV(_ch[i].enabled);
		}
		SV(_percType); SV(_percVol); SV(_percTimer); SV(_percEnv);
		SV(_percPitch); SV(_lfsr); SV(_masterEnable); SV(_masterVol);
		SV(_lastOutput); SV(_div);
	}

	void ClockAudio() override
	{
		_div++;
		// Clock wavetable channels every 4 CPU cycles
		if((_div & 0x03) == 0) {
			for(int i = 0; i < 3; i++) {
				if(_ch[i].enabled && _ch[i].period >= 4) {
					if(_ch[i].timer == 0) {
						_ch[i].timer = _ch[i].period;
						_ch[i].phase = (_ch[i].phase + 1) & 0x1F;
					} else {
						_ch[i].timer--;
					}
				}
			}
		}

		int16_t sum = 0;
		if(_masterEnable) {
			int32_t voices = _ch[0].Sample() + _ch[1].Sample() + _ch[2].Sample() + StepPercussion();
			sum = (int16_t)((voices * (int32_t)_masterVol) >> 6);
		}

		if(sum != _lastOutput) {
			_console->GetApu()->AddExpansionAudioDelta(AudioChannel::Namco163, sum - _lastOutput);
			_lastOutput = sum;
		}
	}

public:
	MmcxAudio(NesConsole* console) : BaseExpansionAudio(console) {}

	void Reset()
	{
		for(int i = 0; i < 3; i++) {
			_ch[i] = WaveChannel{};
		}
		_percType = 0;
		_percVol = 0;
		_percEnv = 0;
		_masterEnable = false;
		_masterVol = 12;
		_lastOutput = 0;
	}

	void WriteRegister(uint16_t addr, uint8_t value)
	{
		if(addr >= 0x5020 && addr <= 0x502B) {
			int ch = (addr - 0x5020) >> 2;
			int reg = addr & 0x03;
			if(reg == 0) {
				_ch[ch].period = (_ch[ch].period & 0x0F00) | value;
			} else if(reg == 1) {
				_ch[ch].period = (_ch[ch].period & 0x00FF) | ((value & 0x0F) << 8);
				_ch[ch].wave = (value >> 4) & 0x03;
				_ch[ch].enabled = (value & 0x80) != 0;
			} else if(reg == 2) {
				_ch[ch].volume = value & 0x0F;
			}
		} else if(addr == 0x502C) {
			_percType = value & 0x03;
			if(_percType != 0) {
				_percEnv = (_percType == 1) ? 90 : (_percType == 2 ? 75 : 35);
				_percPitch = 16;
				_percTimer = 0;
			}
		} else if(addr == 0x502D) {
			_percVol = value & 0x0F;
		} else if(addr == 0x502F) {
			_masterEnable = (value & 0x01) != 0;
			_masterVol = (value >> 4) & 0x0F;
		}
	}
};
