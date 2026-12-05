#include <raylib.h>
#include <raymath.h>
#include "player.h"
#include "camera.h"
#include "collisions.h"
#include "world.h"
#include "weapon.h"
#include "item.h"

enum class GameState
{
    Title,
    Playing,
    DeadScene,
};

struct ZoneConfig
{
    const char *mapPath;
    ZoneTheme theme;
    int nextZone;
};

struct ZoneState
{
    World world;
    Vector3 spawnPos = {0.0f, 0.0f, 0.0f};
    bool initialized = false;
    bool cleared = false;
};

static const ZoneConfig ZONES[2] = {
    {"assets/dungeon_map.png",
     {"Ashen Dungeon", {20, 24, 34, 255}, {45, 48, 56, 255}, {90, 95, 105, 255}, {55, 60, 70, 255}},
     1},
    {"assets/woods_map.png",
     {"Whispering Woods", {95, 130, 118, 255}, {58, 92, 52, 255}, {88, 62, 42, 255}, {52, 36, 24, 255}},
     0}};

static void EnterZone(int zoneIndex, std::vector<ZoneState> &zones, Player &player,
                      GameCamera &camera, int &currentZone)
{
    const ZoneConfig &cfg = ZONES[zoneIndex];
    ZoneState &zone = zones[zoneIndex];
    const bool revisiting = zone.initialized;
    currentZone = zoneIndex;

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
            DefaultSpawn defaults[2] = {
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

    player.position = targetPos;
    player.velocity = {0.0f, 0.0f, 0.0f};
    InitGameCamera(camera, GetPlayerEyePosition(player));
}

static void ResetLevel(std::vector<ZoneState> &zones, Player &player, GameCamera &camera,
                       Weapon &weapon, int &currentZone)
{
    zones.assign(2, ZoneState{});
    InitPlayer(player, {0.0f, 0.0f, 0.0f});
    ResetWeapon(weapon);
    EnterZone(0, zones, player, camera, currentZone);
}

static void RespawnInCurrentZone(Player &player, GameCamera &camera, Weapon &weapon,
                                 Vector3 zoneSpawnPos, float &hitIndicatorTimer, float &hitStopTimer)
{
    // Respawn at current zone entrance while keeping inventory and equipment
    player.position = zoneSpawnPos;
    player.velocity = {0.0f, 0.0f, 0.0f};
    player.health = 100.0f;
    player.isGrounded = false;
    player.bobTimer = 0.0f;
    player.bobOffset = 0.0f;

    ResetWeapon(weapon);
    InitGameCamera(camera, GetPlayerEyePosition(player));
    hitIndicatorTimer = 0.0f;
    hitStopTimer = 0.0f;
}

static void DropEnemyLoot(std::vector<Pickup> &pickups, const Enemy &enemy)
{
    Vector3 dropPos = {enemy.position.x, 0.0f, enemy.position.z};
    Vector3 goldPos = {enemy.position.x + 0.3f, 0.0f, enemy.position.z};

    switch (enemy.type)
    {
    case EnemyType::Skeleton:
        SpawnPickup(pickups, ItemType::Key, dropPos, 1);
        SpawnPickup(pickups, ItemType::Gold, goldPos, 10);
        break;
    case EnemyType::Goblin:
        SpawnPickup(pickups, ItemType::HealthPotion, dropPos, 1);
        SpawnPickup(pickups, ItemType::Gold, goldPos, 5);
        break;
    }
}

static void HandleMeleeAttack(World &world, const Player &player, const GameCamera &camera, const Weapon &weapon,
                              Vector3 &lastHitPoint, float &hitIndicatorTimer, float &hitStopTimer)
{
    Vector3 rayDir = Vector3Normalize(Vector3Subtract(camera.playerCamera.target, camera.playerCamera.position));
    Ray attackRay = {camera.playerCamera.position, rayDir};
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

    float knockbackForce = (weapon.currentAttack == SwordAttackType::HeavySlash) ? 10.0f : 6.0f;
    if (closestEnemy && DamageEnemy(*closestEnemy, GetWeaponDamage(weapon), weapon.attackId, player.position, knockbackForce))
    {
        lastHitPoint = closestEnemyHit.point;
        hitIndicatorTimer = 0.4f;
        hitStopTimer = (weapon.currentAttack == SwordAttackType::HeavySlash) ? 0.055f : 0.035f;

        if (closestEnemy->state == EnemyState::Dead)
            DropEnemyLoot(world.pickups, *closestEnemy);
    }
    else if (wallHit.hit)
    {
        lastHitPoint = wallHit.point;
        hitIndicatorTimer = 0.4f;
    }
}

static void UpdatePlaying(std::vector<ZoneState> &zones, int &currentZone, Player &player, GameCamera &camera,
                          Weapon &weapon, Vector3 &lastHitPoint, float &hitIndicatorTimer,
                          float &hitStopTimer, float dt)
{
    World &world = zones[currentZone].world;
    UpdateGameCamera(camera, GetPlayerEyePosition(player));

    if (hitStopTimer > 0.0f)
    {
        hitStopTimer -= dt;
        return;
    }

    Vector3 moveDir = {0.0f, 0.0f, 0.0f};
    Vector3 forward = GetCameraForward(camera);
    Vector3 right = GetCameraRight(camera);

    if (IsKeyDown(KEY_W))
        moveDir = Vector3Add(moveDir, forward);
    if (IsKeyDown(KEY_S))
        moveDir = Vector3Subtract(moveDir, forward);
    if (IsKeyDown(KEY_D))
        moveDir = Vector3Add(moveDir, right);
    if (IsKeyDown(KEY_A))
        moveDir = Vector3Subtract(moveDir, right);

    bool jumpPressed = IsKeyPressed(KEY_SPACE);
    UpdatePlayer(player, moveDir, jumpPressed, dt, world.obstacles);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        StartWeaponSwing(weapon);

    bool isMoving = player.isGrounded && (player.velocity.x * player.velocity.x + player.velocity.z * player.velocity.z > 0.01f);
    if (UpdateWeapon(weapon, isMoving, dt))
        HandleMeleeAttack(world, player, camera, weapon, lastHitPoint, hitIndicatorTimer, hitStopTimer);

    UpdateEnemies(world.enemies, player.position, player.health, dt, world.obstacles, world.navGrid);
    if (world.enemies.empty())
        zones[currentZone].cleared = true;
    UpdatePickups(world.pickups, player, dt);

    if (IsKeyPressed(KEY_H) && GetItemCount(player, ItemType::HealthPotion) > 0 && player.health < 100.0f)
    {
        player.inventory[ItemType::HealthPotion] -= 1;
        player.health = fminf(100.0f, player.health + 35.0f);
    }

    if (IsKeyPressed(KEY_E))
    {
        if (!TryOpenNearestDoor(world, player))
        {
            if (const Portal *portal = FindNearestPortal(world, player.position))
                EnterZone(portal->targetZone, zones, player, camera, currentZone);
        }
    }
}

static void UpdateDeadScene(Player &player, GameCamera &camera, Weapon &weapon,
                            Vector3 zoneSpawnPos, float &deadTimer, float &hitIndicatorTimer,
                            float &hitStopTimer, GameState &currentState, float dt)
{
    const float deadDuration = 2.5f;
    deadTimer += dt;

    float t = Clamp(deadTimer / 0.8f, 0.0f, 1.0f);
    float fallEyeY = Lerp(player.eyeHeight, 0.35f, t);

    camera.pitch = Lerp(camera.pitch, 18.0f * DEG2RAD, Clamp(dt * 3.0f, 0.0f, 1.0f));
    Vector3 fallenPos = {player.position.x, player.position.y + fallEyeY, player.position.z};
    Vector3 forward = {
        sinf(camera.yaw) * cosf(camera.pitch),
        sinf(camera.pitch),
        -cosf(camera.yaw) * cosf(camera.pitch)};
    camera.playerCamera.position = fallenPos;
    camera.playerCamera.target = Vector3Add(fallenPos, forward);

    bool skipPressed = (deadTimer >= 1.0f) && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER));
    if (deadTimer >= deadDuration || skipPressed)
    {
        RespawnInCurrentZone(player, camera, weapon, zoneSpawnPos, hitIndicatorTimer, hitStopTimer);
        currentState = GameState::Playing;
    }
}

