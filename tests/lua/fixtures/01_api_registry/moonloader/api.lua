local sup, none, bad = 0, 0, {}
local modules = {main=1, inicfg=1, imgui=1, ['gtaind.ui']=1, mimgui=1, ffi=1, ['samp.events']=1, lfs=1, vkeys=1}
modules.moonloader, modules.vector3d, modules.bit = 1, 1, 1
modules.os = 1
for name, kind in pairs(_host_api) do
  if not modules[name] and not name:match('^on%u') then
    local v = _G
    for part in name:gmatch('[^%.]+') do v = v and v[part] end
    if kind == 'none' then
      if name == 'io' or name == 'os' then
        local ok, err = pcall(function() return v.open end)
        if ok or not tostring(err):find('not available on Android') then bad[#bad+1] = name end
      else
        local ok, err = pcall(v)
        if ok or not tostring(err):find('unsupported: ' .. name) then bad[#bad+1] = name end
      end
      none = none + 1
    else
      if type(v) ~= 'function' then bad[#bad+1] = name end
      sup = sup + 1
    end
  end
end
print('registry bad=' .. #bad .. ' ' .. table.concat(bad, ','))
print('vk ' .. VK_A .. ' ' .. require('vkeys').id_to_name(65) .. ' ' .. require('vkeys').name_to_id('f5'))
local w, h = getScreenResolution()
local gx, gy = convertWindowScreenCoordsToGameScreenCoords(w, h)
local px, py = convertGameScreenCoordsToWindowScreenCoords(320, 224)
print(string.format('screen %dx%d game %d %d back %d %d', w, h, gx, gy, px, py))
print('samp ' .. tostring(isSampLoaded()) .. tostring(isSampfuncsLoaded()) .. tostring(isSampAvailable()) .. ' cleo ' .. tostring(isCleoLoaded()))
print('mem ' .. tostring(memory.read(0xB7CE50, 4)) .. ' ' .. tostring(readMemory(0x1000, 4)))
writeMemory(0xB7CE50, 4, 99)
print('mem2 ' .. memory.read(0xB7CE50, 4) .. ' module ' .. tostring(require('memory') == memory))
print(string.format('dist %.1f %.1f', getDistanceBetweenCoords2d(0,0,3,4), getDistanceBetweenCoords3d(0,0,0,2,3,6)))
print('wd ' .. tostring(getWorkingDirectory():find('moonloader$') ~= nil))
