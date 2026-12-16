-- Cinder Slime AI: hops toward the Hero when within aggro range and lunges up close.

local hop_cooldown = 0.0
local stunned = false
local attack_timer = 0.0

function on_create()
  hop_cooldown = 0.25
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
  local dist_sq = dx * dx + dy * dy

  hop_cooldown = hop_cooldown - dt
  attack_timer = attack_timer - dt

  if dist_sq > 360.0 * 360.0 then
    engine.set_velocity(entity_id, 0.0, 0.0)
    return
  end

  local dist = math.sqrt(dist_sq)
  if dist < 1.0 then
    dist = 1.0
  end
  local nx = dx / dist
  local ny = dy / dist

  if dist < 52.0 and attack_timer <= 0.0 then
    attack_timer = 1.3
    engine.play_anim(entity_id, "slime_attack", true)
    engine.set_velocity(entity_id, nx * 185.0, ny * 185.0)
  elseif hop_cooldown <= 0.0 then
    hop_cooldown = 0.75
    engine.play_anim(entity_id, "slime_hop", false)
    engine.set_velocity(entity_id, nx * 155.0, ny * 155.0)
  end
end
