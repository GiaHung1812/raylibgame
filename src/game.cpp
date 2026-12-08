#include "game.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include "collisions.h"
#include "crafting.h"
#include "item.h"
#include "save.h"

namespace
{
constexpr float PARRY_WINDOW_SEC = 0.30f;
constexpr float RIPOSTE_WINDOW_SEC = 1.15f;
constexpr float FIREBALL_MANA_COST = 20.0f;

float RandSpark(float minVal, float maxVal)
{
    float u = static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f;
    return minVal + (maxVal - minVal) * u;
}

void ShowToast(Game &game, const char *msg, float duration = 2.0f)
{
    game.statusToast = msg;
    game.statusToastTimer = duration;
}

void SpawnExplosionSparks(Game &game, Vector3 origin, int count, float minSpeed, float maxSpeed, Color primary)
{
    for (int i = 0; i < count; ++i)
    {
        CombatSpark sp;
        sp.position = origin;
        Vector3 dir = {RandSpark(-1.0f, 1.0f), RandSpark(-0.2f, 1.0f), RandSpark(-1.0f, 1.0f)};
        if (Vector3LengthSqr(dir) > 0.0001f)
            dir = Vector3Normalize(dir);
        sp.velocity = Vector3Scale(dir, RandSpark(minSpeed, maxSpeed));
        sp.maxLife = RandSpark(0.22f, 0.42f);
        sp.life = sp.maxLife;
        sp.color = (i % 3 == 0) ? YELLOW : primary;
        game.sparks.push_back(sp);
    }
}

void SpawnSteelSparks(Game &game, bool isParry)
{
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 camForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, {0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camForward);

    Vector3 origin = Vector3Add(cam.position, Vector3Scale(camForward, 0.80f));
    origin = Vector3Add(origin, Vector3Scale(camRight, -0.04f));
    origin = Vector3Add(origin, Vector3Scale(camUp, -0.04f));

    int count = isParry ? 20 : 8;
    for (int i = 0; i < count; ++i)
    {
        CombatSpark sp;
        sp.position = origin;
        float speed = isParry ? RandSpark(2.4f, 6.2f) : RandSpark(1.4f, 3.6f);
        Vector3 dir = Vector3Add(Vector3Scale(camRight, RandSpark(-1.0f, 1.0f)),
                                 Vector3Scale(camUp, RandSpark(-0.4f, 1.0f)));
        dir = Vector3Add(dir, Vector3Scale(camForward, RandSpark(0.2f, 0.9f)));
        if (Vector3LengthSqr(dir) > 0.0001f)
            dir = Vector3Normalize(dir);

        sp.velocity = Vector3Scale(dir, speed);
        sp.maxLife = isParry ? RandSpark(0.20f, 0.36f) : RandSpark(0.14f, 0.24f);
        sp.life = sp.maxLife;
        sp.color = (i % 3 == 0) ? WHITE : (isParry ? GOLD : ORANGE);
        game.sparks.push_back(sp);
    }
}

void SpawnHitBurst(Game &game, Vector3 origin, Vector3 impactDir, EnemyType enemyType, bool heavy)
{
    Color c1 = {205, 24, 34, 255};
    Color c2 = {135, 10, 18, 255};
    if (enemyType == EnemyType::Skeleton)
    {
        c1 = {235, 226, 200, 255};
        c2 = {168, 158, 138, 255};
    }
    else if (enemyType == EnemyType::ShadowWraith)
    {
        c1 = {195, 115, 255, 255};
        c2 = {115, 48, 215, 255};
    }

    Vector3 sprayDir = (Vector3LengthSqr(impactDir) > 0.0001f) ? Vector3Normalize(impactDir) : Vector3{0.0f, 1.0f, 0.0f};
    int count = heavy ? 18 : 12;
    for (int i = 0; i < count; ++i)
    {
        CombatSpark sp;
        sp.position = origin;
        Vector3 jitter = {RandSpark(-0.85f, 0.85f), RandSpark(0.15f, 1.05f), RandSpark(-0.85f, 0.85f)};
        Vector3 dir = Vector3Add(Vector3Scale(sprayDir, RandSpark(0.35f, 1.0f)), jitter);
        if (Vector3LengthSqr(dir) > 0.0001f)
            dir = Vector3Normalize(dir);

        sp.velocity = Vector3Scale(dir, RandSpark(heavy ? 2.2f : 1.6f, heavy ? 5.6f : 4.2f));
        sp.maxLife = RandSpark(0.24f, 0.44f);
        sp.life = sp.maxLife;
        sp.color = (i % 3 == 0) ? c2 : c1;
        sp.size = heavy ? 0.032f : 0.026f;
        game.sparks.push_back(sp);
    }
}

void SpawnSlashArc(Game &game, Vector3 hitPoint, const Camera3D &cam,
                   WeaponType weaponType, SwordAttackType attackType, bool wasRiposte)
{
    Vector3 camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camFwd, {0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camFwd);

    SlashArc arc{};
    // Nudge slightly toward the camera so the arc gleams cleanly over the enemy sprite
    arc.center = Vector3Subtract(hitPoint, Vector3Scale(camFwd, 0.12f));
    arc.maxLife = (weaponType == WeaponType::Battleaxe || wasRiposte) ? 0.28f : 0.22f;
    arc.life = arc.maxLife;

    if (attackType == SwordAttackType::Thrust || wasRiposte)
    {
        arc.isThrust = true;
        arc.axisA = camRight;
        arc.axisB = camUp;
        arc.radius = wasRiposte ? 0.56f : 0.42f;
        arc.thickness = wasRiposte ? 0.09f : 0.065f;
        arc.coreColor = WHITE;
        arc.glowColor = wasRiposte ? GOLD : Color{255, 220, 130, 255};
    }
    else
    {
        arc.isThrust = false;
        float dirSign = (attackType == SwordAttackType::LeftSlash) ? 1.0f : -1.0f;
        arc.axisA = Vector3Normalize(Vector3Add(Vector3Scale(camRight, dirSign * 0.86f),
                                                Vector3Scale(camUp, -0.50f)));
        arc.axisB = Vector3Normalize(Vector3Add(Vector3Scale(camFwd, -0.55f),
                                                Vector3Scale(camUp, 0.35f)));
        bool isAxe = (weaponType == WeaponType::Battleaxe);
        arc.radius = isAxe ? 0.88f : 0.64f;
        arc.thickness = isAxe ? 0.115f : 0.075f;
        arc.coreColor = WHITE;
        arc.glowColor = isAxe ? Color{255, 115, 70, 255} : Color{235, 240, 255, 255};
    }

    game.slashArcs.push_back(arc);
}

void UpdateSlashArcs(std::vector<SlashArc> &arcs, float dt)
{
    for (auto &a : arcs)
        a.life -= dt;

    size_t write = 0;
    for (size_t i = 0; i < arcs.size(); ++i)
    {
        if (arcs[i].life > 0.0f)
            arcs[write++] = arcs[i];
    }
    arcs.resize(write);
}

void DrawSlashArcs3D(const std::vector<SlashArc> &arcs)
{
    if (arcs.empty())
        return;

    rlDisableDepthMask();
    rlDisableBackfaceCulling();

    for (const auto &arc : arcs)
    {
        float alpha = Clamp(arc.life / arc.maxLife, 0.0f, 1.0f);
        float expand = 1.0f + (1.0f - alpha) * 0.22f;

        if (arc.isThrust)
        {
            // Sharp 4-point piercing impact flash
            float r = arc.radius * expand;
            float w = arc.thickness * alpha;
            Vector3 dirs[2] = {arc.axisA, arc.axisB};
            Vector3 perps[2] = {arc.axisB, arc.axisA};
            for (int k = 0; k < 2; ++k)
            {
                Vector3 tip1 = Vector3Add(arc.center, Vector3Scale(dirs[k], r));
                Vector3 tip2 = Vector3Subtract(arc.center, Vector3Scale(dirs[k], r));
                Vector3 side1 = Vector3Add(arc.center, Vector3Scale(perps[k], w));
                Vector3 side2 = Vector3Subtract(arc.center, Vector3Scale(perps[k], w));
                Color gCol = Fade(arc.glowColor, alpha * 0.85f);
                DrawTriangle3D(tip1, side1, side2, gCol);
                DrawTriangle3D(tip2, side2, side1, gCol);

                Vector3 cSide1 = Vector3Add(arc.center, Vector3Scale(perps[k], w * 0.42f));
                Vector3 cSide2 = Vector3Subtract(arc.center, Vector3Scale(perps[k], w * 0.42f));
                Color cCol = Fade(arc.coreColor, alpha);
                DrawTriangle3D(tip1, cSide1, cSide2, cCol);
                DrawTriangle3D(tip2, cSide2, cSide1, cCol);
            }
            continue;
        }

        // Tapered curved melee slash ribbon (outer colored glow + inner white-hot blade line)
        constexpr int SEGMENTS = 8;
        Vector3 normal = Vector3Normalize(Vector3CrossProduct(arc.axisA, arc.axisB));
        if (Vector3LengthSqr(normal) < 0.0001f)
            normal = {0.0f, 1.0f, 0.0f};

        for (int i = 0; i < SEGMENTS; ++i)
        {
            float u0 = static_cast<float>(i) / static_cast<float>(SEGMENTS);
            float u1 = static_cast<float>(i + 1) / static_cast<float>(SEGMENTS);
            float a0 = Lerp(-1.15f, 1.15f, u0);
            float a1 = Lerp(-1.15f, 1.15f, u1);

            Vector3 p0 = Vector3Add(arc.center,
                                    Vector3Add(Vector3Scale(arc.axisA, sinf(a0) * arc.radius * expand),
                                               Vector3Scale(arc.axisB, (cosf(a0) - 0.55f) * arc.radius * 0.55f)));
            Vector3 p1 = Vector3Add(arc.center,
                                    Vector3Add(Vector3Scale(arc.axisA, sinf(a1) * arc.radius * expand),
                                               Vector3Scale(arc.axisB, (cosf(a1) - 0.55f) * arc.radius * 0.55f)));

            float w0 = arc.thickness * sinf(u0 * PI) * alpha;
            float w1 = arc.thickness * sinf(u1 * PI) * alpha;

            Vector3 o0a = Vector3Add(p0, Vector3Scale(normal, w0));
            Vector3 o0b = Vector3Subtract(p0, Vector3Scale(normal, w0));
            Vector3 o1a = Vector3Add(p1, Vector3Scale(normal, w1));
            Vector3 o1b = Vector3Subtract(p1, Vector3Scale(normal, w1));

            Color gCol = Fade(arc.glowColor, alpha * 0.80f);
            DrawTriangle3D(o0a, o1a, o0b, gCol);
            DrawTriangle3D(o1a, o1b, o0b, gCol);

            Vector3 c0a = Vector3Add(p0, Vector3Scale(normal, w0 * 0.40f));
            Vector3 c0b = Vector3Subtract(p0, Vector3Scale(normal, w0 * 0.40f));
            Vector3 c1a = Vector3Add(p1, Vector3Scale(normal, w1 * 0.40f));
            Vector3 c1b = Vector3Subtract(p1, Vector3Scale(normal, w1 * 0.40f));

            Color cCol = Fade(arc.coreColor, alpha);
            DrawTriangle3D(c0a, c1a, c0b, cCol);
            DrawTriangle3D(c1a, c1b, c0b, cCol);
        }
    }

    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void UpdateSparks(std::vector<CombatSpark> &sparks, float dt)
{
    for (auto &sp : sparks)
    {
        sp.life -= dt;
        sp.velocity.y -= 11.0f * dt;
        sp.position = Vector3Add(sp.position, Vector3Scale(sp.velocity, dt));
        if (sp.position.y < 0.02f)
        {
            sp.position.y = 0.02f;
            sp.velocity.y = fabsf(sp.velocity.y) * 0.25f;
            sp.velocity.x *= 0.6f;
            sp.velocity.z *= 0.6f;
        }
    }

    size_t write = 0;
    for (size_t i = 0; i < sparks.size(); ++i)
    {
        if (sparks[i].life > 0.0f)
            sparks[write++] = sparks[i];
    }
    sparks.resize(write);
}

void DrawSparks3D(const std::vector<CombatSpark> &sparks)
{
    for (const auto &sp : sparks)
    {
        float alpha = Clamp(sp.life / sp.maxLife, 0.0f, 1.0f);
        Vector3 tail = Vector3Subtract(sp.position, Vector3Scale(sp.velocity, 0.028f));
        DrawLine3D(sp.position, tail, Fade(sp.color, alpha));
        DrawCube(sp.position, sp.size, sp.size, sp.size, Fade(sp.color, alpha));
    }
}

constexpr std::array<ZoneConfig, 4> ZONES = {{
    {"assets/dungeon_map.png",
     {"Sunken Crypt", {20, 24, 34, 255}, {45, 48, 56, 255}, {90, 95, 105, 255}, {55, 60, 70, 255}, false},
     -1, 1},
    {"assets/woods_map.png",
     {"Mire Woods", {95, 130, 118, 255}, {58, 92, 52, 255}, {88, 62, 42, 255}, {52, 36, 24, 255}, true},
     0, 2},
    {"assets/mine_map.png",
     {"Abandoned Mine", {18, 16, 22, 255}, {54, 46, 42, 255}, {96, 78, 68, 255}, {54, 42, 36, 255}, false},
     1, 3},
    {"assets/lighthouse_map.png",
     {"Old Lighthouse", {72, 92, 118, 255}, {62, 66, 74, 255}, {112, 114, 122, 255}, {64, 68, 76, 255}, true},
     2, -1},
}};

void EnterZone(Game &game, int zoneIndex, bool viaReturnPortal)
{
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(ZONES.size()))
        return;

    EnsureZoneInitialized(game, zoneIndex);
    ZoneState &zone = game.zones[static_cast<size_t>(zoneIndex)];
    game.currentZone = zoneIndex;
    game.projectiles.clear();

    Vector3 targetPos = zone.spawnPos;
    if (viaReturnPortal)
    {
        // Returning from a deeper zone: arrive at this zone's forward portal
        for (const auto &portal : zone.world.portals)
        {
            if (!portal.isReturn)
            {
                targetPos = portal.position;
                break;
            }
        }
    }

    game.player.position = targetPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    RevealMinimapAround(zone.world, targetPos, 9.0f);
}

void RespawnInCurrentZone(Game &game)
{
    ZoneState &zone = GetActiveZone(game);

    game.player.position = zone.spawnPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    game.player.health = game.player.maxHealth;
    game.player.mana = game.player.maxMana;
    game.player.isGrounded = false;
    game.player.isSprinting = false;
    game.player.isBlocking = false;
    game.player.parryTimer = 0.0f;
    game.player.bobTimer = 0.0f;
    game.player.bobOffset = 0.0f;
    game.player.damageFlashTimer = 0.0f;
    game.player.blockFlashTimer = 0.0f;
    game.player.parryFlashTimer = 0.0f;

    WeaponType keptWeapon = game.weapon.activeType;
    ResetWeapon(game.weapon);
    game.weapon.activeType = keptWeapon;

    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.riposteWindowTimer = 0.0f;
    game.footstepTimer = 0.0f;
    game.sparks.clear();
    game.slashArcs.clear();
    game.projectiles.clear();
    game.interactHint = InteractHint::None;
}

void HandleWeaponAction(Game &game)
{
    World &world = GetActiveZone(game).world;
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 rayDir = Vector3Normalize(Vector3Subtract(cam.target, cam.position));

    // Ranged / Magic projectile launch
    if (!IsMeleeWeapon(game.weapon))
    {
        Vector3 camRight = Vector3Normalize(Vector3CrossProduct(rayDir, {0.0f, 1.0f, 0.0f}));
        Vector3 camUp = Vector3CrossProduct(camRight, rayDir);
        Vector3 spawnOrigin = Vector3Add(cam.position, Vector3Scale(rayDir, 0.55f));
        spawnOrigin = Vector3Add(spawnOrigin, Vector3Scale(camRight, game.weapon.isAiming ? 0.0f : 0.14f));
        spawnOrigin = Vector3Add(spawnOrigin, Vector3Scale(camUp, -0.06f));

        if (game.weapon.activeType == WeaponType::Crossbow)
        {
            float dmg = GetWeaponDamage(game.weapon) * GetMeleeDamageMultiplier(game.player);
            SpawnProjectile(game.projectiles, ProjectileKind::Bolt, spawnOrigin, rayDir,
                            dmg, GetWeaponKnockback(game.weapon), game.weapon.attackId);
            AddCameraKick(game.camera, 1.4f, 0.0f);
        }
        else if (game.weapon.activeType == WeaponType::EmberStaff)
        {
            float dmg = GetWeaponDamage(game.weapon) * GetStaffDamageMultiplier(game.player);
            SpawnProjectile(game.projectiles, ProjectileKind::Fireball, spawnOrigin, rayDir,
                            dmg, GetWeaponKnockback(game.weapon), game.weapon.attackId);
            AddCameraKick(game.camera, 1.6f, 0.0f);
        }
        return;
    }

    // Melee attack (Sword = single precise hit, Battleaxe = up to 2-target cleave)
    Ray attackRay = {cam.position, rayDir};
    const float meleeRange = GetWeaponRange(game.weapon);
    RayCollision wallHit = RaycastWorld(attackRay, meleeRange, world.obstacles);
    float maxHitDist = wallHit.hit ? wallHit.distance : meleeRange;

    struct EnemyCandidate
    {
        Enemy *enemy;
        float dist;
        Vector3 hitPoint;
    };
    std::vector<EnemyCandidate> hits;

    // 1. Direct raycast hits first
    for (auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead)
            continue;

        AABB box = GetEnemyAABB(enemy);
        RayCollision hit = GetRayCollisionBox(attackRay, {box.min, box.max});
        if (hit.hit && hit.distance >= 0.0f && hit.distance <= maxHitDist)
            hits.push_back({&enemy, hit.distance, hit.point});
    }

