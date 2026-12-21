function main()
  local f = renderCreateFont('Pricedown', 24, FCR_SHADOW + FCR_BORDER)
  local n = 0
  while true do
    wait(0)
    n = n + 1
    if n <= 3 then
      renderDrawBox(10, 10, 100, 40, 0x80000000)
      renderDrawBoxWithBorder(10, 60, 100, 40, 0xFF202020, 2, 0xFFE8A234)
      renderDrawLine(0, 0, 50, 50, 2, 0xFFFFFFFF)
      renderFontDrawText(f, 'HALO ' .. n, 20, 20, 0xFFFFFFFF)
    end
  end
end
