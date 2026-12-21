-- GTA IND EOL. Loaded in each script VM before bootstrap. Generate moon_ui_lua.inc
-- with port/android/tools/gen_moon_ui.py --write. Host tests check the two match.
-- Includes key constants, Lua compatibility helpers, touch widgets and the
-- experimental ImGui subset enabled by the launcher switch.

function _moon_vkeys()
  local v = {
    VK_LBUTTON = 1, VK_RBUTTON = 2, VK_CANCEL = 3, VK_MBUTTON = 4, VK_BACK = 8, VK_TAB = 9, VK_RETURN = 13,
    VK_SHIFT = 16, VK_CONTROL = 17, VK_MENU = 18, VK_PAUSE = 19, VK_CAPITAL = 20, VK_ESCAPE = 27, VK_SPACE = 32,
    VK_PRIOR = 33, VK_NEXT = 34, VK_END = 35, VK_HOME = 36, VK_LEFT = 37, VK_UP = 38, VK_RIGHT = 39, VK_DOWN = 40,
    VK_INSERT = 45, VK_DELETE = 46, VK_MULTIPLY = 106, VK_ADD = 107, VK_SUBTRACT = 109, VK_DECIMAL = 110,
    VK_DIVIDE = 111, VK_LSHIFT = 160, VK_RSHIFT = 161, VK_LCONTROL = 162, VK_RCONTROL = 163, VK_LMENU = 164,
    VK_RMENU = 165, VK_OEM_PLUS = 187, VK_OEM_COMMA = 188, VK_OEM_MINUS = 189, VK_OEM_PERIOD = 190
  }
  for i = 0, 9 do v['VK_' .. i] = 48 + i; v['VK_NUMPAD' .. i] = 96 + i end
  for i = 0, 25 do local c = string.char(65 + i); v['VK_' .. c] = 65 + i end
  for i = 1, 12 do v['VK_F' .. i] = 111 + i end
  local names = {}
  for k, id in pairs(v) do if not names[id] or #k < #names[id] then names[id] = k end end
  v.id_to_name = function(id) local n = names[id]; return n and n:sub(4) end
  v.name_to_id = function(name, _) local id = v['VK_' .. tostring(name):upper()]; return id end
  return v
end

