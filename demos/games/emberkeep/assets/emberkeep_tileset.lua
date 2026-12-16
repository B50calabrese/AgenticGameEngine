-- Emberkeep Dungeon Tileset Definition
-- Loaded via engine::renderer::TilesetLoader::LoadFromFile()
-- Tile IDs match the 8x6 packed grid in assets/packed/dungeon_tiles.png (id = row * 8 + col).

return {
  name = "emberkeep_dungeon",
  texture = "assets/packed/dungeon_tiles.png",
  tile_size = 32,
  columns = 8,
  rows = 6,
  margin = 0,
  spacing = 0,
  half_texel_inset = true,
  top_to_bottom_rows = true,

  -- Base solid masonry tile IDs (Row 2: cols 0..7 -> ids 16..23, plus closed doors/gates 27, 29)
  solid_tiles = { 16, 17, 18, 19, 20, 21, 22, 23, 24, 27, 29 },

  -- Fallback colors when running headless or before PNG atlas is packed
  tile_colors = {
    [0]  = { 0.19, 0.20, 0.24, 1.0 }, -- Flagstone floor
    [1]  = { 0.21, 0.22, 0.26, 1.0 }, -- Cracked stone floor
    [2]  = { 0.17, 0.21, 0.20, 1.0 }, -- Mossy stone floor
    [3]  = { 0.16, 0.16, 0.19, 1.0 }, -- Ash floor
    [4]  = { 0.85, 0.62, 0.24, 1.0 }, -- Rune circle floor (exit portal)
    [5]  = { 0.14, 0.15, 0.18, 1.0 }, -- Iron floor grate
    [8]  = { 0.45, 0.43, 0.40, 1.0 }, -- Pressure plate (unpressed)
    [9]  = { 0.78, 0.56, 0.26, 1.0 }, -- Pressure plate (active)
    [10] = { 0.90, 0.34, 0.08, 1.0 }, -- Lava crack hazard
    [11] = { 0.98, 0.48, 0.12, 1.0 }, -- Lava pool hazard
    [16] = { 0.34, 0.36, 0.42, 1.0 }, -- Pillar / autotile wall base
    [17] = { 0.31, 0.33, 0.39, 1.0 }, -- Horizontal wall
    [18] = { 0.33, 0.35, 0.41, 1.0 }, -- Horizontal wall cap
    [19] = { 0.27, 0.29, 0.35, 1.0 }, -- Vertical wall (west face)
    [20] = { 0.29, 0.31, 0.37, 1.0 }, -- Vertical wall (east face)
    [21] = { 0.36, 0.38, 0.44, 1.0 }, -- Outer corner wall
    [22] = { 0.34, 0.36, 0.42, 1.0 }, -- Inner corner wall
    [23] = { 0.37, 0.39, 0.45, 1.0 }, -- T-junction wall
    [24] = { 0.32, 0.33, 0.37, 1.0 }, -- Broken pillar (solid)
    [27] = { 0.45, 0.28, 0.16, 1.0 }, -- Closed wooden door (solid)
    [28] = { 0.28, 0.20, 0.14, 1.0 }, -- Open wooden door
    [29] = { 0.40, 0.42, 0.48, 1.0 }, -- Closed iron gate (solid)
    [30] = { 0.20, 0.21, 0.24, 1.0 }, -- Open iron gate
    [40] = { 0.42, 0.44, 0.50, 0.92 }, -- Overhead arch canopy left
    [41] = { 0.44, 0.46, 0.52, 0.92 }, -- Overhead arch canopy center
    [42] = { 0.42, 0.44, 0.50, 0.92 }, -- Overhead arch canopy right
  },

  -- Per-tile collision flags, shapes, layers, and masks
  -- Collision Layers: 1 = World, 2 = Player, 4 = Enemy, 8 = Trigger/Hazard
  tiles = {
    [0]  = { name = "floor_stone", shape = "none" },
    [1]  = { name = "floor_cracked", shape = "none" },
    [2]  = { name = "floor_moss", shape = "none" },
    [3]  = { name = "floor_ash", shape = "none" },
    [4]  = {
      name = "exit_rune",
      flags = { "trigger" },
      layer = 8,
      mask = 2,
      shape = "full_box",
    },
    [5]  = { name = "floor_grate", shape = "none" },
    [8]  = {
      name = "pressure_plate",
      flags = { "trigger" },
      layer = 8,
      mask = 6, -- Player (2) | Enemy (4)
      shape = "custom_box",
      collider = { x = 4, y = 4, w = 24, h = 24 },
    },
    [9]  = { name = "pressure_plate_lit", shape = "none" },
    [10] = {
      name = "lava_crack",
      flags = { "hazard", "trigger" },
      layer = 8,
      mask = 6,
      shape = "full_box",
    },
    [11] = {
      name = "lava_pool",
      flags = { "hazard", "trigger" },
      layer = 8,
      mask = 6,
      shape = "full_box",
    },
    [16] = { name = "wall_pillar",    solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [17] = { name = "wall_horiz",     solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [18] = { name = "wall_horiz_cap", solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [19] = { name = "wall_vert_w",    solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [20] = { name = "wall_vert_e",    solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [21] = { name = "wall_corner",    solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [22] = { name = "wall_inner",     solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [23] = { name = "wall_junction",  solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [24] = { name = "broken_pillar",  solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [27] = { name = "door_closed",    solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [28] = { name = "door_open",      shape = "none" },
    [29] = { name = "gate_closed",    solid = true, flags = { "solid" }, layer = 1, shape = "full_box" },
    [30] = { name = "gate_open",      shape = "none" },
    [40] = { name = "canopy_left",    shape = "none" },
    [41] = { name = "canopy_center",  shape = "none" },
    [42] = { name = "canopy_right",   shape = "none" },
  },

  -- 4-bit cardinal autotile rules on wall base id 16: N=1 (y+1), E=2 (x+1), S=4 (y-1), W=8 (x-1)
  autotiles = {
    [16] = {
      default_tile = 21, -- Corners, T-junctions, and 4-way intersections
      masks = {
        [0]  = 16, -- Isolated pillar
        [2]  = 17, -- East only
        [8]  = 17, -- West only
        [10] = 17, -- East + West (horizontal wall)
        [1]  = 19, -- North only
        [4]  = 19, -- South only
        [5]  = 19, -- North + South (vertical wall)
        [15] = 23, -- All 4 cardinal neighbors
      },
    },
  },
}
