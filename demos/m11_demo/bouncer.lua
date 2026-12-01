-- Entity 2: Orange Bouncer (also defines on_create/on_update/speed without colliding!)
vx = 140.0
vy = 110.0
speed = 1.0
min_x = 420.0
max_x = 610.0
min_y = 170.0
max_y = 410.0

function on_create()
  engine.on("ping_bouncer", function(payload)
    vx = -vx * 1.15
    vy = -vy * 1.15
    if math.abs(vx) > 360.0 then vx = (vx > 0 and 140.0 or -140.0) end
    if math.abs(vy) > 360.0 then vy = (vy > 0 and 110.0 or -110.0) end
  end)
end

function on_update()
  local mult = engine.is_action_pressed("boost") and 2.0 or 1.0
  local x, y = engine.get_position(entity_id)
  x = x + vx * dt * mult
  y = y + vy * dt * mult
  if x < min_x then x = min_x; vx = math.abs(vx) end
  if x > max_x then x = max_x; vx = -math.abs(vx) end
  if y < min_y then y = min_y; vy = math.abs(vy) end
  if y > max_y then y = max_y; vy = -math.abs(vy) end
  engine.set_position(entity_id, x, y)
end