    // 2. For Battleaxe cleave, also allow a close front-cone secondary target
    int maxTargets = GetWeaponMaxTargets(game.weapon);
    if (maxTargets > 1 && static_cast<int>(hits.size()) < maxTargets)
    {
        for (auto &enemy : world.enemies)
        {
            if (enemy.state == EnemyState::Dead)
                continue;
            bool already = false;
            for (const auto &c : hits)
                if (c.enemy == &enemy)
                    already = true;
            if (already)
                continue;

            Vector3 center = {enemy.position.x, enemy.position.y + enemy.height * 0.5f, enemy.position.z};
            Vector3 toEnemy = Vector3Subtract(center, cam.position);
            float dist = Vector3Length(toEnemy);
            if (dist <= meleeRange && dist > 0.01f)
            {
                Vector3 dir = Vector3Scale(toEnemy, 1.0f / dist);
                if (Vector3DotProduct(dir, rayDir) >= 0.76f &&
                    HasLineOfSight(cam.position, enemy.position, world.obstacles))
                {
                    hits.push_back({&enemy, dist, center});
                }
            }
        }
    }

    std::sort(hits.begin(), hits.end(),
              [](const EnemyCandidate &a, const EnemyCandidate &b)
              { return a.dist < b.dist; });

    int applied = 0;
    float baseDamage = GetWeaponDamage(game.weapon) * GetMeleeDamageMultiplier(game.player);
    float knockbackForce = GetWeaponKnockback(game.weapon);

