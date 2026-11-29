-- patrol_enemy.lua
-- Horizontal patrol using math.sin(t) + engine.set_position.

local t = 0.0
local base_x = nil
local base_y = nil
local amplitude = 80.0
local freq = 2.0

function on_update(entity_id, dt)
    if base_x == nil then
        base_x, base_y = engine.get_position(entity_id)
    end
    t = t + dt
    local x = base_x + math.sin(t * freq) * amplitude
    engine.set_position(entity_id, x, base_y)
end
