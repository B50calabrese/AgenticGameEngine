-- platformer_hero.lua
-- Showcase 2-level platformer hero controller.

local speed = 220.0
local jump_speed = 380.0
local gravity = 980.0
local vy = 0.0
local grounded = false
local state = "playing"

function on_update()
    if state ~= "playing" then
        return
    end

    local x, y = engine.get_position(entity_id)
    local vx = 0.0

    if engine.is_key_pressed(engine.KEY_A) then
        vx = -speed
    end
    if engine.is_key_pressed(engine.KEY_D) then
        vx = speed
    end

    if engine.is_key_pressed(engine.KEY_SPACE) and grounded then
        vy = jump_speed
        grounded = false
    end

    vy = vy - gravity * dt
    x = x + vx * dt
    y = y + vy * dt

    -- Simple floor clamp at y = -200
    if y <= -200.0 then
        y = -200.0
        vy = 0.0
        grounded = true
    end

    engine.set_position(entity_id, x, y)

    -- Check enemy collision
    local enemy_id = engine.find_entity("SlimeEnemy")
    if enemy_id and engine.is_colliding(entity_id, enemy_id) then
        engine.play_sfx("sfx/hit.wav")
        state = "lost"
        return
    end

    -- Check second enemy if present (level 2)
    local enemy2_id = engine.find_entity("SlimeEnemy2")
    if enemy2_id and engine.is_colliding(entity_id, enemy2_id) then
        engine.play_sfx("sfx/hit.wav")
        state = "lost"
        return
    end

    -- Check goal collision
    local goal_id = engine.find_entity("GoalGem")
    if goal_id and engine.is_colliding(entity_id, goal_id) then
        engine.play_sfx("sfx/pickup.wav")
        state = "won"
        if engine.load_scene then
            engine.load_scene("demos/games/showcase_game/scenes/level2.scene")
        end
    end
end
