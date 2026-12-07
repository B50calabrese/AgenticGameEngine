function on_create()
  engine.log("Showcase Hero WASD controls ready!")
end

function on_update()
  local spd = 220 * dt
  if engine.is_key_pressed(engine.KEY_W) then engine.move(entity_id, 0, spd) end
  if engine.is_key_pressed(engine.KEY_S) then engine.move(entity_id, 0, -spd) end
  if engine.is_key_pressed(engine.KEY_A) then engine.move(entity_id, -spd, 0) end
  if engine.is_key_pressed(engine.KEY_D) then engine.move(entity_id, spd, 0) end
end