    for (const auto &c : hits)
    {
        if (applied >= maxTargets)
            break;

        float damage = baseDamage;
        bool inFire = IsPointInBrazierLight(world, c.enemy->position);
        if (game.lighting.isNight && inFire)
            damage *= 1.25f;
        bool wasStaggered = (c.enemy->staggerTimer > 0.0f);
        EnemyType hitType = c.enemy->type;

        if (DamageEnemy(*c.enemy, damage, game.weapon.attackId, game.player.position, knockbackForce, inFire, false))
        {
            bool heavy = wasStaggered ||
                         (game.weapon.currentAttack == SwordAttackType::Thrust) ||
                         (game.weapon.activeType == WeaponType::Battleaxe);
            SpawnHitBurst(game, c.hitPoint, rayDir, hitType, heavy);

            if (applied == 0)
            {
                game.lastHitPoint = c.hitPoint;
                game.hitIndicatorTimer = 0.25f;
                game.hitStopTimer = heavy ? 0.06f : 0.035f;
                SpawnSlashArc(game, c.hitPoint, cam, game.weapon.activeType,
                              game.weapon.currentAttack, wasStaggered);
                PlaySfx3D(game.audio, SfxId::HitFlesh, c.hitPoint, cam, 0.85f);
            }
            if (c.enemy->state == EnemyState::Dead)
                DropEnemyLoot(world.pickups, *c.enemy);
            applied++;
        }
    }

