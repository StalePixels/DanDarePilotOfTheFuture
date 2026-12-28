-- Plays: goes to the room opt.room (hexadecimal) with Dan at opt.x, opt.y, presses opt.keys, and takes
-- pictures at opt.at, in seconds after the start of the game. opt.parts, opt.carries and opt.score
-- (hundreds) set the state, and opt.over ends the clock.
local at, done, presses, t0 = {}, 0, {}, nil
for t in (opt.at or "2"):gmatch("[%d.]+") do at[#at + 1] = tonumber(t) end
for t, k, d in (opt.keys or ""):gmatch("([%d.]+):(%w+)/?([%d.]*)") do presses[#presses + 1] = { tonumber(t), k, tonumber(d) or 0.2 } end
local function hexopt(n) return opt[n] and tonumber(opt[n], 16) end
local moved = false
local nxt = (sym["game"] & 0xFFFF) + 1
door_tap = mem:install_write_tap(nxt, nxt, "door", function(offset, data) if room_at then return room_at end end)
walk_hook = emu.add_machine_frame_notifier(function()
  local now = machine.time:as_double()
  if not t0 then
    if now < 15 then return end
    key("SPACE", (now % 1) < 0.3)
    if peekw("steps_done") > 0 then t0 = now; key("SPACE", false) end
    return
  end
  now = now - t0
  if opt.parts then poke("game", 7, hexopt("parts")) end
  if opt.score and now < 1 then poke("game", 18, hexopt("score")) end
  if opt.over and now > 1 and now < 2 then      -- the clock is at its end
    poke("game", 5, 1)
    for n = 21, 23 do poke("game", n, 0) end
  end
  if opt.room and not moved then
    moved = true
    room_at = hexopt("room")
    poke("dan", 13, 4)                          -- he leaves, and the door leads there
  end
  if room_at and peek("game") ~= room_at then poke("dan", 13, 4) end
  if room_at and peek("game") == room_at then room_at = nil
    if opt.x then poke("dan", 3, hexopt("x")) end
    if opt.y then poke("dan", 2, hexopt("y")) end
    if opt.carries then poke("game", 6, 255) end
  end
  if at[done + 1] and now >= at[done + 1] then
    done = done + 1
    machine.video:snapshot()
    say("%.1f pc %04x steps %d late %d room %02x dan s%d x%d y%d look %d treen s%d x%d y%d energy %d ammo %d", now, cpu.state["PC"].value,
      peekw("steps_done"), peekw("frames_late"), peek("game"), peek("dan"), peek("dan", 3), peek("dan", 2), peek("dan", 4),
      peek("treen"), peek("treen", 3), peek("treen", 2), peek("game", 9), peek("game", 11))
  end
  for _, p in ipairs(presses) do
    if not p.on and now >= p[1] then p.on = now; key(p[2], true)
    elseif p.on and not p.off and now >= p.on + p[3] then p.off = true; key(p[2], false) end
  end
end)

-- opt.hz=60 changes the video before the program starts.
if opt.hz == "60" then
  local set = false
  hz_hook = emu.add_machine_frame_notifier(function()
    if not set and machine.time:as_double() > tonumber(opt.hzat or "8.6") then
      set = true
      local was = iosp:read_u8(0x243B)
      iosp:write_u8(0x243B, 5)
      iosp:write_u8(0x253B, iosp:read_u8(0x253B) | 4)
      iosp:write_u8(0x243B, was)
    end
  end)
end
