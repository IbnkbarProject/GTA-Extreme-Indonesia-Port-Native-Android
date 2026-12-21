local a = require 'util.math'
local b = require 'util.math'
local c = require 'pack'
print('same ' .. tostring(a == b) .. ' add ' .. a.add(2, 3) .. ' pack ' .. c.name .. ' loads ' .. _G.loads)
local ok, err = pcall(require, 'nothere')
print('missing ' .. tostring(ok) .. ' ' .. tostring(err))
