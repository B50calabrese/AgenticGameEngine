-- Ash Stalker AI: stalks from the dark and dashes to ambush; recoils briefly in bright flare.

local stunned = false
local strafe_sign = 1.0
local atk_cd = 0.0

function on_create()
  engine.on_self("stun", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.after(1.6, function()
      stunned = false
    end)
  end)
  engine.on_self("dying", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.play_anim(entity_id, "stalker_death", true)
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
  atk_cd = atk_cd - dt

  if dist > 460.0 or raw_dist < 1.0 then
    engine.set_velocity(entity_id, 0.0, 0.0)
    return
  end

  local nx = nav_dir_x or (dx / raw_dist)
  local ny = nav_dir_y or (dy / raw_dist)

  if dist < 58.0 and atk_cd <= 0.0 then
    atk_cd = 1.15
    strafe_sign = -strafe_sign
    engine.play_anim(entity_id, "stalker_attack", true)
    engine.set_velocity(entity_id, nx * 185.0, ny * 185.0)
  elseif dist < 110.0 and has_nav_path ~= 1 then
    engine.play_anim(entity_id, "stalker_walk", false)
    -- Flank laterally at mid range when unobstructed
    local fx = (nx * 0.65 - ny * 0.55 * strafe_sign) * 130.0
    local fy = (ny * 0.65 + nx * 0.55 * strafe_sign) * 130.0
    engine.set_velocity(entity_id, fx, fy)
  else
    engine.play_anim(entity_id, "stalker_walk", false)
    engine.set_velocity(entity_id, nx * 125.0, ny * 125.0)
  end
end
