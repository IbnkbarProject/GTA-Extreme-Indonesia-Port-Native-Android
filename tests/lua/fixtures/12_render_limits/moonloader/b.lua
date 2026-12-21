function main()
  wait(50)
  local mine = renderCreateFont('Arial', 16, 0)
  local ok, err = pcall(renderFontDrawText, mine + 256, 'steal', 0, 0, -1)
  print('foreign ' .. tostring(ok))
  for h = 1, 8 do
    local ok2 = pcall(renderGetFontDrawHeight, h + (1 * 256))
    if ok2 and h + 256 ~= mine then print('foreign font used ' .. h) end
  end
end
