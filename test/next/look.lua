-- Snapshots of the start: opt.at has the times in seconds, opt.keys what to press and when.
local at, done, held = {}, 0, {}
for t in (opt.at or "24"):gmatch("[%d.]+") do at[#at + 1] = tonumber(t) end
local presses = {}
for t, k in (opt.keys or ""):gmatch("([%d.]+):(%w+)") do presses[#presses + 1] = { tonumber(t), k } end
frame_hook = emu.add_machine_frame_notifier(function()
  local now = machine.time:as_double()
  if at[done + 1] and now >= at[done + 1] then
    done = done + 1
    machine.video:snapshot()
    say("%.1f pc %04x frames %d steps %d late %d room %02x dan s%d x%d y%d", now, cpu.state["PC"].value,
      peek("frames"), peekw("steps_done"), peekw("frames_late"), peek("game"), peek("dan"), peek("dan", 3), peek("dan", 2))
  end
  for _, p in ipairs(presses) do
    if not p[3] and now >= p[1] then p[3] = true; key(p[2], true); p[4] = now + 0.2
    elseif p[4] and now >= p[4] then p[4] = nil; key(p[2], false) end
  end
end)
-- opt.hz=60 changes the video before the program starts.
if opt.hz == "60" then
  local set = false
  hz_hook = emu.add_machine_frame_notifier(function()
    if not set and machine.time:as_double() > 11 then
      set = true
      local was = iosp:read_u8(0x243B)
      iosp:write_u8(0x243B, 5)
      iosp:write_u8(0x253B, iosp:read_u8(0x253B) | 4)
      iosp:write_u8(0x243B, was)
    end
  end)
end
