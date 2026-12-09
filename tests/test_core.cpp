#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "collisions.h"
#include "crafting.h"
#include "item.h"
#include "lore.h"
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

    // Gold-driven Shrine of Ember upgrades & escalating costs
    Expect(!TryCraftRecipe(p, 0), "Shrine rejects purchase when Gold is insufficient");
    p.inventory[ItemType::Gold] = 100;
    Expect(TryCraftRecipe(p, 0), "Shrine sells Health Flask for 35 Gold");
    Expect(GetItemCount(p, ItemType::HealthPotion) == 1 && GetItemCount(p, ItemType::Gold) == 65,
           "Shrine adds Flask and deducts exact 35 Gold");

    // Escalating Blade upgrade costs up to Lv.5 (index 3 = Temper Ashen Blade)
    Expect(!p.hasEmberStaff, "Pilgrim begins with Ashen Longsword only (Ember Staff discovered in Crypt)");
    p.inventory[ItemType::Gold] = 2000;
    int prevCost = 0;
    for (int i = 0; i < 5; ++i)
    {
        int c = GetCraftRecipeGoldCost(p, 3);
        Expect(c > prevCost, "Blade upgrade Gold cost escalates each level");
        prevCost = c;
        Expect(TryCraftRecipe(p, 3), "Blade upgrade succeeds up to Lv.5");
    }
    Expect(IsCraftRecipeMaxed(p, 3) && !TryCraftRecipe(p, 3), "Blade upgrade enforces MAX Lv.5 cap");

    // Vitality Vow (index 5) and Iron Ward (index 6)
    p.inventory[ItemType::Gold] = 1000;
    Expect(TryCraftRecipe(p, 5) && std::fabs(p.maxHealth - 120.0f) < 0.01f,
           "Vitality Vow increases Max HP by 20");
    Expect(TryCraftRecipe(p, 6) && std::fabs(GetArmorDamageMultiplier(p) - 0.90f) < 0.01f,
           "Iron Ward reduces incoming damage by 10% per rank");

    // Verify Iron Ward damage mitigation on direct player hit
    p.isBlocking = false;
    p.parryTimer = 0.0f;
    p.health = 100.0f;
    DamageResult wardHit = DamagePlayer(p, 20.0f);
    Expect(wardHit == DamageResult::Hit && std::fabs(p.health - 82.0f) < 0.01f,
           "DamagePlayer applies Iron Ward 10% damage reduction");

    // Quickstep Dodge i-frames, cooldown & backstep fallback
    Expect(TryStartPlayerDodge(p, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}),
           "TryStartPlayerDodge succeeds off cooldown");
    Expect(p.dodgeDir.z > 0.9f, "Dodge with zero move input backsteps opposite camera forward");
    Expect(!TryStartPlayerDodge(p, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}),
           "TryStartPlayerDodge rejects double-dodge during cooldown");
    DamageResult dodgeHit = DamagePlayer(p, 40.0f);
    Expect(dodgeHit == DamageResult::Dodged && std::fabs(p.health - 82.0f) < 0.01f,
           "DamagePlayer grants 0 damage (Dodged) during Quickstep i-frames");
}

void TestLoreAndStory()
{
    Expect(GetIntroParagraphCount() == 3, "Story prologue contains 3 intro paragraphs");
    for (int z = 0; z < 4; ++z)
    {
        const ZoneStoryInfo &zi = GetZoneStoryInfo(z);
        Expect(zi.title[0] != '\0' && zi.subtitle[0] != '\0', "Zone story info has title and subtitle");
        for (int k = 0; k < 3; ++k)
        {
            const LoreEntry &e = GetZoneLoreEntry(z, k);
            Expect(e.zoneIndex == z && e.title[0] != '\0' && e.body[0] != '\0',
                   "Every zone lore tablet has valid title and body");
        }
        const char *obj = GetCurrentObjectiveText(z, z, false, 0);
        Expect(obj[0] != '\0', "Current objective text is non-empty for every zone");
    }

    KeeperDialogue dStart = GetKeeperDialogue(0, false, 0);
    KeeperDialogue dBoss = GetKeeperDialogue(3, true, 0);
    KeeperDialogue dNg = GetKeeperDialogue(0, false, 1);
    Expect(dStart.line1[0] != '\0' && dBoss.line1[0] != '\0' && dNg.line1[0] != '\0',
           "Ash-Keeper dialogue stages provide valid narrative text");

    Expect(ComputePilgrimRank(0, 11, 3, 0) == 'S', "Flawless explorer run earns Pilgrim Rank S");
    Expect(ComputePilgrimRank(2, 8, 2, 0) == 'A', "Strong veteran run earns Pilgrim Rank A");
    Expect(ComputePilgrimRank(4, 6, 2, 0) == 'B', "Steady pilgrim run earns Pilgrim Rank B");
    Expect(ComputePilgrimRank(9, 1, 0, 0) == 'C', "Rough survival run earns Pilgrim Rank C");
}
} // namespace

int main()
{
    TestCollisions();
    TestPathfinding();
    TestCombatAndCrafting();
    TestLoreAndStory();

    std::printf("Unit tests finished: %d passed, %d failed\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
