-- Entity 1: Cyan Orbiter (runs in its own isolated _ENV)
angle = 0.0
direction = 1.0
speed = 2.0
radius = 95.0
center_x = 270.0
center_y = 290.0

function on_create()
  engine.on("pulse_triggered", function(payload)
    direction = -direction
    engine.emit("orbiter_flipped", "dir=" .. tostring(direction))
  end)
end

function on_update()
  local mult = engine.is_action_pressed("boost") and 2.5 or 1.0
  angle = angle + dt * speed * mult * direction
  local x = center_x + math.cos(angle) * radius
  local y = center_y + math.sin(angle) * radius
  engine.set_position(entity_id, x, y)
end
