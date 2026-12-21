local function sample(mode)
    local t = setmetatable({}, {__mode=mode})
    t[{}] = {}
    collectgarbage('collect')
    return next(t) == nil
end
assert(sample('k') and sample('v') and sample('kv') and sample('vk'))
assert(not sample('') and not sample('x') and not sample('x\0kv'))
assert(sample('k\0'))
print('weak tables OK')
