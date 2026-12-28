-- Starts the game, fires once with opt.key (SPACE), and writes the time of each change of the speaker.
local t0, level, n, press = nil, 0, 0, nil
local file = io.open(out .. "speaker.txt", "w")
speaker_tap = iosp:install_write_tap(0, 0xFFFF, "speaker", function(offset, data)
  if offset & 0xFF ~= 0xFE or not press then return end
  local l = (data >> 4) & 1
  if l ~= level then level = l; n = n + 1; file:write(string.format("%.7f %d\n", machine.time:as_double(), l)) end
end)
speaker_hook = emu.add_machine_frame_notifier(function()
  local now = machine.time:as_double()
  if now < 15 then return end
  if not t0 then
    key("SPACE", now % 1 < 0.3)
    if peekw("steps_done") > 0 then t0 = now; key("SPACE", false) end
  elseif not press and now > t0 + 3 then press = now; key("SPACE", true)
  elseif press and now > press + 0.1 then key("SPACE", false) end
  if press and now > press + 1.5 and file then file:close(); file = nil; say("%d changes", n) end
end)
