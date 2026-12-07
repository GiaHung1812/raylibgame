#include "game.h"
#include <raymath.h>
#include <array>
#include "collisions.h"
#include "item.h"

namespace
{
constexpr float PARRY_WINDOW_SEC = 0.24f;
constexpr float RIPOSTE_WINDOW_SEC = 0.90f;

float RandSpark(float minVal, float maxVal)
{
    float u = static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f;
    return minVal + (maxVal - minVal) * u;
}

void SpawnSteelSparks(Game &game, bool isParry)
{
    const Camera3D &cam = game.camera.playerCamera;
    Vector3 camForward = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, {0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camForward);

    // Origin right where the enemy strike meets the raised guard blade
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

    if (!zone.initialized)
    {
        zone.spawnPos = {0.0f, 0.0f, 0.0f};
        if (!LoadDungeonFromImage(zone.world, cfg.mapPath, zone.spawnPos))
            InitWorld(zone.world);

        // Spawn default test enemies if map has no enemy spawn pixels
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

    // Re-enter at return portal if zone was already explored, otherwise at zone spawn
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
    game.player.inventory[ItemType::Fuel] = 1; // Starter fuel for first brazier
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
    game.sparks.clear();
    EnterZone(game, 0);
    const ZoneTheme &theme = GetActiveZone(game).world.theme;
    game.lighting = ComputeAtmosphereLighting(game.clock, game.weather, theme.skyColor, theme.isOutdoor);
}

void RespawnInCurrentZone(Game &game)
{
    ZoneState &zone = GetActiveZone(game);

    // Respawn at current zone entrance while keeping inventory and equipment
    game.player.position = zone.spawnPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    game.player.health = game.player.maxHealth;
    game.player.isGrounded = false;
    game.player.isSprinting = false;
    game.player.isBlocking = false;
    game.player.parryTimer = 0.0f;
    game.player.bobTimer = 0.0f;
    game.player.bobOffset = 0.0f;
    game.player.damageFlashTimer = 0.0f;
    game.player.blockFlashTimer = 0.0f;
    game.player.parryFlashTimer = 0.0f;

    ResetWeapon(game.weapon);
    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.riposteWindowTimer = 0.0f;
    game.footstepTimer = 0.0f;
    game.sparks.clear();
    game.interactHint = InteractHint::None;
}

void HandleMeleeAttack(Game &game)
{
    World &world = GetActiveZone(game).world;
    Vector3 rayDir = Vector3Normalize(Vector3Subtract(game.camera.playerCamera.target, game.camera.playerCamera.position));
    Ray attackRay = {game.camera.playerCamera.position, rayDir};
    const float meleeRange = GetWeaponRange(game.weapon);

    // Clamp melee reach against closest wall so swings cannot hit through walls
    RayCollision wallHit = RaycastWorld(attackRay, meleeRange, world.obstacles);
    float maxHitDist = wallHit.hit ? wallHit.distance : meleeRange;

    Enemy *closestEnemy = nullptr;
    RayCollision closestEnemyHit{};

    for (auto &enemy : world.enemies)
    {
        if (enemy.state == EnemyState::Dead)
            continue;

        AABB box = GetEnemyAABB(enemy);
        RayCollision hit = GetRayCollisionBox(attackRay, {box.min, box.max});
        if (hit.hit && hit.distance >= 0.0f && hit.distance <= maxHitDist &&
            (!closestEnemy || hit.distance < closestEnemyHit.distance))
        {
            closestEnemy = &enemy;
            closestEnemyHit = hit;
        }
    }

    float damage = GetWeaponDamage(game.weapon);
    if (closestEnemy && game.lighting.isNight && IsPointInBrazierLight(world, closestEnemy->position))
        damage *= 1.25f; // Night enemies take bonus damage inside lit brazier light

    float knockbackForce = GetWeaponKnockback(game.weapon);
    if (closestEnemy && DamageEnemy(*closestEnemy, damage, game.weapon.attackId,
                                    game.player.position, knockbackForce))
    {
        game.lastHitPoint = closestEnemyHit.point;
        game.hitIndicatorTimer = 0.4f;
        game.hitStopTimer = (game.weapon.currentAttack == SwordAttackType::Thrust) ? 0.06f : 0.035f;
        PlaySfx3D(game.audio, SfxId::HitFlesh, closestEnemyHit.point, game.camera.playerCamera, 0.85f);

        if (closestEnemy->state == EnemyState::Dead)
            DropEnemyLoot(world.pickups, *closestEnemy);
    }
    else if (wallHit.hit)
    {
        game.lastHitPoint = wallHit.point;
        game.hitIndicatorTimer = 0.4f;
        PlaySfx3D(game.audio, SfxId::HitWall, wallHit.point, game.camera.playerCamera, 0.65f);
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

    // Immediate Riposte thrust on LMB right after a successful Parry (even while holding RMB)
    bool triggeredRiposte = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && game.riposteWindowTimer > 0.0f)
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

    // Block / Parry guard handling (RMB hold; initial press opens perfect parry window)
    if (!triggeredRiposte)
    {
        bool wantBlock = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        bool wasBlocking = game.player.isBlocking;
        SetWeaponBlocking(game.weapon, wantBlock);
        game.player.isBlocking = (game.weapon.state == WeaponState::Blocking);
        if (!wasBlocking && game.player.isBlocking)
            game.player.parryTimer = PARRY_WINDOW_SEC;
        else if (!game.player.isBlocking)
            game.player.parryTimer = 0.0f;
    }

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
    bool sprintHeld = IsKeyDown(KEY_LEFT_SHIFT);
    UpdatePlayer(game.player, moveDir, jumpPressed, sprintHeld, dt, world.obstacles);

    if (!triggeredRiposte && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !game.player.isBlocking)
    {
        if (StartWeaponSwing(game.weapon))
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

    // Update braziers across all initialized zones so outdoor rain extinguishes open fires consistently
    for (auto &z : game.zones)
    {
        if (z.initialized)
            UpdateBraziers(z.world, game.weather.intensity, dt);
    }

    if (UpdateWeapon(game.weapon, isMoving, game.player.isSprinting, dt))
        HandleMeleeAttack(game);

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

    if (IsKeyPressed(KEY_E))
    {
        bool rainingOutdoors = world.theme.isOutdoor && (game.weather.type == WeatherType::Rain || game.weather.intensity > 0.35f);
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
    UpdateLightingUniforms(game.lightingSys, game.clock, game.weather, game.lighting,
                           game.camera.playerCamera, activeWorld, game.elapsedTime);

    static std::vector<FireLight> activeFireLights;
    activeFireLights.clear();
    for (const auto &brazier : activeWorld.braziers)
    {
        if (brazier.isLit)
            activeFireLights.push_back({brazier.position, brazier.lightRadius * 1.45f});
    }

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
