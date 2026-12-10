-- Tileset data definition for Tutorial 04: Tilemap, Autotiling, ECS Colliders & 2D Lighting
return {
  name = "dungeon_tutorial",
  tile_size = 48,
  columns = 4,
  rows = 2,
  solid_tiles = { 1, 3, 4, 5, 6 },
  tile_colors = {
    [0] = { 0.20, 0.23, 0.29, 1.0 }, -- Floor
    [1] = { 0.45, 0.48, 0.56, 1.0 }, -- Base wall
    [2] = { 0.16, 0.42, 0.68, 1.0 }, -- Walkable water
    [3] = { 0.54, 0.57, 0.65, 1.0 }, -- Isolated wall pillar (mask = 0)
    [4] = { 0.44, 0.49, 0.58, 1.0 }, -- Horizontal wall segment (E/W)
    [5] = { 0.40, 0.44, 0.54, 1.0 }, -- Vertical wall segment (N/S)
    [6] = { 0.52, 0.55, 0.64, 1.0 }, -- Corner / T / junction wall
  },
  tiles = {
    [0] = { name = "stone_floor", solid = false },
    [1] = { name = "wall_base", solid = true },
    [2] = { name = "water_pool", solid = false },
    [3] = { name = "wall_pillar", solid = true },
    [4] = { name = "wall_horizontal", solid = true },
    [5] = { name = "wall_vertical", solid = true },
    [6] = { name = "wall_corner", solid = true },
  },
  -- 4-bit cardinal bitmask: North=1 (y+1), East=2 (x+1), South=4 (y-1), West=8 (x-1)
  autotiles = {
    [1] = {
      default_tile = 6,
      masks = {
        [0] = 3,  -- Isolated
        [2] = 4,  -- East cap
        [8] = 4,  -- West cap
        [10] = 4, -- East + West (horizontal run)
        [1] = 5,  -- North cap
        [4] = 5,  -- South cap
        [5] = 5,  -- North + South (vertical run)
      },
    },
  },
}
