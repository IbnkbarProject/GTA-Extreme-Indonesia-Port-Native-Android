local f = renderCreateFont('Tahoma', 20, 0)
print('len ' .. renderGetFontDrawTextLength(f, 'abcd') .. ' height ' .. renderGetFontDrawHeight(f))
renderReleaseFont(f)
print('released ' .. tostring(pcall(renderGetFontDrawHeight, f)))
