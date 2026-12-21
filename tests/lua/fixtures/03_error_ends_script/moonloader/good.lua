function main()
  local f = renderCreateFont('Arial', 20, 0)
  gtaind.addButton('GOOD', 0.5, 0.5, 0.1, 0.1)
  while true do wait(0) renderFontDrawText(f, 'alive', 10, 10, 0xFFFFFFFF) end
end
