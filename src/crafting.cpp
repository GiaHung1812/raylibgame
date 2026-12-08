#include "crafting.h"
#include <array>

namespace
{
constexpr int MAX_UPGRADE_LEVEL = 5;

constexpr std::array<CraftRecipe, 6> RECIPES = {{
    {"Health Potion (+1)", "1 Fang + 10 Gold",
     {ItemType::Fang, 1}, {ItemType::Gold, 10}, {ItemType::Gold, 0}},
    {"Mana Potion (+1)", "1 Bone + 10 Gold",
     {ItemType::Bone, 1}, {ItemType::Gold, 10}, {ItemType::Gold, 0}},
    {"Brazier Fuel (+2)", "1 Fang + 5 Gold",
     {ItemType::Fang, 1}, {ItemType::Gold, 5}, {ItemType::Gold, 0}},
    {"Crossbow Bolts (+6)", "1 Bone + 5 Gold",
     {ItemType::Bone, 1}, {ItemType::Gold, 5}, {ItemType::Gold, 0}},
    {"Hone Melee (+15% DMG)", "2 Bones + 2 Fangs + 25 Gold",
     {ItemType::Bone, 2}, {ItemType::Fang, 2}, {ItemType::Gold, 25}},
    {"Attune Staff (+15% & +20 MP)", "2 Bones + 1 Fuel + 25 Gold",
     {ItemType::Bone, 2}, {ItemType::Fuel, 1}, {ItemType::Gold, 25}},
}};

bool HasCost(const Player &player, const CraftCost &c)
{
    return c.amount <= 0 || GetItemCount(player, c.type) >= c.amount;
}

void SpendCost(Player &player, const CraftCost &c)
{
    if (c.amount > 0)
        player.inventory[c.type] -= c.amount;
}
} // namespace

int GetCraftRecipeCount()
{
    return static_cast<int>(RECIPES.size());
}

const CraftRecipe &GetCraftRecipe(int index)
{
    if (index < 0 || index >= GetCraftRecipeCount())
        return RECIPES[0];
    return RECIPES[static_cast<size_t>(index)];
}

bool IsCraftRecipeMaxed(const Player &player, int index)
{
    if (index == 4)
        return player.meleeUpgradeLevel >= MAX_UPGRADE_LEVEL;
    if (index == 5)
        return player.staffUpgradeLevel >= MAX_UPGRADE_LEVEL;
    return false;
}

bool CanCraftRecipe(const Player &player, int index)
{
    if (index < 0 || index >= GetCraftRecipeCount() || IsCraftRecipeMaxed(player, index))
        return false;

    const CraftRecipe &r = RECIPES[static_cast<size_t>(index)];
    return HasCost(player, r.cost1) && HasCost(player, r.cost2) && HasCost(player, r.cost3);
}

bool TryCraftRecipe(Player &player, int index)
{
    if (!CanCraftRecipe(player, index))
        return false;

    const CraftRecipe &r = RECIPES[static_cast<size_t>(index)];
    SpendCost(player, r.cost1);
    SpendCost(player, r.cost2);
    SpendCost(player, r.cost3);

    switch (index)
    {
    case 0:
        player.inventory[ItemType::HealthPotion] += 1;
        break;
    case 1:
        player.inventory[ItemType::ManaPotion] += 1;
        break;
    case 2:
        player.inventory[ItemType::Fuel] += 2;
        break;
    case 3:
        player.inventory[ItemType::Bolt] += 6;
        break;
    case 4:
        player.meleeUpgradeLevel++;
        break;
    case 5:
        player.staffUpgradeLevel++;
        player.maxMana += 20.0f;
        player.mana = player.maxMana;
        break;
    default:
        break;
    }

    return true;
}
