local ui = require 'gtaind.ui'
function main()
  local n = 0
  while true do
    wait(0)
    n = n + 1
    if n <= 5 then
      ui.begin('IDLE', 100, 100, 300)
      ui.label('sebentar')
      ui.finish()
    end
  end
end
