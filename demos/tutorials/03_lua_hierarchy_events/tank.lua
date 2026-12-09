-- Root Tank script (isolated _ENV)
speed = 210.0

function on_create()
  engine.on_self("hit", function(payload, target)
    engine.emit("route_step", "Tank[CONSUMED dmg=" .. payload .. "]")
    return true -- Consume bubbled hit at root Tank!
  end)
end

function on_update(dt)
  local dx = 0.0
  local dy = 0.0
  if engine.is_action_pressed("move_left") then dx = dx - 1.0 end
  if engine.is_action_pressed("move_right") then dx = dx + 1.0 end
  if engine.is_action_pressed("move_up") then dy = dy + 1.0 end
  if engine.is_action_pressed("move_down") then dy = dy - 1.0 end
  if dx ~= 0.0 or dy ~= 0.0 then
    engine.move(entity_id, dx * speed * dt, dy * speed * dt)
  end
end
