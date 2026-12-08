#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "collisions.h"
#include "crafting.h"
#include "item.h"
#include "pathfinding.h"
#include "player.h"

namespace
{
int g_passed = 0;
int g_failed = 0;

void Expect(bool cond, const char *label)
{
    if (cond)
    {
        g_passed++;
    }
    else
    {
        g_failed++;
        std::printf("[FAIL] %s\n", label);
    }
}

void TestCollisions()
{
    AABB a = {{0.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 2.0f}};
    AABB b = {{1.5f, 0.5f, 1.5f}, {3.5f, 2.5f, 3.5f}};
    AABB c = {{4.0f, 0.0f, 0.0f}, {6.0f, 2.0f, 2.0f}};

    Expect(CheckAABBCollision(a, b), "Overlapping AABBs collide");
    Expect(!CheckAABBCollision(a, c), "Separated AABBs do not collide");

    CollisionList walls = {
        {{0.0f, 0.0f, -6.0f}, {2.0f, 4.0f, -4.0f}},
        {{0.0f, 0.0f, -12.0f}, {2.0f, 4.0f, -10.0f}}};

    Expect(CheckWorldCollision({{0.5f, 0.5f, -5.0f}, {1.5f, 1.5f, -4.5f}}, walls),
           "CheckWorldCollision detects wall overlap");
    Expect(!CheckWorldCollision({{5.0f, 0.5f, -5.0f}, {6.0f, 1.5f, -4.5f}}, walls),
           "CheckWorldCollision ignores distant box");

    Ray forwardRay = {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};
    RayCollision hit = RaycastWorld(forwardRay, 15.0f, walls);
    Expect(hit.hit && std::fabs(hit.distance - 4.0f) < 0.05f,
           "RaycastWorld hits nearest obstacle at exact distance");

    RayCollision shortHit = RaycastWorld(forwardRay, 3.0f, walls);
    Expect(!shortHit.hit, "RaycastWorld respects maxDistance cutoff");
}

void TestPathfinding()
{
    NavGrid grid;
    InitNavGrid(grid, 7, 7, 2.0f);

    // Block vertical wall across x = 3 from y = 1..5, leaving openings at y = 0 and y = 6
    for (int y = 1; y <= 5; ++y)
        SetTileWalkable(grid, 3, y, false);

    Expect(!IsWalkable(grid, 3, 3), "Blocked wall tile is not walkable");
    Expect(IsWalkable(grid, 3, 0), "Open corridor tile is walkable");

    Vector3 start = GridToWorld(grid, 1, 3);
    Vector3 goal = GridToWorld(grid, 5, 3);
    std::vector<Vector3> path = FindPath(grid, start, goal);
    Expect(!path.empty(), "FindPath routes around internal wall");

    for (const auto &wp : path)
    {
        int gx = 0, gy = 0;
        WorldToGrid(grid, wp, gx, gy);
        Expect(IsWalkable(grid, gx, gy), "Every FindPath waypoint stays on walkable cells");
    }

    // Completely seal off tile (5,3)
    SetTileWalkable(grid, 4, 3, false);
    SetTileWalkable(grid, 6, 3, false);
    SetTileWalkable(grid, 5, 2, false);
    SetTileWalkable(grid, 5, 4, false);
    std::vector<Vector3> blocked = FindPath(grid, start, goal);
    Expect(blocked.empty(), "FindPath returns empty when target is completely sealed");
}

void TestCombatAndCrafting()
{
    Player p{};
    InitPlayer(p, {0.0f, 0.0f, 0.0f});

    // Normal hit
    DamageResult rHit = DamagePlayer(p, 20.0f);
    Expect(rHit == DamageResult::Hit && std::fabs(p.health - 80.0f) < 0.01f,
           "DamagePlayer reduces HP on normal hit");

    // Standard block (75% reduction => 5 damage)
    p.isBlocking = true;
    p.parryTimer = 0.0f;
    DamageResult rBlock = DamagePlayer(p, 20.0f);
    Expect(rBlock == DamageResult::Blocked && std::fabs(p.health - 75.0f) < 0.01f,
           "DamagePlayer absorbs 75% damage while blocking");

    // Perfect parry (0 damage)
    p.parryTimer = 0.2f;
    DamageResult rParry = DamagePlayer(p, 20.0f);
    Expect(rParry == DamageResult::Parried && std::fabs(p.health - 75.0f) < 0.01f,
           "DamagePlayer takes 0 damage on perfect parry");

    // Mana consume / restore
    Expect(ConsumeMana(p, 20.0f) && std::fabs(p.mana - 80.0f) < 0.01f, "ConsumeMana deducts mana");
    Expect(RestoreMana(p, 50.0f) && std::fabs(p.mana - p.maxMana) < 0.01f, "RestoreMana clamps to maxMana");

    // Crafting recipe validation & upgrade cap
    Expect(!TryCraftRecipe(p, 0), "TryCraftRecipe rejects when materials are missing");
    p.inventory[ItemType::Fang] = 2;
    p.inventory[ItemType::Gold] = 20;
    Expect(TryCraftRecipe(p, 0), "TryCraftRecipe crafts Health Potion with sufficient materials");
    Expect(GetItemCount(p, ItemType::HealthPotion) == 1 && GetItemCount(p, ItemType::Gold) == 10,
           "Crafting adds output and consumes exact cost");

    p.inventory[ItemType::Bone] = 20;
    p.inventory[ItemType::Fang] = 20;
    p.inventory[ItemType::Gold] = 200;
    for (int i = 0; i < 5; ++i)
        Expect(TryCraftRecipe(p, 4), "Melee upgrade succeeds up to Lv.5");
    Expect(IsCraftRecipeMaxed(p, 4) && !TryCraftRecipe(p, 4), "Melee upgrade enforces MAX Lv.5 cap");
}
} // namespace

int main()
{
    TestCollisions();
    TestPathfinding();
    TestCombatAndCrafting();

    std::printf("Unit tests finished: %d passed, %d failed\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
