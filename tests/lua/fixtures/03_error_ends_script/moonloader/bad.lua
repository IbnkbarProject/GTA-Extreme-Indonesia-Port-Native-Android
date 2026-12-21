function main()
  local f = renderCreateFont('Arial', 20, 0)
  gtaind.addButton('BAD', 0.1, 0.1, 0.1, 0.1)
  lua_thread.create(function() while true do wait(0) end end)
  wait(50)
  error('boom here')
end
