local function try(name) local ok, err = pcall(require, name); print(name .. ' -> ' .. tostring(ok) .. ' ' .. tostring(err)) end
try('../evil')
try('a..b')
try('bytecode')
try('ffi')
try('mimgui')
try('samp.events')
try('lib.samp.events')
try('lfs')
