function main()
  local b = gtaind.addButton('NITRO', 0.8, 0.5, 0.1, 0.1)
  local presses, releases = 0, 0
  while true do
    wait(0)
    if gtaind.wasButtonPressed(b) then presses = presses + 1 end
    if gtaind.wasButtonReleased(b) then releases = releases + 1 end
    if gtaind.isButtonHeld(b) then local x, y = gtaind.getTouch(b); print(string.format('held %.2f %.2f', x, y)) end
    print('count ' .. presses .. ' ' .. releases)
  end
end
