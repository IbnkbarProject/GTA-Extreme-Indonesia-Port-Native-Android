function main()
  local a = gtaind.addButton('A', 0.1, 0.1, 0.1, 0.1)
  local b = gtaind.addButton('B', 0.3, 0.1, 0.1, 0.1)
  local n = 0
  while true do
    wait(0)
    if gtaind.wasButtonReleased(a) then n = n + 1 end
    if gtaind.wasButtonReleased(b) then n = n + 1 end
    print('releases ' .. n)
    if n == 2 and not _G.gone then gtaind.removeButton(b); _G.gone = true end
  end
end
