-- Plays with keys at random, and writes the keys and the whole state after each step of the rules.
-- opt.rooms=1 puts Dan in another room now and then: it takes a door that leads there.
local file = io.open(out .. "steps.bin", "wb")
local n, seed, started = 0, tonumber(opt.seed or "1"), false
local function rnd(k) seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF; return (seed >> 12) % k end
local function bytes(name, len) local s = {} for i = 0, len - 1 do s[#s + 1] = string.char(peek(name, i)) end return table.concat(s) end
local held, till = {}, 0
local sets = { {"p"}, {"p"}, {"p"}, {"o"}, {"o"}, {"q", "p"}, {"q", "o"}, {"q"}, {"a"}, {"SPACE"}, {"p", "SPACE"}, {"o", "SPACE"}, {} }
start_hook = emu.add_machine_frame_notifier(function()
  local now = machine.time:as_double()
  if now < 15 then return end
  if not started then key("SPACE", now % 1 < 0.3) end
  if started and n >= till then
    for _, k in ipairs(held) do key(k, false) end
    held = sets[rnd(#sets) + 1]
    for _, k in ipairs(held) do key(k, true) end
    till = n + 5 + rnd(60)
  end
  if now > tonumber(opt.stop or "60") and file then
    file:close(); file = nil
    say("%d steps, room %02x, late %d", n, peek("game"), peekw("frames_late"))
  end
end)
local at = sym["steps_done"] & 0xFFFF
step_tap = mem:install_write_tap(at, at, "step", function()
  if not file or machine.time:as_double() < 15 then return end
  if not started then started = true; key("SPACE", false) end
  n = n + 1
  file:write(bytes("dan", 16), bytes("treen", 16), bytes("second", 16), bytes("shots", 80), bytes("mines", 12), bytes("popups", 14), bytes("game", 81))
end)