    if (applied == 0 && wallHit.hit)
    {
        game.lastHitPoint = wallHit.point;
        game.hitIndicatorTimer = 0.20f;
        SpawnExplosionSparks(game, wallHit.point, 10, 1.5f, 4.4f, ORANGE);
        PlaySfx3D(game.audio, SfxId::HitWall, wallHit.point, cam, 0.65f);
    }
}

void UpdateInteractHint(Game &game)
{
    const World &world = GetActiveZone(game).world;
    bool rainingOutdoors = world.theme.isOutdoor && (game.weather.type == WeatherType::Rain || game.weather.intensity > 0.35f);

    if (FindNearestUnlitBrazier(world, game.player.position) != nullptr)
    {
        if (rainingOutdoors)
            game.interactHint = InteractHint::BrazierRainBlocked;
        else
            game.interactHint = (GetItemCount(game.player, ItemType::Fuel) > 0)
                                    ? InteractHint::BrazierCanLight
                                    : InteractHint::BrazierNeedFuel;
    }
    else if (FindNearestClosedDoor(world, game.player.position) != nullptr)
    {
        game.interactHint = (GetItemCount(game.player, ItemType::Key) > 0)
                                ? InteractHint::DoorCanOpen
                                : InteractHint::DoorNeedKey;
    }
    else if (FindNearestPortal(world, game.player.position) != nullptr)
    {
        game.interactHint = InteractHint::Portal;
    }
    else
    {
        game.interactHint = InteractHint::None;
    }
}

void UpdateCrafting(Game &game)
{
    if (IsKeyPressed(KEY_C) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        game.state = GameState::Playing;
        return;
    }

    static constexpr int RECIPE_KEYS[6] = {KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX};
    int count = GetCraftRecipeCount();
    for (int i = 0; i < count && i < 6; ++i)
    {
        if (IsKeyPressed(RECIPE_KEYS[i]))
        {
            if (TryCraftRecipe(game.player, i))
            {
                PlaySfx(game.audio, SfxId::Craft, 0.85f);
                ShowToast(game, TextFormat("Crafted: %s", GetCraftRecipe(i).name), 1.8f);
            }
            else if (IsCraftRecipeMaxed(game.player, i))
            {
                ShowToast(game, "Already at MAX upgrade level!", 1.5f);
            }
            else
            {
                ShowToast(game, "Not enough materials!", 1.5f);
            }
        }
    }
}

