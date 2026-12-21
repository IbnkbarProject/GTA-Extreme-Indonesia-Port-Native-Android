local order = {}
function main()
  lua_thread.create(function() wait(50); order[#order+1] = 'b' end)
  order[#order+1] = 'a'
  wait(100)
  order[#order+1] = 'c'
  print('order ' .. table.concat(order))
  local t0 = getGameTimer(); wait(0); print('next frame ' .. tostring(getGameTimer() > t0))
end
