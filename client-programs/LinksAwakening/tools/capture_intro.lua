-- mGBA 0.10: load from Tools > Scripting. Captures stay in this project.
local root = 'C:/uzebox-master/demos/M14Test/default/reference/'
if laCaptureCallback then callbacks:remove(laCaptureCallback) end
emu:reset()
local frame = 0
laCaptureCallback = callbacks:add('frame', function()
    frame = frame + 1
    local keys = 0
    if frame == 120 or frame == 480 then keys = 8 end -- Start
    if frame == 600 then keys = 1 end -- A: empty file
    emu:setKeys(keys)
    if frame == 400 then emu:screenshot(root .. 'title.png') end
    if frame == 580 then emu:screenshot(root .. 'files.png') end
    if frame == 720 then emu:screenshot(root .. 'name.png') end
    if frame == 720 then
        console:log('Captured title, files and name entry.')
        callbacks:remove(laCaptureCallback)
        laCaptureCallback = nil
    end
end)
