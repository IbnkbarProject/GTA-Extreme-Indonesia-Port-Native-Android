function main()
  local f = renderCreateFont('Arial', 16, 0)
  _G.fontA = f
  local fonts = 1
  for i = 1, 10 do if renderCreateFont('Arial', 16, 0) then fonts = fonts + 1 end end
  print('fonts ' .. fonts)
  print('badsize ' .. tostring(renderCreateFont('Arial', 1000, 0)))
  local ok, err = pcall(renderFontDrawText, 12345, 'x', 0, 0, -1)
  print('badhandle ' .. tostring(ok) .. ' ' .. tostring(err))
  while true do
    wait(0)
    for i = 1, 300 do renderDrawBox(i, 0, 1, 1, -1) end
    renderDrawBox(0, 0, -5, 10, -1)
    renderDrawLine(0, 0, 1, 1, 0 / 0, -1)
  end
end
