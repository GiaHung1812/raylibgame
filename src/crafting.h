#pragma once

#include "item.h"
#include "player.h"

struct CraftCost
{
    ItemType type = ItemType::Gold;
    int amount = 0;
};

struct CraftRecipe
{
    const char *name = "";
    const char *description = "";
    CraftCost cost1{};
    CraftCost cost2{};
    CraftCost cost3{};
};

int GetCraftRecipeCount();
const CraftRecipe &GetCraftRecipe(int index);
bool IsCraftRecipeMaxed(const Player &player, int index);
bool CanCraftRecipe(const Player &player, int index);
bool TryCraftRecipe(Player &player, int index);