void UpdatePlaying(Game &game, float dt)
{
    ZoneState &zone = GetActiveZone(game);
    World &world = zone.world;
    UpdateGameCamera(game.camera, GetPlayerEyePosition(game.player), dt);
    UpdateSparks(game.sparks, dt);
    UpdateSlashArcs(game.slashArcs, dt);

    if (game.riposteWindowTimer > 0.0f)
        game.riposteWindowTimer = fmaxf(0.0f, game.riposteWindowTimer - dt);

    if (game.hitStopTimer > 0.0f)
    {
        game.hitStopTimer -= dt;
        return;
    }

    // Open Field Forge Crafting at any lit Brazier
    if (IsKeyPressed(KEY_C))
    {
        if (game.playerInFirelight)
        {
            game.player.isBlocking = false;
            SetWeaponBlocking(game.weapon, false);
            SetWeaponAiming(game.weapon, false);
            game.state = GameState::Crafting;
            return;
        }
        ShowToast(game, "Stand near a lit Brazier to Craft!", 2.0f);
    }

    // Weapon hotbar switching (1-4)
    auto trySwitch = [&](WeaponType next)
    {
        if (game.weapon.activeType != next)
        {
            SwitchWeapon(game.weapon, next);
            game.player.isBlocking = false;
            game.player.parryTimer = 0.0f;
            game.riposteWindowTimer = 0.0f;
        }
    };
    if (IsKeyPressed(KEY_ONE))
        trySwitch(WeaponType::Sword);
    else if (IsKeyPressed(KEY_TWO))
        trySwitch(WeaponType::Battleaxe);
    else if (IsKeyPressed(KEY_THREE))
        trySwitch(WeaponType::Crossbow);
    else if (IsKeyPressed(KEY_FOUR))
        trySwitch(WeaponType::EmberStaff);

    // Immediate Riposte on LMB right after a successful Parry
    bool triggeredRiposte = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && game.riposteWindowTimer > 0.0f && IsMeleeWeapon(game.weapon))
    {
        game.riposteWindowTimer = 0.0f;
        game.player.isBlocking = false;
        game.player.parryTimer = 0.0f;
        if (StartWeaponRiposte(game.weapon))
        {
            triggeredRiposte = true;
            PlaySfx(game.audio, SfxId::SwingThrust, 0.85f);
        }
    }

    // RMB: Block/Parry for melee weapons, Aim Zoom for Crossbow
    if (!triggeredRiposte)
    {
        if (IsMeleeWeapon(game.weapon))
        {
            SetWeaponAiming(game.weapon, false);
            bool wantBlock = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
            bool wasBlocking = game.player.isBlocking;
            SetWeaponBlocking(game.weapon, wantBlock);
            game.player.isBlocking = (game.weapon.state == WeaponState::Blocking);
            if (!wasBlocking && game.player.isBlocking)
                game.player.parryTimer = PARRY_WINDOW_SEC;
            else if (!game.player.isBlocking)
                game.player.parryTimer = 0.0f;
        }
        else
        {
            SetWeaponBlocking(game.weapon, false);
            game.player.isBlocking = false;
            game.player.parryTimer = 0.0f;
            SetWeaponAiming(game.weapon, IsMouseButtonDown(MOUSE_BUTTON_RIGHT));
        }
    }

    // Smooth camera FOV zoom when aiming Crossbow
    float targetFov = Lerp(60.0f, 42.0f, game.weapon.aimBlend);
    game.camera.playerCamera.fovy = Lerp(game.camera.playerCamera.fovy, targetFov, Clamp(dt * 12.0f, 0.0f, 1.0f));

    Vector3 moveDir = {0.0f, 0.0f, 0.0f};
    Vector3 forward = GetCameraForward(game.camera);
    Vector3 right = GetCameraRight(game.camera);

    if (IsKeyDown(KEY_W))
        moveDir = Vector3Add(moveDir, forward);
    if (IsKeyDown(KEY_S))
        moveDir = Vector3Subtract(moveDir, forward);
    if (IsKeyDown(KEY_D))
        moveDir = Vector3Add(moveDir, right);
    if (IsKeyDown(KEY_A))
        moveDir = Vector3Subtract(moveDir, right);

    bool jumpPressed = IsKeyPressed(KEY_SPACE);
    bool sprintHeld = IsKeyDown(KEY_LEFT_SHIFT) && !game.weapon.isAiming;
    UpdatePlayer(game.player, moveDir, jumpPressed, sprintHeld, dt, world.obstacles);

    // LMB attack / fire / cast
    if (!triggeredRiposte && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !game.player.isBlocking &&
        game.weapon.state == WeaponState::Idle)
    {
        if (game.weapon.activeType == WeaponType::Crossbow)
        {
            if (GetItemCount(game.player, ItemType::Bolt) <= 0)
            {
                ShowToast(game, "Out of Bolts! Craft at a lit Brazier [C]", 1.8f);
            }
            else if (StartWeaponSwing(game.weapon))
            {
                game.player.inventory[ItemType::Bolt] -= 1;
                PlaySfx(game.audio, SfxId::CrossbowFire, 0.80f);
            }
        }
        else if (game.weapon.activeType == WeaponType::EmberStaff)
        {
            if (!ConsumeMana(game.player, FIREBALL_MANA_COST))
            {
                ShowToast(game, "Not enough Mana! Drink Mana Potion [J]", 1.8f);
            }
            else if (StartWeaponSwing(game.weapon))
            {
                PlaySfx(game.audio, SfxId::FireballCast, 0.82f);
            }
        }
        else if (StartWeaponSwing(game.weapon))
        {
            SfxId swingSfx = (game.weapon.currentAttack == SwordAttackType::Thrust)
                                 ? SfxId::SwingThrust
                                 : SfxId::SwingLight;
            PlaySfx(game.audio, swingSfx, 0.72f);
        }
    }

    bool isMoving = game.player.isGrounded &&
                    (game.player.velocity.x * game.player.velocity.x +
                         game.player.velocity.z * game.player.velocity.z >
                     0.01f);

    if (isMoving)
    {
        game.footstepTimer -= dt;
        if (game.footstepTimer <= 0.0f)
        {
            PlaySfx(game.audio, SfxId::Footstep, 0.32f, 0.12f);
            game.footstepTimer = game.player.isSprinting ? 0.42f : 0.56f;
        }
    }
    else
    {
        game.footstepTimer = 0.12f;
    }

    if (IsKeyPressed(KEY_T))
        AdvanceWorldClock(game.clock, 2.0f);
    if (IsKeyPressed(KEY_R))
        ToggleWeather(game.weather);
    if (IsKeyPressed(KEY_F5))
    {
        if (SaveGameState(game))
        {
            PlaySfx(game.audio, SfxId::Craft, 0.70f);
            ShowToast(game, "Game Saved! [F9 to Load]", 2.0f);
        }
        else
        {
            ShowToast(game, "Failed to Save Game!", 2.0f);
        }
    }
    if (IsKeyPressed(KEY_F9))
    {
        if (LoadGameState(game))
        {
            PlaySfx(game.audio, SfxId::Pickup, 0.75f);
            ShowToast(game, "Game Loaded!", 2.0f);
            return;
        }
        ShowToast(game, "No Save File Found!", 1.8f);
    }

    UpdateAtmosphere(game.clock, game.weather, game.player.position, world.theme.isOutdoor, dt);
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, world.theme.skyColor, world.theme.isOutdoor);

    for (auto &z : game.zones)
    {
        if (z.initialized)
            UpdateBraziers(z.world, game.weather.intensity, dt);
    }

    if (UpdateWeapon(game.weapon, isMoving, game.player.isSprinting, dt))
        HandleWeaponAction(game);

    bool rainingOutdoors = world.theme.isOutdoor && (game.weather.type == WeatherType::Rain || game.weather.intensity > 0.35f);
    ProjectileEvents projEvents = UpdateProjectiles(game.projectiles, world, game.player,
                                                    game.lighting.isNight, rainingOutdoors, dt);
    if (projEvents.fireballBurst)
    {
        SpawnExplosionSparks(game, projEvents.eventPos, 18, 2.0f, 6.2f, ORANGE);
        PlaySfx3D(game.audio, SfxId::BrazierLight, projEvents.eventPos, game.camera.playerCamera, 0.90f);
    }
    if (projEvents.brazierIgnited)
    {
        RevealMinimapAround(world, projEvents.brazierPos, 9.0f);
        ShowToast(game, "Brazier Ignited by Fireball!", 2.0f);
    }
    if (projEvents.hitEnemy)
    {
        game.hitIndicatorTimer = 0.28f;
        game.lastHitPoint = projEvents.eventPos;
        SpawnHitBurst(game, projEvents.eventPos, {0.0f, 0.5f, 0.0f}, EnemyType::CursedGuard, false);
        PlaySfx3D(game.audio, SfxId::HitFlesh, projEvents.eventPos, game.camera.playerCamera, 0.85f);
    }
    else if (projEvents.hitWall)
    {
        SpawnExplosionSparks(game, projEvents.eventPos, 6, 1.2f, 3.0f, LIGHTGRAY);
        PlaySfx3D(game.audio, SfxId::HitWall, projEvents.eventPos, game.camera.playerCamera, 0.65f);
    }
    if (projEvents.playerParried)
    {
        TriggerWeaponBlockRecoil(game.weapon, true);
        AddCameraKick(game.camera, 2.0f, -2.8f);
        SpawnSteelSparks(game, true);
        game.hitStopTimer = 0.06f;
        PlaySfx3D(game.audio, SfxId::Parry, projEvents.eventPos, game.camera.playerCamera, 0.95f);
    }
    else if (projEvents.playerBlocked)
    {
        TriggerWeaponBlockRecoil(game.weapon, false);
        AddCameraKick(game.camera, -1.2f, 1.4f);
        SpawnSteelSparks(game, false);
        PlaySfx3D(game.audio, SfxId::Block, projEvents.eventPos, game.camera.playerCamera, 0.85f);
    }
    else if (projEvents.playerHit)
    {
        AddCameraKick(game.camera, -1.8f, 2.2f);
        PlaySfx(game.audio, SfxId::PlayerHurt, 0.85f);
    }

    EnemyUpdateResult enemyEvents = UpdateEnemies(world.enemies, game.player, dt,
                                                  world.obstacles, world.navGrid, game.lighting.isNight);
    for (const auto &shot : enemyEvents.shots)
    {
        SpawnProjectile(game.projectiles, ProjectileKind::DarkOrb, shot.origin, shot.direction,
                        shot.damage, 4.0f, 0, true);
        PlaySfx3D(game.audio, SfxId::FireballCast, shot.origin, game.camera.playerCamera, 0.72f);
    }
    if (enemyEvents.bossPhaseTriggered)
    {
        AddCameraKick(game.camera, 2.8f, 0.0f);
        PlaySfx(game.audio, SfxId::BossRoar, 0.95f, 0.02f);
        ShowToast(game, "WARDEN OF THE TIDE ENRAGES — PHASE II!", 3.2f);
    }
    if (enemyEvents.bossDefeated && !game.bossDefeated)
    {
        game.bossDefeated = true;
        PlaySfx(game.audio, SfxId::Craft, 0.95f);
        game.state = GameState::Victory;
        return;
    }
    if (enemyEvents.playerParried)
    {
        TriggerWeaponBlockRecoil(game.weapon, true);
        AddCameraKick(game.camera, 2.2f, -3.4f);
        SpawnSteelSparks(game, true);
        game.hitStopTimer = 0.075f;
        game.riposteWindowTimer = RIPOSTE_WINDOW_SEC;
        PlaySfx3D(game.audio, SfxId::Parry, enemyEvents.eventPos, game.camera.playerCamera, 0.95f);
    }
    else if (enemyEvents.playerBlocked)
    {
        TriggerWeaponBlockRecoil(game.weapon, false);
        AddCameraKick(game.camera, -1.4f, 1.8f);
        SpawnSteelSparks(game, false);
        PlaySfx3D(game.audio, SfxId::Block, enemyEvents.eventPos, game.camera.playerCamera, 0.85f);
    }
    else if (enemyEvents.playerHit)
    {
        float sideRoll = (GetRandomValue(0, 1) == 0) ? -2.4f : 2.4f;
        AddCameraKick(game.camera, -2.0f, sideRoll);
        PlaySfx(game.audio, SfxId::PlayerHurt, 0.82f);
    }

    if (world.enemies.empty())
        zone.cleared = true;

    size_t prevPickups = world.pickups.size();
    UpdatePickups(world.pickups, game.player, dt);
    if (world.pickups.size() < prevPickups)
        PlaySfx(game.audio, SfxId::Pickup, 0.60f);

    if (IsKeyPressed(KEY_H) && GetItemCount(game.player, ItemType::HealthPotion) > 0)
    {
        if (HealPlayer(game.player, 35.0f))
        {
            game.player.inventory[ItemType::HealthPotion] -= 1;
            PlaySfx(game.audio, SfxId::Pickup, 0.55f);
        }
    }

    if (IsKeyPressed(KEY_J) && GetItemCount(game.player, ItemType::ManaPotion) > 0)
    {
        if (RestoreMana(game.player, 55.0f))
        {
            game.player.inventory[ItemType::ManaPotion] -= 1;
            PlaySfx(game.audio, SfxId::Pickup, 0.55f);
        }
    }

    if (IsKeyPressed(KEY_E))
    {
        if (const Brazier *brazier = FindNearestUnlitBrazier(world, game.player.position);
            brazier != nullptr && TryLightNearestBrazier(world, game.player, rainingOutdoors))
        {
            PlaySfx3D(game.audio, SfxId::BrazierLight, brazier->position, game.camera.playerCamera, 0.90f);
            RevealMinimapAround(world, brazier->position, brazier->lightRadius + 2.5f);
        }
        else if (TryOpenNearestDoor(world, game.player))
        {
            PlaySfx(game.audio, SfxId::DoorOpen, 0.80f);
        }
        else if (const Portal *portal = FindNearestPortal(world, game.player.position))
        {
            if (portal->targetZone >= 0 && portal->targetZone < static_cast<int>(game.zones.size()))
            {
                PlaySfx(game.audio, SfxId::DoorOpen, 0.65f);
                EnterZone(game, portal->targetZone, portal->isReturn);
                const ZoneTheme &newTheme = GetActiveZone(game).world.theme;
                game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, newTheme.skyColor, newTheme.isOutdoor);
            }
        }
    }

    World &currentWorld = GetActiveZone(game).world;
    game.playerInFirelight = IsPointInBrazierLight(currentWorld, game.player.position);
    float revealRadius = game.lighting.isNight ? (game.playerInFirelight ? 9.5f : 6.5f) : 10.5f;
    RevealMinimapAround(currentWorld, game.player.position, revealRadius);
    UpdateInteractHint(game);
}

