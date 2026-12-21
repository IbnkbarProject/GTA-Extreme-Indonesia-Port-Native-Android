function main()
  local b = gtaind.addButton('GAS', 0.5, 0.5, 0.1, 0.1)
  while true do wait(0) if gtaind.wasButtonReleased(b) then print('released by suspend') end end
end
