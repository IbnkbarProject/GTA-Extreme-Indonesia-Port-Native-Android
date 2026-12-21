local imgui = require 'imgui'
local show = imgui.ImBool(true)
local check = imgui.ImBool(false)
local level = imgui.ImInt(3)
local col = imgui.ImFloat3(1, 1, 1)
local frames = 0
function imgui.OnDrawFrame()
  frames = frames + 1
  imgui.SetNextWindowPos(imgui.ImVec2(10, 10))
  imgui.Begin('Demo', show)
  imgui.Text('Halo %d', 5)
  if imgui.BeginTabBar('tabs') then
    if imgui.BeginTabItem('Satu') then imgui.Checkbox('Cek', check) imgui.EndTabItem() end
    if imgui.BeginTabItem('Dua') then imgui.SliderInt('Level', level, 0, 5) imgui.EndTabItem() end
    imgui.EndTabBar()
  end
  imgui.ColorEdit3('Warna', col)
  imgui.End()
  if frames == 3 then print('frames ok') end
end
function main()
  imgui.Process = true
  wait(100)
  local ok, err = pcall(function() return imgui.InputText end)
  print('missing ' .. tostring(ok) .. ' ' .. tostring(err))
  imgui.Process = false
end
