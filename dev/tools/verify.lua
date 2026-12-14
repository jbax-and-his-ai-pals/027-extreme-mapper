local outRaw = os.getenv("MMCX_VERIFY_RAW") or "frame.rgb"
local romName = os.getenv("MMCX_VERIFY_NAME") or "demo"
local frame = 0

emu.addEventCallback(function()
    if frame >= 30 and frame <= 120 then
        emu.setInput(0, { right = true, a = (frame % 10 < 5) })
    end
end, emu.eventType.inputPolled)

emu.addEventCallback(function()
    frame = frame + 1
    if frame == 120 then
        local pad1 = emu.read(0x00, emu.memType.nesInternalRam)
        local musstep = emu.read(0x05, emu.memType.nesInternalRam)
        local st = emu.getState()
        local buf = emu.getScreenBuffer()
        local f = assert(io.open(outRaw, "wb"))
        local parts = {}
        for i = 1, #buf do
            parts[i] = string.pack(">I3", buf[i] & 0xFFFFFF)
        end
        f:write(table.concat(parts))
        f:close()
        local logf = assert(io.open(outRaw .. ".txt", "w"))
        logf:write(string.format("VERIFY %s: PC=0x%04X pad1=0x%02X musstep=%d\n", romName, st["cpu.pc"] or 0, pad1, musstep))
        logf:close()
        emu.stop(0)
    end
end, emu.eventType.endFrame)
