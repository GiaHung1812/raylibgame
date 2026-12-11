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

    // Escalating Blade upgrade costs up to Lv.5 (index 2 = Temper Ashen Blade)
    Expect(!p.hasEmberStaff, "Pilgrim begins with Ashen Longsword only (Ember Staff discovered in Crypt)");
    p.inventory[ItemType::Gold] = 2000;
    int prevCost = 0;
    for (int i = 0; i < 5; ++i)
    {
        int c = GetCraftRecipeGoldCost(p, 2);
        Expect(c > prevCost, "Blade upgrade Gold cost escalates each level");
        prevCost = c;
        Expect(TryCraftRecipe(p, 2), "Blade upgrade succeeds up to Lv.5");
    }
    Expect(IsCraftRecipeMaxed(p, 2) && !TryCraftRecipe(p, 2), "Blade upgrade enforces MAX Lv.5 cap");

    // Vitality Vow (index 4) and Iron Ward (index 5)
    p.inventory[ItemType::Gold] = 1000;
    Expect(TryCraftRecipe(p, 4) && std::fabs(p.maxHealth - 120.0f) < 0.01f,
           "Vitality Vow increases Max HP by 20");
    Expect(TryCraftRecipe(p, 5) && std::fabs(GetArmorDamageMultiplier(p) - 0.90f) < 0.01f,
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

void TestMultiLevelPhysics()
{
    // Elevated 2nd-floor slab from y = 1.92..2.15m spanning x = 0..4, z = -2..2
    std::vector<AABB> obs;
    obs.push_back({{0.0f, 1.92f, -2.0f}, {4.0f, 2.15f, 2.0f}});

    // 1. Walking underneath the 2nd floor at y = 0.0 (player height 1.8m < 1.92m clearance) succeeds cleanly
    Player under;
    InitPlayer(under, {-0.6f, 0.0f, 0.0f});
    under.isGrounded = true;
    for (int i = 0; i < 15; ++i)
        UpdatePlayer(under, {1.0f, 0.0f, 0.0f}, false, false, 0.05f, obs, 0.0f);
    Expect(under.position.x > 1.2f && std::fabs(under.position.y) < 0.01f,
           "Player walks cleanly underneath elevated 2nd-floor platform");

    // 2. Smooth step-up from top of staircase (y = 1.75m) onto 2nd-floor slab (groundY = 2.15m)
    Player climb;
    InitPlayer(climb, {-0.45f, 1.75f, 0.0f});
    climb.isGrounded = true;
    UpdatePlayer(climb, {1.0f, 0.0f, 0.0f}, false, false, 0.05f, obs, 2.15f);
    Expect(climb.position.y >= 2.14f && climb.isGrounded,
           "Player steps smoothly from staircase onto elevated 2nd-floor slab");

    // 3. Walking on top of 2nd-floor slab stays supported at y = 2.15m
    for (int i = 0; i < 10; ++i)
        UpdatePlayer(climb, {1.0f, 0.0f, 0.0f}, false, false, 0.05f, obs, 2.15f);
    Expect(climb.position.x > 1.0f && std::fabs(climb.position.y - 2.15f) < 0.02f,
           "Player walks freely across 2nd-floor platform");
}

void TestRelicsAndUnblockables()
{
    Player p;
    InitPlayer(p, {0.0f, 0.0f, 0.0f});
    Expect(CountOwnedRelics(p) == 0, "New player starts with 0 Relics");

    // Unlocking first 2 Relics auto-equips both cleanly
    Expect(UnlockRelic(p, RelicId::CrimsonFang), "Unlocking Crimson Fang succeeds");
    Expect(IsRelicEquipped(p, RelicId::CrimsonFang), "First Relic auto-equips");
    Expect(UnlockRelic(p, RelicId::WardensCrest), "Unlocking Warden's Iron Crest succeeds");
    Expect(IsRelicEquipped(p, RelicId::WardensCrest), "Second Relic auto-equips");
    Expect(GetArmorDamageMultiplier(p) < 0.85f, "Warden's Iron Crest reduces incoming damage by 18%");

    // Third Relic unlocks without exceeding 2 equipped slots; ToggleEquip rotates cleanly
    Expect(UnlockRelic(p, RelicId::CinderSigil), "Third Relic unlocks cleanly");
    Expect(!IsRelicEquipped(p, RelicId::CinderSigil), "Third Relic waits in vault until equipped");
    Expect(ToggleEquipRelic(p, static_cast<int>(RelicId::CinderSigil)), "Toggling third Relic equips it");
    Expect(IsRelicEquipped(p, RelicId::CinderSigil), "Cinder Sigil is now equipped");

    // Crimson Unblockable Smash crushes Block & Parry, but Quickstep Dodge i-frames evade it!
    p.health = 100.0f;
    p.isBlocking = true;
    p.parryTimer = 0.20f;
    DamageResult unbBlock = DamagePlayer(p, 30.0f, {1.0f, 0.0f, 0.0f}, true);
    Expect(unbBlock == DamageResult::Hit && !p.isBlocking,
           "Unblockable strike crushes Block/Parry and deals damage");

    p.dodgeInvulnTimer = 0.20f;
    DamageResult unbDodge = DamagePlayer(p, 30.0f, {1.0f, 0.0f, 0.0f}, true);
    Expect(unbDodge == DamageResult::Dodged,
           "Quickstep Dodge i-frames cleanly evade Unblockable strikes");
}
} // namespace

int main()
{
    TestCollisions();
    TestPathfinding();
    TestCombatAndCrafting();
    TestLoreAndStory();
    TestMultiLevelPhysics();
    TestRelicsAndUnblockables();

    std::printf("Unit tests finished: %d passed, %d failed\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
