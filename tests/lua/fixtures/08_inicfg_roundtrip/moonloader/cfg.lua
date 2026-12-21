script_name('cfgtest')
local inicfg = require 'inicfg'
local d = inicfg.load({main = {speed = 5, on = true, name = 'x'}}, 'cfgtest')
print('default ' .. d.main.speed .. ' ' .. tostring(d.main.on))
d.main.speed = 7; d.main.on = false; d.main.name = 'jalan raya'; d.extra = {k = 1}
print('saved ' .. tostring(inicfg.save(d, 'cfgtest')))
local e = inicfg.load({main = {speed = 5, newkey = 'n'}}, 'cfgtest.ini')
print('loaded ' .. e.main.speed .. ' ' .. tostring(e.main.on) .. ' ' .. e.main.name .. ' ' .. e.main.newkey .. ' ' .. e.extra.k .. ' ' .. type(e.main.speed))
print('noname ' .. tostring(inicfg.save({a = {b = 1}})))
