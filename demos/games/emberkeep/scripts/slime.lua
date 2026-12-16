-- Cinder Slime AI: hops smoothly toward the Hero using A* navigation waypoints.

local hop_phase = 0.0
local stunned = false
local attack_timer = 0.0
local lunge_timer = 0.0

function on_create()
  hop_phase = 0.0
  engine.on_self("stun", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.after(1.4, function()
      stunned = false
    end)
  end)
  engine.on_self("dying", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.play_anim(entity_id, "slime_death", true)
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
  local raw_dist = math.sqrt(dx * dx + dy * dy)
  local dist = hero_dist or raw_dist

  hop_phase = (hop_phase + dt * 5.2) % (2.0 * math.pi)
  attack_timer = attack_timer - dt

  if dist > 480.0 or raw_dist < 1.0 then
    engine.set_velocity(entity_id, 0.0, 0.0)
    return
  end

  local nx = nav_dir_x or (dx / raw_dist)
  local ny = nav_dir_y or (dy / raw_dist)

  if dist < 52.0 and attack_timer <= 0.0 then
    attack_timer = 1.3
    lunge_timer = 0.28
    engine.play_anim(entity_id, "slime_attack", true)
    engine.set_velocity(entity_id, nx * 185.0, ny * 185.0)
  elseif lunge_timer > 0.0 then
    lunge_timer = lunge_timer - dt
    engine.set_velocity(entity_id, nx * 185.0, ny * 185.0)
  else
    local speed = 75.0 + 65.0 * math.max(0.0, math.sin(hop_phase))
    engine.play_anim(entity_id, "slime_hop", false)
    engine.set_velocity(entity_id, nx * speed, ny * speed)
  end
end
