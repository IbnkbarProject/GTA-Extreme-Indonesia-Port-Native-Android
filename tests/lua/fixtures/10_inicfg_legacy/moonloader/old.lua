local inicfg = require 'inicfg'
local t = inicfg.load({}, 'oldcfg')
print('legacy ' .. tostring(t.main and t.main.level))
t.main.level = 9
inicfg.save(t, 'oldcfg')
