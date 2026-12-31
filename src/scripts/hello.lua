-- Local state survives across frames. Leave the default camera under user control.
local frames = 0

function Init()
    local width, height = engine.resolution()
    assert(width >= 0 and height >= 0)
    return 1
end

function Update(dt)
    frames = frames + 1
    -- Example: uncomment to move one world unit per second along X.
    -- local x, y, z = engine.camera()
    -- engine.setCamera(x + dt, y, z)
    return 2
end
