-- Contract of the Lua host: notes, job lines, prompts, questions, the phone, talking.
local talked
vh.on_talk(function(ped) talked = ped return true end)
vh.on_frame(function() return talked end)
