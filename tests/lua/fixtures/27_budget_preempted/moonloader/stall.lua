function main()
  _host_stall(30)
  local n = 0
  for i = 1, 20000 do n = n + i end
  print('stall survived 30')
  while true do wait(0) end
end