static void DrawCenteredText(const char *text, int y, int fontSize, Color color)
{
    int textWidth = MeasureText(text, fontSize);
    DrawText(text, (GetScreenWidth() - textWidth) / 2, y, fontSize, color);
}

static void DrawHUD(const Player &player, const std::vector<ZoneState> &zones, int currentZone, bool hitActive)
{
    const ZoneState &zone = zones[currentZone];
    const World &world = zone.world;
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    // Screen center crosshair
    int midX = screenW / 2;
    int midY = screenH / 2;
    Color crosshairColor = hitActive ? ORANGE : WHITE;
    DrawCircle(midX, midY, 2.5f, Fade(BLACK, 0.5f));
    DrawCircle(midX, midY, 1.5f, crosshairColor);

    // Health bar (bottom-left)
    const int barX = 20;
    const int barY = screenH - 46;
    const int barW = 220;
    const int barH = 24;
    float hpRatio = Clamp(player.health / 100.0f, 0.0f, 1.0f);

    DrawRectangle(barX, barY, barW, barH, Fade(BLACK, 0.65f));
    DrawRectangle(barX + 2, barY + 2, (int)((barW - 4) * hpRatio), barH - 4, RED);
    DrawRectangleLines(barX, barY, barW, barH, DARKGRAY);
    DrawText(TextFormat("HP: %.0f / 100", player.health), barX + 10, barY + 3, 18, WHITE);

    // Inventory counters above health bar
    DrawText(TextFormat("Potions [H]: %d  Keys: %d  Gold: %d",
                        GetItemCount(player, ItemType::HealthPotion),
                        GetItemCount(player, ItemType::Key),
                        GetItemCount(player, ItemType::Gold)),
             barX, barY - 24, 18, DARKGRAY);

    // Door / portal interaction prompt near center crosshair
    if (FindNearestClosedDoor(world, player.position) != nullptr)
    {
        if (GetItemCount(player, ItemType::Key) > 0)
            DrawCenteredText("[E] Open Locked Door (1 Key)", midY + 40, 20, YELLOW);
        else
            DrawCenteredText("Locked Door - Need a Key", midY + 40, 20, ORANGE);
    }
    else if (FindNearestPortal(world, player.position) != nullptr)
    {
        DrawCenteredText("[E] Enter Portal", midY + 40, 20, SKYBLUE);
    }

    int clearedCount = 0;
    for (const auto &z : zones)
    {
        if (z.cleared)
            clearedCount++;
    }

    // Current zone status and remaining enemies counter
    DrawRectangle(8, 32, 260, 72, Fade(BLACK, 0.55f));
    DrawText(zone.cleared ? TextFormat("%s [CLEARED]", world.theme.name) : world.theme.name,
             14, 36, 18, zone.cleared ? GREEN : GOLD);
    DrawText(TextFormat("Enemies: %d", (int)world.enemies.size()), 14, 58, 18, WHITE);
    DrawText(TextFormat("Zones Cleared: %d / %d", clearedCount, (int)zones.size()), 14, 80, 16, SKYBLUE);
}

