-- Iron Sentinel AI: armored knight advancing steadily with telegraphed ground slams.

local stunned = false
local slam_cd = 0.0

function on_create()
  engine.on_self("stun", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.after(1.1, function()
      stunned = false
    end)
  end)
  engine.on_self("dying", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.play_anim(entity_id, "sentinel_death", true)
  end)
end

function on_update(dt)
  if stunned then
    return
  end
  local hero = engine.find_entity("Hero")
  if hero == nil then
    return
  end

  local sx, sy = engine.get_position(entity_id)
  local hx, hy = engine.get_position(hero)
  local dx = hx - sx
  local dy = hy - sy
  local dist = math.sqrt(dx * dx + dy * dy)
  slam_cd = slam_cd - dt

  if dist > 260.0 or dist < 1.0 then
    engine.set_velocity(entity_id, 0.0, 0.0)
    return
  end

  local nx = dx / dist
  local ny = dy / dist

  if dist < 64.0 and slam_cd <= 0.0 then
    slam_cd = 1.9
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.play_anim(entity_id, "sentinel_slam", true)
    engine.play_sfx("sfx/ember_hit.wav", 0.55)
  elseif slam_cd <= 1.2 then
    engine.play_anim(entity_id, "sentinel_walk", false)
    engine.set_velocity(entity_id, nx * 58.0, ny * 58.0)
  end
end
