local inicfg = require 'inicfg'
function main()
  inicfg.save({s = {v = 1}}, 'dmg')
  inicfg.save({s = {v = 2}}, 'dmg')
  wait(100)
  local t = inicfg.load(nil, 'dmg')
  print('after damage ' .. tostring(t and t.s.v))
  wait(100)
  local u = inicfg.load(nil, 'dmg')
  print('after loss ' .. tostring(u and u.s.v))
end
