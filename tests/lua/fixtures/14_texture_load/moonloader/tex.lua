function main()
  local t = renderLoadTextureFromFile('resource/logo.png')
  local w, h = renderGetTextureSize(t)
  print('size ' .. w .. 'x' .. h)
  local t2 = renderLoadTextureFromFile(getWorkingDirectory() .. '\\resource\\logo.png')
  print('pc path ' .. tostring(t2 ~= nil))
  local t3 = renderLoadTextureFromFile('big.png')
  local w3, h3 = renderGetTextureSize(t3)
  print('big ' .. w3 .. 'x' .. h3)
  for _, p in ipairs({'../x.png', 'other/logo.png', 'resource/logo.jpg', '/abs/logo.png', 'resource/../logo.png', 'resource/../../outside.png', 'resource/real.jpg'}) do
    local ok = pcall(renderLoadTextureFromFile, p)
    print('path ' .. p .. ' ' .. tostring(ok))
  end
  print('notpng ' .. tostring(renderLoadTextureFromFile('resource/fake.png')))
  renderReleaseTexture(t2)
  local n = 0
  while true do wait(0) n = n + 1 if n < 3 then renderDrawTexture(t, 0, 0, 64, 32, 45, 0xFFFFFFFF) end end
end
