#include "game.h"
#include <raymath.h>
#include <algorithm>
#include <array>
#include "collisions.h"
#include "crafting.h"
#include "item.h"

namespace
{
constexpr float PARRY_WINDOW_SEC = 0.24f;
constexpr float RIPOSTE_WINDOW_SEC = 0.90f;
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

void UpdateSparks(std::vector<CombatSpark> &sparks, float dt)
{
    for (auto &sp : sparks)
    {
        sp.life -= dt;
        sp.velocity.y -= 11.0f * dt;
        sp.position = Vector3Add(sp.position, Vector3Scale(sp.velocity, dt));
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
        Vector3 tail = Vector3Subtract(sp.position, Vector3Scale(sp.velocity, 0.025f));
        DrawLine3D(sp.position, tail, Fade(sp.color, alpha));
        DrawCube(sp.position, 0.022f, 0.022f, 0.022f, Fade(sp.color, alpha));
    }
}

constexpr std::array<ZoneConfig, 2> ZONES = {{
    {"assets/dungeon_map.png",
     {"Sunken Crypt", {20, 24, 34, 255}, {45, 48, 56, 255}, {90, 95, 105, 255}, {55, 60, 70, 255}, false},
     1},
    {"assets/woods_map.png",
     {"Mire Woods", {95, 130, 118, 255}, {58, 92, 52, 255}, {88, 62, 42, 255}, {52, 36, 24, 255}, true},
     0},
}};

void EnterZone(Game &game, int zoneIndex)
{
    const ZoneConfig &cfg = ZONES[static_cast<size_t>(zoneIndex)];
    ZoneState &zone = game.zones[static_cast<size_t>(zoneIndex)];
    const bool revisiting = zone.initialized;
    game.currentZone = zoneIndex;
    game.projectiles.clear();

    if (!zone.initialized)
    {
        zone.spawnPos = {0.0f, 0.0f, 0.0f};
        if (!LoadDungeonFromImage(zone.world, cfg.mapPath, zone.spawnPos))
            InitWorld(zone.world);

        if (zone.world.enemies.empty())
        {
            struct DefaultSpawn
            {
                Vector3 offset;
                EnemyType type;
            };
            const DefaultSpawn defaults[2] = {
                {{-4.0f, 0.0f, -6.0f}, EnemyType::Skeleton},
                {{4.0f, 0.0f, -6.0f}, EnemyType::Goblin}};

            for (const auto &sp : defaults)
            {
                Enemy enemy;
                InitEnemy(enemy, Vector3Add(zone.spawnPos, sp.offset), sp.type);
                if (!CheckWorldCollision(GetEnemyAABB(enemy), zone.world.obstacles))
                    zone.world.enemies.push_back(enemy);
            }
        }

        zone.world.theme = cfg.theme;
        for (auto &portal : zone.world.portals)
            portal.targetZone = cfg.nextZone;
        zone.initialized = true;
        zone.cleared = zone.world.enemies.empty();
    }

    Vector3 targetPos = zone.spawnPos;
    if (revisiting && !zone.world.portals.empty())
        targetPos = zone.world.portals[0].position;

    game.player.position = targetPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    RevealMinimapAround(zone.world, targetPos, 9.0f);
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
    game.statusToast.clear();
    game.statusToastTimer = 0.0f;
    game.sparks.clear();
    game.projectiles.clear();
    EnterZone(game, 0);
    const ZoneTheme &theme = GetActiveZone(game).world.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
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
        if (game.lighting.isNight && IsPointInBrazierLight(world, c.enemy->position))
            damage *= 1.25f;

        if (DamageEnemy(*c.enemy, damage, game.weapon.attackId, game.player.position, knockbackForce))
        {
            if (applied == 0)
            {
                game.lastHitPoint = c.hitPoint;
                game.hitIndicatorTimer = 0.4f;
                bool heavy = (game.weapon.currentAttack == SwordAttackType::Thrust) ||
                             (game.weapon.activeType == WeaponType::Battleaxe);
                game.hitStopTimer = heavy ? 0.06f : 0.035f;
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
        game.hitIndicatorTimer = 0.4f;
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
            game.footstepTimer = game.player.isSprinting ? 0.34f : 0.46f;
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
    ProjectileEvents projEvents = UpdateProjectiles(game.projectiles, world, game.lighting.isNight, rainingOutdoors, dt);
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
        game.hitIndicatorTimer = 0.35f;
        game.lastHitPoint = projEvents.eventPos;
        PlaySfx3D(game.audio, SfxId::HitFlesh, projEvents.eventPos, game.camera.playerCamera, 0.85f);
    }
    else if (projEvents.hitWall)
    {
        SpawnExplosionSparks(game, projEvents.eventPos, 6, 1.2f, 3.0f, LIGHTGRAY);
        PlaySfx3D(game.audio, SfxId::HitWall, projEvents.eventPos, game.camera.playerCamera, 0.65f);
    }

    EnemyUpdateResult enemyEvents = UpdateEnemies(world.enemies, game.player, dt,
                                                  world.obstacles, world.navGrid, game.lighting.isNight);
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
            PlaySfx(game.audio, SfxId::DoorOpen, 0.65f);
            EnterZone(game, portal->targetZone);
            const ZoneTheme &newTheme = GetActiveZone(game).world.theme;
            game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, newTheme.skyColor, newTheme.isOutdoor);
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

void InitGame(Game &game)
{
    InitAudioSystem(game.audio);
    InitLightingSystem(game.lightingSys);
    InitWeapon(game.weapon);
    ApplyLightingShaderToModel(game.lightingSys, game.weapon.model);
    ApplyLightingShaderToModel(game.lightingSys, game.weapon.cubeModel);
    // Keep sphereModel unlit so the Ember Staff crystal orb glows vividly in darkness
    game.enemySprites = LoadAllEnemySprites();
    game.state = GameState::Title;
    ResetGame(game);
}

void UnloadGame(Game &game)
{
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
        if (IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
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

    DrawWorldEmissive(activeWorld, game.lighting, game.elapsedTime, game.lightingSys.ready);
    DrawEnemies(activeWorld.enemies, game.camera.playerCamera, game.enemySprites,
                &game.lighting, &activeFireLights, enemyFogDensity);
    DrawProjectiles3D(game.projectiles, game.elapsedTime);
    DrawWeather3D(game.weather, game.player.position, activeWorld.theme.isOutdoor);
    DrawSparks3D(game.sparks);
    if (game.hitIndicatorTimer > 0.0f)
        DrawSphere(game.lastHitPoint, 0.08f, ORANGE);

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
