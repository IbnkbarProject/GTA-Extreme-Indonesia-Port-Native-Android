function main()
  local a = renderLoadTextureFromFile('resource/a.png')
  local b = renderLoadTextureFromFile('resource/b.png')
  local c = renderLoadTextureFromFile('resource/c.png')
  print('third ' .. tostring(c))
  renderReleaseTexture(a)
  local d = renderLoadTextureFromFile('resource/c.png')
  print('after release ' .. tostring(d ~= nil))
  while true do wait(0) end
end