void UpdateDeadScene(Game &game, float dt)
{
    const float deadDuration = 2.5f;
    game.deadTimer += dt;

    float t = Clamp(game.deadTimer / 0.8f, 0.0f, 1.0f);
    float fallEyeY = Lerp(game.player.eyeHeight, 0.35f, t);

    game.camera.pitch = Lerp(game.camera.pitch, 18.0f * DEG2RAD, Clamp(dt * 3.0f, 0.0f, 1.0f));
    Vector3 fallenPos = {game.player.position.x, game.player.position.y + fallEyeY, game.player.position.z};
    Vector3 forward = {
        sinf(game.camera.yaw) * cosf(game.camera.pitch),
        sinf(game.camera.pitch),
        -cosf(game.camera.yaw) * cosf(game.camera.pitch)};
    game.camera.playerCamera.position = fallenPos;
    game.camera.playerCamera.target = Vector3Add(fallenPos, forward);

    bool skipPressed = (game.deadTimer >= 1.0f) && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER));
    if (game.deadTimer >= deadDuration || skipPressed)
    {
        RespawnInCurrentZone(game);
        game.state = GameState::Playing;
    }
}
} // namespace

void EnsureZoneInitialized(Game &game, int zoneIndex)
{
    if (zoneIndex < 0 || zoneIndex >= static_cast<int>(ZONES.size()))
        return;

    const ZoneConfig &cfg = ZONES[static_cast<size_t>(zoneIndex)];
    ZoneState &zone = game.zones[static_cast<size_t>(zoneIndex)];
    if (zone.initialized)
        return;

    zone.spawnPos = {0.0f, 0.0f, 0.0f};
    if (!LoadDungeonFromImage(zone.world, cfg.mapPath, zone.spawnPos))
        InitWorld(zone.world);

    zone.world.theme = cfg.theme;
    for (auto &portal : zone.world.portals)
        portal.targetZone = portal.isReturn ? cfg.prevZone : cfg.nextZone;
    zone.initialized = true;
    zone.cleared = zone.world.enemies.empty();
}

