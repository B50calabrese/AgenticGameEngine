"""Generate grounded Lua 5.4 entity script skeletons matching LuaState bindings."""

from typing import List, Sequence


def _split_csv(csv: str) -> List[str]:
    return [item.strip() for item in csv.split(",") if item.strip()]


def generate_lua_script(
    name: str,
    preset: str = "actor",
    clips_csv: str = "idle,run,attack",
    events_csv: str = "hit",
) -> str:
    """Generates a Lua entity script strictly matching engine::scripting::LuaState."""
    clips = _split_csv(clips_csv) or ["idle"]
    events = _split_csv(events_csv)
    default_clip = clips[0]
    move_clip = clips[1] if len(clips) > 1 else default_clip
    action_clip = clips[2] if len(clips) > 2 else default_clip

    lines: List[str] = [
        f"-- {name}.lua (preset: {preset})",
        "-- Generated for AgenticGameEngine LuaState isolated entity _ENV.",
        "-- Injected globals in _ENV: `entity_id` (number), `dt` (number).",
        "",
    ]

    if preset == "actor":
        lines.extend(
            [
                "speed = 180.0",
                f'current_state = "{default_clip}"',
                "",
                "function on_create()",
                f'  engine.log("{name} initialized (entity=" .. tostring(entity_id) .. ")")',
                f'  engine.play_anim(entity_id, "{default_clip}", false)',
                "",
                '  engine.on_self("anim_frame", function(payload, target)',
                "    -- payload = SpriteFrame.event_name (or frame index if emit_unnamed_frame_events=true)",
                '    if payload == "footstep" then',
                '      engine.play_sfx("sfx/step.wav", 0.6)',
                "    end",
                "    return false",
                "  end)",
                "",
                '  engine.on_self("anim_finished", function(payload, target)',
                "    -- payload = completed clip name",
                f'    if payload == "{action_clip}" then',
                f'      current_state = "{default_clip}"',
                f'      engine.play_anim(entity_id, "{default_clip}", false)',
                "    end",
                "    return false",
                "  end)",
                "",
                '  engine.on_self("collision_enter", function(payload, target)',
                "    -- payload = other EntityId string",
                "    return false",
                "  end)",
                "",
                '  engine.on_self("trigger_enter", function(payload, target)',
                "    -- payload = other EntityId string",
                "    return false",
                "  end)",
            ]
        )
        for ev in events:
            if ev in ("anim_frame", "anim_finished", "collision_enter", "trigger_enter"):
                continue
            lines.extend(
                [
                    "",
                    f'  engine.on_self("{ev}", function(payload, target)',
                    f'    engine.emit_up(entity_id, "{ev}_observed", payload)',
                    "    return false",
                    "  end)",
                ]
            )
        lines.extend(
            [
                "end",
                "",
                "function on_update(dt)",
                "  local dx = 0.0",
                "  local dy = 0.0",
                '  if engine.is_action_pressed("move_left") then dx = dx - 1.0 end',
                '  if engine.is_action_pressed("move_right") then dx = dx + 1.0 end',
                '  if engine.is_action_pressed("move_up") then dy = dy + 1.0 end',
                '  if engine.is_action_pressed("move_down") then dy = dy - 1.0 end',
                "",
                "  if dx ~= 0.0 or dy ~= 0.0 then",
                "    engine.move(entity_id, dx * speed * dt, dy * speed * dt)",
                f'    if current_state ~= "{move_clip}" then',
                f'      current_state = "{move_clip}"',
                f'      engine.play_anim(entity_id, "{move_clip}", false)',
                "    end",
                f'  elseif current_state ~= "{default_clip}" then',
                f'    current_state = "{default_clip}"',
                f'    engine.play_anim(entity_id, "{default_clip}", false)',
                "  end",
                "end",
            ]
        )
    elif preset == "hierarchy-node":
        node_events = events or ["hit"]
        lines.extend(
            [
                "events_handled = 0",
                "",
                "function on_create()",
                "  local parent_id = engine.get_parent(entity_id)",
                "  local children = engine.get_children(entity_id)",
                f'  engine.log("{name} ready (parent=" .. tostring(parent_id) .. ", children=" .. tostring(#children) .. ")")',
            ]
        )
        for ev in node_events:
            lines.extend(
                [
                    "",
                    f'  engine.on_self("{ev}", function(payload, target)',
                    "    events_handled = events_handled + 1",
                    f'    engine.emit_down(entity_id, "{ev}_pulse", payload)',
                    f'    engine.emit_up(entity_id, "{ev}_bubbled", payload)',
                    "    -- return true to consume event and stop bubbling; return false to bubble to parent",
                    "    return false",
                    "  end)",
                ]
            )
        lines.extend(
            [
                "end",
                "",
                "function on_update(dt)",
                "  -- Hierarchy nodes automatically compose Transform2DComponent -> WorldTransform2DComponent.",
                "end",
            ]
        )
    elif preset == "trigger":
        lines.extend(
            [
                "triggered_count = 0",
                "",
                "function on_create()",
                f'  engine.log("{name} trigger armed (entity=" .. tostring(entity_id) .. ")")',
                "",
                '  engine.on_self("trigger_enter", function(payload, target)',
                "    triggered_count = triggered_count + 1",
                '    engine.play_sfx("sfx/trigger.wav", 0.7)',
                '    engine.emit_up(entity_id, "zone_entered", payload)',
                '    engine.emit("zone_entered", payload)',
                "    return true",
                "  end)",
                "",
                '  engine.on_self("trigger_exit", function(payload, target)',
                '    engine.emit_up(entity_id, "zone_exited", payload)',
                "    return false",
                "  end)",
            ]
        )
        for ev in events:
            if ev in ("trigger_enter", "trigger_exit"):
                continue
            lines.extend(
                [
                    "",
                    f'  engine.on_self("{ev}", function(payload, target)',
                    "    return false",
                    "  end)",
                ]
            )
        lines.extend(
            [
                "end",
                "",
                "function on_update(dt)",
                "  -- Event-driven trigger; add polling logic here if needed.",
                "end",
            ]
        )
    else:
        raise ValueError(f"Unsupported Lua scaffold preset '{preset}'")

    return "\n".join(lines) + "\n"
