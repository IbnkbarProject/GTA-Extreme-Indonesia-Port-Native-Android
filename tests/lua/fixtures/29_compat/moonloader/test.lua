local keys = require 'lib.moonloader'
local b = require 'bit'
assert(b == bit and b.tobit(0xffffffff)==-1 and b.band(0x1f,0xf,7)==7)
assert(b.rshift(-1,24)==255 and b.arshift(-1,24)==-1 and b.lshift(1,31)==-2147483648)
assert(b.rol(8,32)==8 and b.ror(1,1)==-2147483648 and b.bnot(0)==-1)
assert(b.tohex(b.bswap(0x12ab34cd),-8)=='CD34AB12' and b.tohex(1,0)=='')
assert(b.bxor(3,1)==2 and b.bor(0xf,0xf0)==255 and not pcall(b.tobit,0.5))
local mem = require 'lib.memory'
assert(mem.setint32(0xB7CE50,-2))
assert(mem.getint32(0xB7CE50)==-2 and mem.getuint32(0xB7CE50)==4294967294)
assert(mem.getuint8(0x1000)==nil and not mem.setuint16(0x1000,1))
assert(keys.VK_SPACE==32 and require('lib.vkeys')==require('vkeys'))
assert(require('lib.inicfg')==require('inicfg'))
local vector = require 'vector3d'
assert((vector(1,2,3)+vector(2,2,-3)):length() == 5)
assert((vector(3,0,0):normalize()*5).x == 5)
script_authors('Tester','B')
script_version_number(5)
assert(thisScript().authors[2]=='B' and thisScript().version_num==5)
assert(thisScript().filename=='test.lua')
local imgui = require 'mimgui'
local show = imgui.new.bool(true)
local level = imgui.new.int(7)
local scale = imgui.new.float(4.5)
imgui.OnInitialize(function() level[0]=6 end)
assert(level.v==6 and scale[0]==4.5)
imgui.OnFrame(function() return show[0] end, function(frame)
  imgui.Begin('Compatibility',show)
  imgui.Text('Hello %d',level[0])
  imgui.SliderInt('Level',level,0,10)
  imgui.End()
end)
local frames=0
function onD3DPresent()
  frames=frames+1
  if frames==3 then print('present called') end
end
function main()
  lua_thread.create(function(a,b,c) assert(a==6 and b==nil and c=='ok'); print('args ok') end,6,nil,'ok')
  wait(-1)
  print('unexpected resume')
end
