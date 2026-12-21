local ui = require 'gtaind.ui'
function main()
  local on, value, sel, clicks = false, 0, 1, 0
  while true do
    wait(0)
    ui.begin('MENU', 100, 100, 400)
    if ui.button('OK') then clicks = clicks + 1 end
    on = ui.checkbox('Lampu', on)
    value = ui.slider('Speed', value, 0, 10, 1)
    sel = ui.menu({'Satu', 'Dua', 'Tiga'}, sel)
    ui.finish()
    print(string.format('state %d %s %d %d', clicks, tostring(on), value, sel))
  end
end