void ResetGame(Game &game)
{
    game.zones.assign(ZONES.size(), ZoneState{});
    InitPlayer(game.player, {0.0f, 0.0f, 0.0f});
    game.player.inventory[ItemType::Fuel] = 1;
    game.player.inventory[ItemType::Bolt] = 8;
    game.player.inventory[ItemType::ManaPotion] = 1;
    ResetWeapon(game.weapon);
    InitAtmosphere(game.clock, game.weather);
    game.interactHint = InteractHint::None;
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.riposteWindowTimer = 0.0f;
    game.deadTimer = 0.0f;
    game.footstepTimer = 0.0f;
    game.elapsedTime = 0.0f;
    game.playerInFirelight = false;
    game.bossDefeated = false;
    game.statusToast.clear();
    game.statusToastTimer = 0.0f;
    game.sparks.clear();
    game.slashArcs.clear();
    game.projectiles.clear();
    EnterZone(game, 0, false);
    const ZoneTheme &theme = GetActiveZone(game).world.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
}

void InitGame(Game &game)
{
    InitAudioSystem(game.audio);
    InitLightingSystem(game.lightingSys);
    InitWeapon(game.weapon);
    ApplyLightingShaderToModel(game.lightingSys, game.weapon.model);
    ApplyLightingShaderToModel(game.lightingSys, game.weapon.cubeModel);
    // Keep sphereModel unlit so the Ember Staff crystal orb glows vividly in darkness
    if (FileExists("assets/sprites/portalSheet.png"))
    {
        game.portalTexture = LoadTexture("assets/sprites/portalSheet.png");
        if (game.portalTexture.id != 0)
            SetTextureFilter(game.portalTexture, TEXTURE_FILTER_POINT);
    }
    game.enemySprites = LoadAllEnemySprites();
    game.state = GameState::Title;
    ResetGame(game);
}

void UnloadGame(Game &game)
{
    if (game.portalTexture.id != 0)
    {
        UnloadTexture(game.portalTexture);
        game.portalTexture = {};
    }
    UnloadAllEnemySprites(game.enemySprites);
    UnloadWeapon(game.weapon);
    UnloadLightingSystem(game.lightingSys);
    UnloadAudioSystem(game.audio);
}

