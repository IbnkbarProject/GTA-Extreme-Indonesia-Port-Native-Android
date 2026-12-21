function main()
  local t = gtaind.addButton('LAMPU', 0.1, 0.5, 0.1, 0.1, true)
  local h = gtaind.addButton('HIDE', 0.3, 0.5, 0.1, 0.1)
  local hidden = false
  while true do
    wait(0)
    print('toggle ' .. tostring(gtaind.getButtonToggle(t)))
    if gtaind.isButtonHeld(h) and not hidden then gtaind.setButtonVisible(h, false); hidden = true end
    if gtaind.wasButtonReleased(h) then print('hide released') end
  end
end