static void DrawTitleOverlay()
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.72f));

    int centerY = screenH / 2;
    DrawCenteredText("ASHEN REALM", centerY - 80, 56, GOLD);
    DrawCenteredText("WASD: Move | Space: Jump | LMB: Slash | E: Interact | H: Heal", centerY + 10, 18, SKYBLUE);
    DrawCenteredText("PRESS ENTER OR CLICK TO START", centerY + 65, 24, WHITE);
}

static void DrawDeadSceneOverlay(float deadTimer)
{
    int screenW = GetScreenWidth();
    int screenH = GetScreenHeight();

    float fade = Clamp(deadTimer / 1.8f, 0.0f, 0.85f);
    DrawRectangle(0, 0, screenW, screenH, Fade(MAROON, fade * 0.55f));
    DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, fade));

    int centerY = screenH / 2;
    float textAlpha = Clamp(deadTimer / 0.7f, 0.0f, 1.0f);
    DrawCenteredText("YOU DIED", centerY - 35, 56, Fade(RED, textAlpha));
    if (deadTimer >= 1.0f)
        DrawCenteredText("Respawning at zone entrance... [Space]", centerY + 35, 20, Fade(LIGHTGRAY, textAlpha));
}

int main()
{
    // Window initialization
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "Ashen Realm");
    SetTargetFPS(100);

    std::vector<ZoneState> zones;
    Player player;
    GameCamera camera;
    Weapon weapon;
    InitWeapon(weapon);

    // Indexed by EnemyType enum order
    std::vector<EnemySprite> enemySprites = {
        LoadEnemySprite("assets/sprites/skeletonSheet.png", 200.0f),
        LoadEnemySprite("assets/sprites/goblinSheet.png", 409.6f, true)};

    GameState currentState = GameState::Title;
    int currentZone = 0;
    Vector3 lastHitPoint = {0.0f, 0.0f, 0.0f};
    float hitIndicatorTimer = 0.0f;
    float hitStopTimer = 0.0f;
    float deadTimer = 0.0f;
    ResetLevel(zones, player, camera, weapon, currentZone);

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        if (dt > 0.05f)
            dt = 0.05f;

        switch (currentState)
        {
        case GameState::Title:
            if (IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                DisableCursor();
                PollInputEvents();
                currentState = GameState::Playing;
            }
            break;

        case GameState::Playing:
            UpdatePlaying(zones, currentZone, player, camera, weapon,
                          lastHitPoint, hitIndicatorTimer, hitStopTimer, dt);
            if (player.health <= 0.0f)
            {
                deadTimer = 0.0f;
                currentState = GameState::DeadScene;
            }
            break;

        case GameState::DeadScene:
            UpdateDeadScene(player, camera, weapon, zones[currentZone].spawnPos, deadTimer,
                            hitIndicatorTimer, hitStopTimer, currentState, dt);
            break;
        }

        if (hitIndicatorTimer > 0.0f)
            hitIndicatorTimer -= dt;

        const World &activeWorld = zones[currentZone].world;

        // Render pass
        BeginDrawing();
        ClearBackground(activeWorld.theme.skyColor);

        BeginMode3D(camera.playerCamera);
        DrawWorld(activeWorld);
        DrawPickups(activeWorld.pickups);
        DrawEnemies(activeWorld.enemies, camera.playerCamera, enemySprites);
        if (hitIndicatorTimer > 0.0f)
            DrawSphere(lastHitPoint, 0.08f, ORANGE);
        DrawWeapon(weapon, camera.playerCamera);
        EndMode3D();

        DrawFPS(10, 10);
        switch (currentState)
        {
        case GameState::Title:
            DrawTitleOverlay();
            break;
        case GameState::Playing:
            DrawHUD(player, zones, currentZone, hitIndicatorTimer > 0.0f);
            break;
        case GameState::DeadScene:
            DrawDeadSceneOverlay(deadTimer);
            break;
        }

        EndDrawing();
    }

    for (auto &sprite : enemySprites)
        UnloadEnemySprite(sprite);
    UnloadWeapon(weapon);
    CloseWindow();
    return 0;
}
