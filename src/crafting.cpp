#include "crafting.h"
#include <array>

namespace
{
constexpr std::array<CraftRecipe, 6> RECIPES = {{
    {"Crimson Rum Flask (+1)", "Restores 38 HP [H]", 0},
    {"Abyssal Mana Vial (+1)", "Restores 55 MP [J]", 0},
    {"Temper Corsair Blade", "+18% Sword & Cleave DMG", 5},
    {"Kindle Ember Staff", "+20% Fireball/Nova DMG & +15 MP", 5},
    {"Corsair's Grit", "+20 Max HP & Full Heal", 5},
    {"Royal Brigandine Ward", "-10% All Damage Taken", 4},
}};

constexpr std::array<int, 5> BLADE_COSTS = {60, 115, 185, 280, 400};
constexpr std::array<int, 5> STAFF_COSTS = {60, 115, 185, 280, 400};
constexpr std::array<int, 5> VITALITY_COSTS = {55, 105, 170, 255, 360};
constexpr std::array<int, 4> ARMOR_COSTS = {70, 135, 220, 330};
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

int GetCraftRecipeLevel(const Player &player, int index)
{
    switch (index)
    {
    case 2:
        return player.meleeUpgradeLevel;
    case 3:
        return player.staffUpgradeLevel;
    case 4:
        return player.vitalityUpgradeLevel;
    case 5:
        return player.armorUpgradeLevel;
    default:
        return 0;
    }
}

int GetCraftRecipeGoldCost(const Player &player, int index)
{
    switch (index)
    {
    case 0:
        return 35; // Health Flask
    case 1:
        return 30; // Mana Flask
    case 2:
    {
        int lv = player.meleeUpgradeLevel;
        return (lv >= 0 && lv < static_cast<int>(BLADE_COSTS.size())) ? BLADE_COSTS[static_cast<size_t>(lv)] : 0;
    }
    case 3:
    {
        int lv = player.staffUpgradeLevel;
        return (lv >= 0 && lv < static_cast<int>(STAFF_COSTS.size())) ? STAFF_COSTS[static_cast<size_t>(lv)] : 0;
    }
    case 4:
    {
        int lv = player.vitalityUpgradeLevel;
        return (lv >= 0 && lv < static_cast<int>(VITALITY_COSTS.size())) ? VITALITY_COSTS[static_cast<size_t>(lv)] : 0;
    }
    case 5:
    {
        int lv = player.armorUpgradeLevel;
        return (lv >= 0 && lv < static_cast<int>(ARMOR_COSTS.size())) ? ARMOR_COSTS[static_cast<size_t>(lv)] : 0;
    }
    default:
        return 0;
    }
}

bool IsCraftRecipeMaxed(const Player &player, int index)
{
    if (index < 0 || index >= GetCraftRecipeCount())
        return true;
    int maxLv = RECIPES[static_cast<size_t>(index)].maxLevel;
    return (maxLv > 0) && (GetCraftRecipeLevel(player, index) >= maxLv);
}

bool CanCraftRecipe(const Player &player, int index)
{
    if (index < 0 || index >= GetCraftRecipeCount() || IsCraftRecipeMaxed(player, index))
        return false;
    int goldCost = GetCraftRecipeGoldCost(player, index);
    return goldCost > 0 && GetItemCount(player, ItemType::Gold) >= goldCost;
}

bool TryCraftRecipe(Player &player, int index)
{
    if (!CanCraftRecipe(player, index))
        return false;

    int goldCost = GetCraftRecipeGoldCost(player, index);
    player.inventory[ItemType::Gold] -= goldCost;

    switch (index)
    {
    case 0:
        player.inventory[ItemType::HealthPotion] += 1;
        break;
    case 1:
        player.inventory[ItemType::ManaPotion] += 1;
        break;
    case 2:
        player.meleeUpgradeLevel++;
        break;
    case 3:
        player.staffUpgradeLevel++;
        player.maxMana += 15.0f;
        player.mana = player.maxMana;
        break;
    case 4:
        player.vitalityUpgradeLevel++;
        player.maxHealth += 20.0f;
        player.health = player.maxHealth;
        break;
    case 5:
        player.armorUpgradeLevel++;
        break;
    default:
        break;
    }

    return true;
}
