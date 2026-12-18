-- Hollow Warden Boss AI: 3-phase boss fight with Extinguish EmitDown in Phase 2.

local stunned = false
local attack_cd = 1.0
local phase = 1

function on_create()
  engine.on_self("stun", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.after(0.8, function()
      stunned = false
    end)
  end)

  engine.on_self("enter_phase_2", function()
    if phase < 2 then
      phase = 2
      local braziers = engine.find_entity("BrazierGroup")
      if braziers ~= nil then
        engine.emit_down(braziers, "extinguish", "")
      end
      engine.emit("boss_phase", "2")
      engine.play_sfx("sfx/ember_cast.wav", 0.85)
    end
  end)

  engine.on_self("enter_phase_3", function()
    if phase < 3 then
      phase = 3
      engine.emit("boss_phase", "3")
      engine.play_sfx("sfx/ember_explode.wav", 0.85)
    end
  end)

  engine.on_self("dying", function()
    stunned = true
    engine.set_velocity(entity_id, 0.0, 0.0)
    engine.play_anim(entity_id, "warden_slam", true)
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
  attack_cd = attack_cd - dt

  if raw_dist < 1.0 then
    return
  end

  local nx = nav_dir_x or (dx / raw_dist)
  local ny = nav_dir_y or (dy / raw_dist)
  local move_speed = 64.0
  local cooldown_base = 1.65
  if phase == 2 then
    move_speed = 82.0
    cooldown_base = 1.25
  elseif phase >= 3 then
    move_speed = 104.0
    cooldown_base = 0.88
  end

  if dist < 76.0 and attack_cd <= 0.0 then
    attack_cd = cooldown_base
    engine.set_velocity(entity_id, nx * 25.0, ny * 25.0)
    if phase >= 2 and math.floor(attack_cd * 10) % 2 == 0 then
      engine.play_anim(entity_id, "warden_slam", true)
    else
      engine.play_anim(entity_id, "warden_sweep", true)
    end
  else
    engine.play_anim(entity_id, "warden_walk", false)
    engine.set_velocity(entity_id, nx * move_speed, ny * move_speed)
  end
end