function _moon_ui()
  local ui = {}
  local theme = { bg = 0xD0101418, title = 0xF0202830, row = 0xFF2A333C, accent = 0xFFE8A234, text = 0xFFF0F0F0,
                  dim = 0xFF9AA3AD, track = 0xFF3A444E }
  ui.theme = theme
  local windows = {}   -- title -> {area, x, y, w, h, last, ...}
  local win = nil      -- the window between begin and finish
  local font, fontSize

  local function inside(x, y, rx, ry, rw, rh) return x and y and x >= rx and x < rx + rw and y >= ry and y < ry + rh end

  -- a window that has not been begun for 200 ms gives its touch area up (hidden: no finger is claimed for it)
  lua_thread.create(function()
    while true do
      wait(100)
      local t = getGameTimer()
      for _, w in pairs(windows) do
        if w.area and w.shown and t - w.last > 200 then gtaind.setButtonVisible(w.area, false); w.shown = false end
      end
    end
  end)

  function ui.rowHeight() local _, sh = getScreenResolution(); return math.floor(sh / 16) end

  -- the window at x, y (pixels), w wide; its rows follow until ui.finish
  function ui.begin(title, x, y, w)
    local sw, sh = getScreenResolution()
    local size = math.floor(sh / 36)
    if not font or fontSize ~= size then
      if font then renderReleaseFont(font) end
      font, fontSize = renderCreateFont('Arial', size, FCR_SHADOW), size
    end
    local s = windows[title]
    if not s then s = { h = ui.rowHeight(), was = false }; windows[title] = s end
    s.x, s.y, s.w, s.last = x, y, w, getGameTimer()
    if s.area and not s.shown then gtaind.setButtonVisible(s.area, true) end
    s.shown = true
    -- the finger: where it is (from the area), where it went down, whether it went up this frame
    local held = s.area and gtaind.isButtonHeld(s.area)
    local fx, fy
    if held then
      local ax, ay = gtaind.getTouch(s.area)
      if ax then fx, fy = x + ax * w, y + ay * s.h end
    end
    s.pressed = s.area and gtaind.wasButtonPressed(s.area) or false
    s.released = s.area and gtaind.wasButtonReleased(s.area) or false
    if s.pressed and fx then s.downX, s.downY = fx, fy end
    if fx then s.lastX, s.lastY = fx, fy end
    s.held = held
    win = { s = s, title = title, x = x, y = y, w = w, cy = y + ui.rowHeight(), ops = {} }
    return true
  end

  local function op(f) win.ops[#win.ops + 1] = f end
  local function nextRow(h) local r = win.cy; win.cy = win.cy + (h or ui.rowHeight()); return r end
  -- a click: the finger went down and came up inside the same rectangle
  local function clicked(rx, ry, rw, rh)
    local s = win.s
    return s.released and inside(s.downX, s.downY, rx, ry, rw, rh) and inside(s.lastX, s.lastY, rx, ry, rw, rh)
  end
  local function label(text, x, y, color, align)
    op(function() renderFontDrawText(font, text, x, y, color or theme.text, align or ALIGN_LEFT) end)
  end

  function ui.label(text)
    local y = nextRow()
    label(tostring(text), win.x + 12, y + ui.rowHeight() * 0.25, theme.dim)
  end

  function ui.separator()
    local y = nextRow(math.floor(ui.rowHeight() / 3))
    local x, w = win.x, win.w
    op(function() renderDrawLine(x + 8, y + 4, x + w - 8, y + 4, 2, theme.track) end)
  end

  function ui.button(text)
    local h = ui.rowHeight()
    local y = nextRow()
    local x, w = win.x + 8, win.w - 16
    local down = win.s.held and inside(win.s.downX, win.s.downY, x, y, w, h - 4)
    op(function()
      renderDrawBox(x, y + 2, w, h - 4, down and theme.accent or theme.row)
      renderFontDrawText(font, tostring(text), x + w / 2, y + h * 0.25, down and 0xFF101418 or theme.text, ALIGN_CENTER)
    end)
    return clicked(x, y, w, h - 4)
  end

  function ui.checkbox(text, value)
    local h = ui.rowHeight()
    local y = nextRow()
    local x, w = win.x + 8, win.w - 16
    if clicked(x, y, w, h) then value = not value end
    local on = value
    op(function()
      renderDrawBoxWithBorder(x + 4, y + h * 0.2, h * 0.6, h * 0.6, on and theme.accent or theme.bg, 2, theme.accent)
      renderFontDrawText(font, tostring(text), x + h, y + h * 0.25, theme.text)
    end)
    return value
  end

  -- a value from lo to hi (step: rounded to it); dragging a finger that went down on the track moves it
  function ui.slider(text, value, lo, hi, step)
    local h = ui.rowHeight()
    local y = nextRow(h * 1.5)
    local x, w = win.x + 16, win.w - 32
    local s = win.s
    if s.held and inside(s.downX, s.downY, x - 8, y, w + 16, h * 1.5) and s.lastX then
      local t = math.max(0, math.min(1, (s.lastX - x) / w))
      value = lo + (hi - lo) * t
      if step and step > 0 then value = lo + math.floor((value - lo) / step + 0.5) * step end
    end
    value = math.max(lo, math.min(hi, value))
    local t = hi > lo and (value - lo) / (hi - lo) or 0
    local shown = (step and step >= 1) and string.format('%d', value) or string.format('%.2f', value)
    op(function()
      renderFontDrawText(font, tostring(text) .. ': ' .. shown, x, y, theme.text)
      renderDrawBox(x, y + h * 0.9, w, h * 0.15, theme.track)
      renderDrawBox(x, y + h * 0.9, w * t, h * 0.15, theme.accent)
      renderDrawBox(x + w * t - h * 0.2, y + h * 0.75, h * 0.4, h * 0.45, theme.accent)
    end)
    return value
  end

  -- one row per item; returns the index tapped (else selected)
  function ui.menu(items, selected)
    local h = ui.rowHeight()
    for i, item in ipairs(items) do
      local y = nextRow()
      local x, w = win.x + 8, win.w - 16
      if clicked(x, y, w, h) then selected = i end
      local on = i == selected
      op(function()
        renderDrawBox(x, y + 2, w, h - 4, on and theme.accent or theme.row)
        renderFontDrawText(font, tostring(item), x + 12, y + h * 0.25, on and 0xFF101418 or theme.text)
      end)
    end
    return selected
  end

  -- a row of chips (tabs); returns the index tapped (else selected)
  function ui.tabs(labels, selected)
    local h = ui.rowHeight()
    local y = nextRow()
    local n = #labels
    local cw = n > 0 and (win.w - 16) / n or 0
    for i, text in ipairs(labels) do
      local x = win.x + 8 + (i - 1) * cw
      if clicked(x, y, cw - 4, h) then selected = i end
      local on = i == selected
      op(function()
        renderDrawBox(x, y + 2, cw - 4, h - 4, on and theme.accent or theme.row)
        renderFontDrawText(font, tostring(text), x + (cw - 4) / 2, y + h * 0.25, on and 0xFF101418 or theme.text, ALIGN_CENTER)
      end)
    end
    return selected
  end

  -- draws the window (background, title, rows in order) and fits its touch area to it
  function ui.finish()
    local w, s = win, win.s
    local h = w.cy - w.y + 8
    renderDrawBox(w.x, w.y, w.w, h, theme.bg)
    renderDrawBox(w.x, w.y, w.w, ui.rowHeight(), theme.title)
    renderFontDrawText(font, w.title, w.x + 12, w.y + ui.rowHeight() * 0.25, theme.accent)
    for _, f in ipairs(w.ops) do f() end
    local sw, sh = getScreenResolution()
    if not s.area then
      s.area = gtaind.addArea(w.x / sw, w.y / sh, w.w / sw, h / sh)
    elseif s.h ~= h or s.ax ~= w.x or s.ay ~= w.y or s.aw ~= w.w then
      gtaind.setButtonPosition(s.area, w.x / sw, w.y / sh)
      gtaind.setButtonSize(s.area, w.w / sw, h / sh)
    end
    s.h, s.ax, s.ay, s.aw = h, w.x, w.y, w.w
    win = nil
  end

  -- the window goes now (its touch area too)
  function ui.close(title)
    local s = windows[title]
    if s and s.area then gtaind.removeButton(s.area) end
    windows[title] = nil
  end

  return ui
end

-- Common pure-Lua entry points. No external VM, raw pointers or FFI.
function _moon_present()
  while type(onD3DPresent) == 'function' do onD3DPresent(); wait(0) end
end

function _moon_compat(loaded)
  loaded.bit=bit
  local function integer_access(width, signed)
    local modulus = 2^(8*width)
    return function(address)
      local n=memory.read(address,width)
      if n and signed and n>=modulus/2 then return n-modulus end
      return n
    end
  end
  for _,width in ipairs({1,2,4}) do
    local suffix=tostring(width*8)
    memory['getint'..suffix]=integer_access(width,true)
    memory['getuint'..suffix]=integer_access(width,false)
    local function write(address,value) return memory.write(address,width,value) end
    memory['setint'..suffix]=write
    memory['setuint'..suffix]=write
  end
  local create = lua_thread.create
  function lua_thread.create(f, ...)
    assert(type(f)=='function', 'thread function required')
    local args,n = {...},select('#',...)
    return create(function() f(unpack(args,1,n)) end)
  end
  local vec = {}
  vec.__index = vec
  local function vector(x,y,z)
    return setmetatable({x=x or 0,y=y or 0,z=z or 0},vec)
  end
  function vec.__add(a,b) return vector(a.x+b.x,a.y+b.y,a.z+b.z) end
  function vec.__sub(a,b) return vector(a.x-b.x,a.y-b.y,a.z-b.z) end
  function vec.__unm(a) return vector(-a.x,-a.y,-a.z) end
  function vec.__mul(a,s)
    if type(a)=='number' then a,s=s,a end
    return vector(a.x*s,a.y*s,a.z*s)
  end
  function vec.__div(a,s) return a*(1/s) end
  function vec:dot(b) return self.x*b.x+self.y*b.y+self.z*b.z end
  function vec:length() return math.sqrt(self:dot(self)) end
  function vec:get() return self.x,self.y,self.z end
  function vec:normalize()
    local n=self:length()
    if n>0 then self.x,self.y,self.z=self.x/n,self.y/n,self.z/n end
    return self
  end
  loaded.vector3d=vector
end

-- EXPERIMENTAL: a small part of the ImGui API over gtaind.ui (no text input or FFI)
function _moon_imgui(ui)
  local imgui = { Process = false }
  local api = {}
  local nextPos, nextSize
  local current
  local tabbar
  local presets = { {1, 1, 1}, {0.91, 0.64, 0.2}, {0.9, 0.2, 0.2}, {0.2, 0.8, 0.3}, {0.2, 0.5, 0.95},
                    {0.95, 0.85, 0.2}, {0.7, 0.3, 0.9}, {0, 0, 0} }
  local function ref(kind) return function(v) return { v = v, kind = kind } end end
  api.ImBool, api.ImInt, api.ImFloat = ref('bool'), ref('int'), ref('float')
  -- mimgui scalar references use zero-based indexing. Keep .v and [0] in sync.
  local function scalar(initial)
    return setmetatable({v=initial}, {
      __index=function(t,k) if k==0 then return t.v end end,
      __newindex=function(t,k,v)
        if k~=0 then error('mimgui scalar needs index 0',2) end
        rawset(t,'v',v)
      end
    })
  end
  api.new={bool=function(v) return scalar(not not v) end,
           int=function(v) return scalar(math.floor(v or 0)) end,
           float=function(v) return scalar(v or 0) end}
  function api.OnInitialize(f)
    assert(type(f)=='function','initialization function required')
    f()
  end
  function api.OnFrame(visible,draw)
    assert(type(visible)=='function' and type(draw)=='function','OnFrame requires two functions')
    local frame={HideCursor=false}
    lua_thread.create(function()
      while true do
        wait(0)
        if visible() then draw(frame) end
      end
    end)
    return frame
  end
  function api.ImFloat3(r, g, b) return { v = { r or 0, g or 0, b or 0 }, kind = 'float3' } end
  function api.ImVec2(x, y) return { x = x or 0, y = y or 0 } end
  function api.ImVec4(x, y, z, w) return { x = x or 0, y = y or 0, z = z or 0, w = w or 0 } end
  function api.SetNextWindowPos(p) nextPos = p end
  function api.SetNextWindowSize(s) nextSize = s end
  function api.Begin(title, open)
    if open and open.v == false then return false end
    local sw, sh = getScreenResolution()
    local x = nextPos and nextPos.x or sw * 0.05
    local y = nextPos and nextPos.y or sh * 0.15
    local w = nextSize and nextSize.x or sw * 0.35
    nextPos, nextSize = nil, nil
    current = title
    ui.begin(tostring(title), x, y, w)
    return true
  end
  function api.End() ui.finish(); current = nil end
  function api.Text(fmt, ...) ui.label(select('#', ...) > 0 and string.format(fmt, ...) or tostring(fmt)) end
  api.TextUnformatted = function(t) ui.label(tostring(t)) end
  function api.Button(label) return ui.button(label) end
  function api.Checkbox(label, b)
    local v = ui.checkbox(label, b.v)
    if v ~= b.v then b.v = v; return true end
    return false
  end
  local function slider(label, r, lo, hi, step)
    local v = ui.slider(label, r.v, lo, hi, step)
    if v ~= r.v then r.v = v; return true end
    return false
  end
  function api.SliderInt(label, r, lo, hi) return slider(label, r, lo, hi, 1) end
  function api.SliderFloat(label, r, lo, hi) return slider(label, r, lo, hi, nil) end
  function api.Separator() ui.separator() end
  function api.Spacing() ui.separator() end
  function api.SameLine() end  -- rows only: everything stacks (documented)
  -- tabs: the labels are collected on the first frame, the row is drawn from the second
  function api.BeginTabBar(id)
    tabbar = tabbar or {}
    local t = tabbar[id] or { labels = {}, selected = 1, seen = {} }
    tabbar[id] = t
    t.count = 0
    if #t.labels > 0 then t.selected = ui.tabs(t.labels, t.selected) end
    tabbar.current = t
    return true
  end
  function api.BeginTabItem(label)
    local t = tabbar.current
    t.count = t.count + 1
    if not t.seen[label] then t.seen[label] = true; t.labels[#t.labels + 1] = label end
    return t.labels[t.selected] == label
  end
  function api.EndTabItem() end
  function api.EndTabBar() if tabbar then tabbar.current = nil end end
  -- a colour from eight presets: each tap takes the next
  function api.ColorEdit3(label, c)
    local idx = 1
    for i, p in ipairs(presets) do
      if math.abs(p[1] - c.v[1]) < 0.02 and math.abs(p[2] - c.v[2]) < 0.02 and math.abs(p[3] - c.v[3]) < 0.02 then idx = i end
    end
    if ui.button(label .. string.format(' (%d, %d, %d)', c.v[1] * 255, c.v[2] * 255, c.v[3] * 255)) then
      local p = presets[idx % #presets + 1]
      c.v = { p[1], p[2], p[3] }
      return true
    end
    return false
  end
  for k, f in pairs(api) do imgui[k] = f end
  -- what the subset does not have stops the script with its name, never a silent nil
  setmetatable(imgui, { __index = function(_, k)
    error('imgui.' .. tostring(k) .. ' is not in the experimental subset', 2)
  end })
  lua_thread.create(function()
    while true do
      wait(0)
      if rawget(imgui, 'Process') and rawget(imgui, 'OnDrawFrame') then imgui.OnDrawFrame() end
    end
  end)
  return imgui
end
