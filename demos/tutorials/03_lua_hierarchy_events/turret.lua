-- Child Turret script (isolated _ENV)
hits_observed = 0

function on_create()
  engine.on_self("hit", function(payload, target)
    hits_observed = hits_observed + 1
    engine.emit("route_step", "Turret(pass)")
    return false -- Do NOT consume: let hit bubble up to Tank!
  end)
end

function on_update(dt)
  -- Rotation is driven by Q/E actions in C++ so local Transform2D rotation
  -- composes cleanly onto child Barrel.
end