void UpdateGame(Game &game, float dt)
{
    game.elapsedTime += dt;
    if (game.statusToastTimer > 0.0f)
        game.statusToastTimer = fmaxf(0.0f, game.statusToastTimer - dt);

    switch (game.state)
    {
    case GameState::Title:
    {
        const ZoneTheme &theme = GetActiveZone(game).world.theme;
        game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
        if (IsKeyPressed(KEY_N))
        {
            ResetGame(game);
            DisableCursor();
            PollInputEvents();
            game.state = GameState::Playing;
        }
        else if (IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            if (HasSaveFile())
            {
                if (LoadGameState(game))
                    ShowToast(game, "Loaded Saved Journey!", 2.0f);
            }
            DisableCursor();
            PollInputEvents();
            game.state = GameState::Playing;
        }
        break;
    }

    case GameState::Playing:
        UpdatePlaying(game, dt);
        if (game.player.health <= 0.0f)
        {
            game.deadTimer = 0.0f;
            game.state = GameState::DeadScene;
        }
        break;

    case GameState::Crafting:
        UpdateCrafting(game);
        break;

    case GameState::Victory:
        if (IsKeyPressed(KEY_SPACE))
        {
            game.state = GameState::Playing;
        }
        else if (IsKeyPressed(KEY_ENTER))
        {
            ResetGame(game);
            game.state = GameState::Playing;
        }
        break;

    case GameState::DeadScene:
        UpdateDeadScene(game, dt);
        break;
    }

    if (game.hitIndicatorTimer > 0.0f)
        game.hitIndicatorTimer = fmaxf(0.0f, game.hitIndicatorTimer - dt);
}

void DrawGame3D(const Game &game)
{
    const World &activeWorld = GetActiveZone(game).world;

    static std::vector<FireLight> dynamicLights;
    dynamicLights.clear();
    for (const auto &p : game.projectiles)
    {
        if (p.alive && p.kind == ProjectileKind::Fireball)
            dynamicLights.push_back({p.position, 7.5f});
    }
    if (game.weapon.activeType == WeaponType::EmberStaff)
    {
        Vector3 staffGlowPos = Vector3Add(game.camera.playerCamera.position,
                                          Vector3Scale(GetCameraForward(game.camera), 0.7f));
        dynamicLights.push_back({staffGlowPos, 4.8f});
    }

    UpdateLightingUniforms(game.lightingSys, game.clock, game.weather, game.lighting,
                           game.camera.playerCamera, activeWorld, game.elapsedTime, &dynamicLights);

    static std::vector<FireLight> activeFireLights;
    activeFireLights.clear();
    for (const auto &brazier : activeWorld.braziers)
    {
        if (brazier.isLit)
            activeFireLights.push_back({brazier.position, brazier.lightRadius * 1.45f});
    }
    for (const auto &dl : dynamicLights)
        activeFireLights.push_back(dl);

    float enemyFogDensity = activeWorld.theme.isOutdoor
                                ? (game.lighting.isNight ? 0.052f : 0.018f) + game.weather.intensity * 0.032f
                                : (game.lighting.isNight ? 0.062f : 0.040f);

    BeginMode3D(game.camera.playerCamera);
    if (game.lightingSys.ready)
    {
        SetLightingModelIdentity(game.lightingSys);
        SetLightingSurfaceDetail(game.lightingSys, 1.0f);
        BeginShaderMode(game.lightingSys.shader);
        DrawWorldLit(activeWorld, game.lighting, game.elapsedTime, true);
        EndShaderMode();

        SetLightingModelIdentity(game.lightingSys);
        SetLightingSurfaceDetail(game.lightingSys, 0.0f);
        BeginShaderMode(game.lightingSys.shader);
        DrawPickups(activeWorld.pickups);
        EndShaderMode();
    }
    else
    {
        DrawWorldLit(activeWorld, game.lighting, game.elapsedTime, false);
        DrawPickups(activeWorld.pickups);
    }

    // Ground contact shadows & portal rune pools anchor 2D sprites to the 3D floor
    rlDisableDepthMask();
    DrawWorldGroundDecals(activeWorld, game.elapsedTime);
    DrawEnemyGroundShadows(activeWorld.enemies);
    rlEnableDepthMask();

    // 3D emissive flames & projectiles
    DrawWorldFlames(activeWorld, game.lighting, game.elapsedTime, game.lightingSys.ready);
    DrawProjectiles3D(game.projectiles, game.elapsedTime);

    // Unified far-to-near depth-sorted billboard pass (Portals + Enemies together)
    // Uses cutoutShader / portalShader + disabled depth writes to eliminate transparent-box clipping
    struct BillboardEntry
    {
        bool isPortal;
        size_t index;
        float distSq;
    };
    static std::vector<BillboardEntry> billboards;
    billboards.clear();
    billboards.reserve(activeWorld.portals.size() + activeWorld.enemies.size());

    for (size_t i = 0; i < activeWorld.portals.size(); ++i)
    {
        billboards.push_back({true, i,
                              Vector3DistanceSqr(activeWorld.portals[i].position, game.camera.playerCamera.position)});
    }
    for (size_t i = 0; i < activeWorld.enemies.size(); ++i)
    {
        billboards.push_back({false, i,
                              Vector3DistanceSqr(activeWorld.enemies[i].position, game.camera.playerCamera.position)});
    }

    std::sort(billboards.begin(), billboards.end(),
              [](const BillboardEntry &a, const BillboardEntry &b)
              { return a.distSq > b.distSq; });

    rlDisableDepthMask();
    bool cutoutActive = false;
    for (const auto &entry : billboards)
    {
        if (entry.isPortal)
        {
            if (cutoutActive)
            {
                EndShaderMode();
                cutoutActive = false;
            }
            DrawSinglePortalBillboard(activeWorld.portals[entry.index], game.camera.playerCamera,
                                      game.elapsedTime, game.lightingSys, &game.portalTexture);
        }
        else
        {
            if (game.lightingSys.cutoutReady && !cutoutActive)
            {
                BeginShaderMode(game.lightingSys.cutoutShader);
                cutoutActive = true;
            }
            DrawSingleEnemyBillboard(activeWorld.enemies[entry.index], game.camera.playerCamera,
                                     game.enemySprites, game.elapsedTime,
                                     &game.lighting, &activeFireLights, enemyFogDensity);
        }
    }
    if (cutoutActive)
        EndShaderMode();
    rlEnableDepthMask();

    DrawWeather3D(game.weather, game.player.position, activeWorld.theme.isOutdoor);
    DrawSparks3D(game.sparks);
    DrawSlashArcs3D(game.slashArcs);

    SetLightingSurfaceDetail(game.lightingSys, 0.0f);
    DrawWeapon(game.weapon, game.camera.playerCamera);
    EndMode3D();
}

ZoneState &GetActiveZone(Game &game)
{
    return game.zones[static_cast<size_t>(game.currentZone)];
}

const ZoneState &GetActiveZone(const Game &game)
{
    return game.zones[static_cast<size_t>(game.currentZone)];
}
