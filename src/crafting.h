#pragma once

#include "item.h"
#include "player.h"

struct CraftRecipe
{
    const char *name = "";
    const char *effectText = "";
    int maxLevel = 0; // 0 = repeatable supply purchase
};

int GetCraftRecipeCount();
const CraftRecipe &GetCraftRecipe(int index);
int GetCraftRecipeLevel(const Player &player, int index);
int GetCraftRecipeGoldCost(const Player &player, int index);
bool IsCraftRecipeMaxed(const Player &player, int index);
bool CanCraftRecipe(const Player &player, int index);
bool TryCraftRecipe(Player &player, int index);
