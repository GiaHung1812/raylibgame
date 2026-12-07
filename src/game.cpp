#include "game.h"
#include <raymath.h>
#include <array>
#include "collisions.h"
#include "item.h"

namespace
{
constexpr std::array<ZoneConfig, 2> ZONES = {{
    {"assets/dungeon_map.png",
     {"Sunken Crypt", {20, 24, 34, 255}, {45, 48, 56, 255}, {90, 95, 105, 255}, {55, 60, 70, 255}},
     1},
    {"assets/woods_map.png",
     {"Mire Woods", {95, 130, 118, 255}, {58, 92, 52, 255}, {88, 62, 42, 255}, {52, 36, 24, 255}},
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
}

void ResetGame(Game &game)
{
    game.zones.assign(ZONES.size(), ZoneState{});
    InitPlayer(game.player, {0.0f, 0.0f, 0.0f});
    ResetWeapon(game.weapon);
    game.interactHint = InteractHint::None;
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.deadTimer = 0.0f;
    EnterZone(game, 0);
}

void RespawnInCurrentZone(Game &game)
{
    ZoneState &zone = GetActiveZone(game);

    // Respawn at current zone entrance while keeping inventory and equipment
    game.player.position = zone.spawnPos;
    game.player.velocity = {0.0f, 0.0f, 0.0f};
    game.player.health = game.player.maxHealth;
    game.player.isGrounded = false;
    game.player.bobTimer = 0.0f;
    game.player.bobOffset = 0.0f;
    game.player.damageFlashTimer = 0.0f;

    ResetWeapon(game.weapon);
    InitGameCamera(game.camera, GetPlayerEyePosition(game.player));
    game.hitIndicatorTimer = 0.0f;
    game.hitStopTimer = 0.0f;
    game.interactHint = InteractHint::None;
}

void HandleMeleeAttack(Game &game)
{
    World &world = GetActiveZone(game).world;
    Vector3 rayDir = Vector3Normalize(Vector3Subtract(game.camera.playerCamera.target, game.camera.playerCamera.position));
    Ray attackRay = {game.camera.playerCamera.position, rayDir};
    const float meleeRange = 2.5f;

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

    float knockbackForce = (game.weapon.currentAttack == SwordAttackType::HeavySlash) ? 10.0f : 6.0f;
    if (closestEnemy && DamageEnemy(*closestEnemy, GetWeaponDamage(game.weapon), game.weapon.attackId,
                                    game.player.position, knockbackForce))
    {
        game.lastHitPoint = closestEnemyHit.point;
        game.hitIndicatorTimer = 0.4f;
        game.hitStopTimer = (game.weapon.currentAttack == SwordAttackType::HeavySlash) ? 0.055f : 0.035f;

        if (closestEnemy->state == EnemyState::Dead)
            DropEnemyLoot(world.pickups, *closestEnemy);
    }
    else if (wallHit.hit)
    {
        game.lastHitPoint = wallHit.point;
        game.hitIndicatorTimer = 0.4f;
    }
}

void UpdateInteractHint(Game &game)
{
    const World &world = GetActiveZone(game).world;
    if (FindNearestClosedDoor(world, game.player.position) != nullptr)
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
    UpdateGameCamera(game.camera, GetPlayerEyePosition(game.player));

    if (game.hitStopTimer > 0.0f)
    {
        game.hitStopTimer -= dt;
        return;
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
    UpdatePlayer(game.player, moveDir, jumpPressed, dt, world.obstacles);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        StartWeaponSwing(game.weapon);

    bool isMoving = game.player.isGrounded &&
                    (game.player.velocity.x * game.player.velocity.x +
                         game.player.velocity.z * game.player.velocity.z >
                     0.01f);
    if (UpdateWeapon(game.weapon, isMoving, dt))
        HandleMeleeAttack(game);

    UpdateEnemies(world.enemies, game.player, dt, world.obstacles, world.navGrid);
    if (world.enemies.empty())
        zone.cleared = true;
    UpdatePickups(world.pickups, game.player, dt);

    if (IsKeyPressed(KEY_H) && GetItemCount(game.player, ItemType::HealthPotion) > 0)
    {
        if (HealPlayer(game.player, 35.0f))
            game.player.inventory[ItemType::HealthPotion] -= 1;
    }

    if (IsKeyPressed(KEY_E))
    {
        if (!TryOpenNearestDoor(world, game.player))
        {
            if (const Portal *portal = FindNearestPortal(world, game.player.position))
                EnterZone(game, portal->targetZone);
        }
    }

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
    InitWeapon(game.weapon);
    game.enemySprites = LoadAllEnemySprites();
    game.state = GameState::Title;
    ResetGame(game);
}

void UnloadGame(Game &game)
{
    UnloadAllEnemySprites(game.enemySprites);
    UnloadWeapon(game.weapon);
}

void UpdateGame(Game &game, float dt)
{
    switch (game.state)
    {
    case GameState::Title:
        if (IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            DisableCursor();
            PollInputEvents();
            game.state = GameState::Playing;
        }
        break;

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

    BeginMode3D(game.camera.playerCamera);
    DrawWorld(activeWorld);
    DrawPickups(activeWorld.pickups);
    DrawEnemies(activeWorld.enemies, game.camera.playerCamera, game.enemySprites);
    if (game.hitIndicatorTimer > 0.0f)
        DrawSphere(game.lastHitPoint, 0.08f, ORANGE);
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
