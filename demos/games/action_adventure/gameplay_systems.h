#ifndef DEMOS_GAMES_ACTION_ADVENTURE_GAMEPLAY_SYSTEMS_H_
#define DEMOS_GAMES_ACTION_ADVENTURE_GAMEPLAY_SYSTEMS_H_

#include "world_state.h"

namespace action_adventure {

void UpdatePlayerAndCombat(WorldState* state, float dt);
void UpdateFireAndProjectiles(WorldState* state, float dt);
void UpdateEnemiesAndVictory(WorldState* state, float dt);

}  // namespace action_adventure

#endif  // DEMOS_GAMES_ACTION_ADVENTURE_GAMEPLAY_SYSTEMS_H_
