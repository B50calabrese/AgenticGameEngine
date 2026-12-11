-- Multi-layer flagged tileset definition for tech_sprites_tilemaps
return {
  name = "tech_sprites_tilemaps",
  tile_size = 48,
  columns = 4,
  rows = 2,
  tile_colors = {
    [0] = { 0.19, 0.22, 0.28, 1.0 }, -- Floor
    [1] = { 0.44, 0.48, 0.56, 1.0 }, -- Wall base
    [2] = { 0.85, 0.25, 0.22, 1.0 }, -- Hazard trigger rune
    [3] = { 0.54, 0.58, 0.66, 1.0 }, -- Isolated pillar (autotile)
    [4] = { 0.42, 0.48, 0.58, 1.0 }, -- Horizontal wall (autotile)
    [5] = { 0.38, 0.43, 0.53, 1.0 }, -- Vertical wall (autotile)
    [6] = { 0.50, 0.55, 0.64, 1.0 }, -- Corner / junction wall (autotile)
    [7] = { 0.16, 0.48, 0.30, 0.72 }, -- Overhead canopy decor (non-collidable)
  },
  tiles = {
    [0] = { name = "floor", solid = false },
    [1] = { name = "wall_base", flags = { "solid" }, shape = "full_box" },
    [2] = {
      name = "hazard_rune",
      flags = { "hazard", "trigger" },
      shape = "custom_box",
      layer = 4,
      mask = 15,
      collider = { x = 8, y = 8, w = 32, h = 32 },
    },
    [3] = { name = "wall_pillar", flags = { "solid" } },
    [4] = { name = "wall_horizontal", flags = { "solid" } },
    [5] = { name = "wall_vertical", flags = { "solid" } },
    [6] = { name = "wall_corner", flags = { "solid" } },
    [7] = { name = "canopy_leaf", flags = { "climbable" }, shape = "none" },
  },
  autotiles = {
    [1] = {
      default_tile = 6,
      masks = {
        [0] = 3,
        [2] = 4,
        [8] = 4,
        [10] = 4,
        [1] = 5,
        [4] = 5,
        [5] = 5,
      },
    },
  },
}
