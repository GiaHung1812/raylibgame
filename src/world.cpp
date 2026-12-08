#include "world.h"
#include "lighting.h"
#include "player.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>

constexpr float BLOCK_SIZE = 2.0f;
constexpr float WALL_HEIGHT = 4.5f;

namespace
{
enum class MapTileKind
{
    Empty,
    Wall,
    PlayerSpawn,
    Skeleton,
    Goblin,
    ShadowWraith,
    Boss,
    CursedGuard,
    LockedDoor,
    Brazier,
    KeyPickup,
    PotionPickup,
    FuelPickup,
    Portal,
    ReturnPortal
};

MapTileKind ClassifyMapPixel(Color c)
{
    if (c.a == 0)
        return MapTileKind::Empty;
    if (c.r < 30 && c.g < 30 && c.b < 30)
        return MapTileKind::Wall;
    if (c.g > 200 && c.r < 50 && c.b < 50)
        return MapTileKind::PlayerSpawn;
    if (c.r > 210 && c.g < 50 && c.b >= 75 && c.b <= 150)
        return MapTileKind::Boss;
    if (c.r > 200 && c.g < 50 && c.b < 50)
        return MapTileKind::Skeleton;
    if (c.b > 200 && c.r < 50 && c.g < 50)
        return MapTileKind::Goblin;
    if (c.r >= 110 && c.r <= 185 && c.g < 45 && c.b > 210)
        return MapTileKind::ShadowWraith;
    if (c.r >= 50 && c.r <= 100 && c.g >= 115 && c.g <= 175 && c.b > 220)
        return MapTileKind::CursedGuard;
    if (c.r >= 90 && c.r <= 165 && c.g >= 50 && c.g <= 120 && c.b > 210)
        return MapTileKind::ReturnPortal;
    if (c.r > 200 && c.g >= 50 && c.g <= 90 && c.b < 50)
        return MapTileKind::Brazier;
    if (c.r > 200 && c.g > 90 && c.g < 185 && c.b < 60)
        return MapTileKind::LockedDoor;
    if (c.r > 200 && c.g > 200 && c.b < 60)
        return MapTileKind::KeyPickup;
    if (c.r > 200 && c.g < 80 && c.b > 200)
        return MapTileKind::PotionPickup;
    if (c.r < 60 && c.g > 140 && c.g < 210 && c.b > 100 && c.b < 180)
        return MapTileKind::FuelPickup;
    if (c.r < 60 && c.g > 200 && c.b > 200)
        return MapTileKind::Portal;
    return MapTileKind::Empty;
}

AABB CreateWorldAABB(const Vector3 &position, const Vector3 &size)
{
    AABB box;
    box.min = {
        position.x - size.x * 0.5f,
        position.y,
        position.z - size.z * 0.5f};
    box.max = {
        position.x + size.x * 0.5f,
        position.y + size.y,
        position.z + size.z * 0.5f};
    return box;
}

void DrawBoxAABB(const AABB &box, Color fillColor, Color wireColor)
{
    Vector3 size = {
        box.max.x - box.min.x,
        box.max.y - box.min.y,
        box.max.z - box.min.z};
    Vector3 position = {
        (box.min.x + box.max.x) * 0.5f,
        (box.min.y + box.max.y) * 0.5f,
        (box.min.z + box.max.z) * 0.5f};
    DrawCube(position, size.x, size.y, size.z, fillColor);
    DrawCubeWires(position, size.x, size.y, size.z, wireColor);
}

void RefreshWorldObstacles(World &world)
{
    world.obstacles = world.wallObstacles;
    for (const auto &door : world.doors)
    {
        if (!door.isOpen)
            world.obstacles.push_back(door.box);
    }
}

int FindNearestClosedDoorIndex(const World &world, Vector3 pos, float maxDist)
{
    int nearestIdx = -1;
    float bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < world.doors.size(); ++i)
    {
        const Door &door = world.doors[i];
        if (door.isOpen)
            continue;
        float dx = door.position.x - pos.x;
        float dz = door.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearestIdx = static_cast<int>(i);
        }
    }

    return nearestIdx;
}

int FindNearestUnlitBrazierIndex(const World &world, Vector3 pos, float maxDist)
{
    int nearestIdx = -1;
    float bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < world.braziers.size(); ++i)
    {
        const Brazier &brazier = world.braziers[i];
        if (brazier.isLit)
            continue;
        float dx = brazier.position.x - pos.x;
        float dz = brazier.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearestIdx = static_cast<int>(i);
        }
    }

    return nearestIdx;
}

void ClearWorldData(World &world)
{
    world.wallObstacles.clear();
    world.obstacles.clear();
    world.doors.clear();
    world.braziers.clear();
    world.enemies.clear();
    world.pickups.clear();
    world.portals.clear();
    world.wallGrid.clear();
    world.explored.clear();
}

void DrawBrazierPedestal(const Brazier &brazier, const AtmosphereLighting &lighting, bool useShader)
{
    const Vector3 p = brazier.position;
    Color stoneBase = {104, 100, 108, 255};
    Color ironBase = {52, 50, 56, 255};
    Color coalBase = brazier.isLit ? Color{220, 75, 18, 255} : Color{40, 34, 32, 255};

    Color stoneColor = useShader ? stoneBase : ApplyAmbientLighting(stoneBase, lighting, brazier.isLit ? 0.95f : 0.0f);
    Color ironColor = useShader ? ironBase : ApplyAmbientLighting(ironBase, lighting, brazier.isLit ? 0.65f : 0.0f);
    Color coalColor = (useShader || brazier.isLit) ? coalBase : ApplyAmbientLighting(coalBase, lighting, 0.0f);

    // Pedestal base, shaft, and iron fire bowl
    DrawCube({p.x, 0.14f, p.z}, 0.86f, 0.28f, 0.86f, stoneColor);
    DrawCube({p.x, 0.56f, p.z}, 0.42f, 0.58f, 0.42f, stoneColor);
    DrawCube({p.x, 0.96f, p.z}, 0.78f, 0.24f, 0.78f, ironColor);
    DrawCube({p.x, 1.07f, p.z}, 0.56f, 0.08f, 0.56f, coalColor);

    if (!useShader)
    {
        DrawCubeWires({p.x, 0.14f, p.z}, 0.86f, 0.28f, 0.86f, DARKGRAY);
        DrawCubeWires({p.x, 0.96f, p.z}, 0.78f, 0.24f, 0.78f, BLACK);
    }
}

void DrawBrazierFlame(const Brazier &brazier, const AtmosphereLighting &lighting, float timeSec, bool useShader)
{
    if (!brazier.isLit)
        return;

    const Vector3 p = brazier.position;
    float flick = 0.85f + 0.15f * sinf(timeSec * 11.5f + brazier.flickerPhase) *
                              cosf(timeSec * 6.3f + brazier.flickerPhase * 0.5f);
    float swayX = sinf(timeSec * 8.0f + brazier.flickerPhase) * 0.03f;
    float swayZ = cosf(timeSec * 7.2f + brazier.flickerPhase) * 0.03f;

    // Fallback floor halo only when GLSL point-light shader is inactive
    if (!useShader)
    {
        float poolAlpha = lighting.isNight ? 0.24f : 0.14f;
        DrawCylinder({p.x, 0.01f, p.z}, brazier.lightRadius * 0.88f, brazier.lightRadius, 0.02f, 20,
                     Fade({255, 150, 45, 255}, poolAlpha * flick));
        DrawCylinder({p.x, 0.015f, p.z}, brazier.lightRadius * 0.35f, brazier.lightRadius * 0.45f, 0.02f, 16,
                     Fade({255, 205, 95, 255}, poolAlpha * 1.15f * flick));
    }

    // Bright unlit glowing coals + flickering multi-layer 3D flame + rising ember sparks
    float strength = Clamp(brazier.flameStrength, 0.15f, 1.0f);
    DrawCube({p.x, 1.09f, p.z}, 0.50f, 0.06f, 0.50f, Fade(Color{255, 95, 24, 255}, strength));

    float outerH = 0.64f * flick * strength;
    float innerH = 0.40f * flick * strength;
    float outerW = 0.36f * (0.55f + 0.45f * strength);
    float innerW = 0.20f * (0.55f + 0.45f * strength);
    DrawCube({p.x + swayX, 1.11f + outerH * 0.5f, p.z + swayZ}, outerW, outerH, outerW, Fade(ORANGE, 0.86f * strength));
    DrawCube({p.x - swayX * 0.5f, 1.13f + innerH * 0.5f, p.z - swayZ * 0.5f}, innerW, innerH, innerW, Fade(YELLOW, 0.95f * strength));

    for (int i = 0; i < 4; ++i)
    {
        float cycle = fmodf(timeSec * 0.85f + brazier.flickerPhase + static_cast<float>(i) * 0.25f, 1.0f);
        float angle = brazier.flickerPhase + static_cast<float>(i) * 1.7f + cycle * 3.0f;
        float radius = 0.14f + cycle * 0.22f;
        Vector3 emberPos = {p.x + cosf(angle) * radius, 1.35f + cycle * 1.25f, p.z + sinf(angle) * radius};
        DrawCube(emberPos, 0.045f, 0.045f, 0.045f, Fade(GOLD, 1.0f - cycle));
    }
}
} // namespace

void InitWorld(World &world)
{
    ClearWorldData(world);
    world.wallObstacles.push_back(CreateWorldAABB({0.0f, 0.0f, -3.0f}, {2.0f, 1.0f, 1.5f}));
    world.wallObstacles.push_back(CreateWorldAABB({0.0f, 0.0f, -5.0f}, {2.0f, 2.0f, 2.0f}));
    world.wallObstacles.push_back(CreateWorldAABB({4.0f, 0.0f, -8.0f}, {2.0f, 3.0f, 2.0f}));
    world.wallObstacles.push_back(CreateWorldAABB({-4.0f, 0.0f, -8.0f}, {2.0f, 2.0f, 2.0f}));
    world.wallObstacles.push_back(CreateWorldAABB({0.0f, 0.0f, 5.0f}, {2.0f, 2.0f, 2.0f}));

    RefreshWorldObstacles(world);
    InitNavGrid(world.navGrid, 0, 0, BLOCK_SIZE);
}

bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos)
{
    Image mapImage = LoadImage(imagePath);
    if (mapImage.data == nullptr)
        return false;

    ClearWorldData(world);

    float halfWidth = static_cast<float>(mapImage.width) * 0.5f;
    float halfHeight = static_cast<float>(mapImage.height) * 0.5f;
    playerSpawnPos = {0.0f, 0.0f, 0.0f};

    InitNavGrid(world.navGrid, mapImage.width, mapImage.height, BLOCK_SIZE);
    size_t cellCount = static_cast<size_t>(mapImage.width) * static_cast<size_t>(mapImage.height);
    world.wallGrid.assign(cellCount, 0);
    world.explored.assign(cellCount, 0);
    for (int y = 0; y < mapImage.height; y++)
    {
        for (int x = 0; x < mapImage.width; x++)
        {
            Color pixelColor = GetImageColor(mapImage, x, y);
            float worldX = (x - halfWidth) * BLOCK_SIZE;
            float worldZ = (y - halfHeight) * BLOCK_SIZE;
            Vector3 tilePos = {worldX, 0.0f, worldZ};

            switch (ClassifyMapPixel(pixelColor))
            {
            case MapTileKind::Wall:
                world.wallObstacles.push_back(CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE}));
                SetTileWalkable(world.navGrid, x, y, false);
                world.wallGrid[static_cast<size_t>(y * mapImage.width + x)] = 1;
                break;

            case MapTileKind::PlayerSpawn:
                playerSpawnPos = tilePos;
                break;

            case MapTileKind::Skeleton:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::Skeleton);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::Goblin:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::Goblin);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::ShadowWraith:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::ShadowWraith);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::Boss:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::Boss);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::CursedGuard:
            {
                Enemy enemy;
                InitEnemy(enemy, tilePos, EnemyType::CursedGuard);
                world.enemies.push_back(enemy);
                break;
            }

            case MapTileKind::LockedDoor:
            {
                Door door;
                door.position = tilePos;
                door.box = CreateWorldAABB(tilePos, {BLOCK_SIZE, WALL_HEIGHT, BLOCK_SIZE});
                door.gridX = x;
                door.gridY = y;
                world.doors.push_back(door);
                SetTileWalkable(world.navGrid, x, y, false);
                break;
            }

            case MapTileKind::Brazier:
            {
                Brazier brazier;
                brazier.position = tilePos;
                brazier.isLit = false;
                brazier.flickerPhase = static_cast<float>(x * 7 + y * 13) * 0.37f;
                world.braziers.push_back(brazier);
                break;
            }

            case MapTileKind::KeyPickup:
                SpawnPickup(world.pickups, ItemType::Key, tilePos, 1);
                break;

            case MapTileKind::PotionPickup:
                SpawnPickup(world.pickups, ItemType::HealthPotion, tilePos, 1);
                break;

            case MapTileKind::FuelPickup:
                SpawnPickup(world.pickups, ItemType::Fuel, tilePos, 1);
                break;

            case MapTileKind::Empty:
                break;

            case MapTileKind::Portal:
            {
                Portal portal;
                portal.position = tilePos;
                portal.isReturn = false;
                world.portals.push_back(portal);
                break;
            }

            case MapTileKind::ReturnPortal:
            {
                Portal portal;
                portal.position = tilePos;
                portal.isReturn = true;
                world.portals.push_back(portal);
                break;
            }
            }
        }
    }

    RefreshWorldObstacles(world);
    UnloadImage(mapImage);
    return true;
}

const Door *FindNearestClosedDoor(const World &world, Vector3 pos, float maxDist)
{
    int idx = FindNearestClosedDoorIndex(world, pos, maxDist);
    return (idx >= 0) ? &world.doors[static_cast<size_t>(idx)] : nullptr;
}

bool TryOpenNearestDoor(World &world, Player &player, float maxDist)
{
    if (GetItemCount(player, ItemType::Key) <= 0)
        return false;

    int idx = FindNearestClosedDoorIndex(world, player.position, maxDist);
    if (idx < 0)
        return false;

    Door &door = world.doors[static_cast<size_t>(idx)];
    player.inventory[ItemType::Key] -= 1;
    door.isOpen = true;
    SetTileWalkable(world.navGrid, door.gridX, door.gridY, true);
    RefreshWorldObstacles(world);
    return true;
}

void SyncWorldDoorsToGrid(World &world)
{
    for (const auto &door : world.doors)
        SetTileWalkable(world.navGrid, door.gridX, door.gridY, door.isOpen);
    RefreshWorldObstacles(world);
}

const Brazier *FindNearestUnlitBrazier(const World &world, Vector3 pos, float maxDist)
{
    int idx = FindNearestUnlitBrazierIndex(world, pos, maxDist);
    return (idx >= 0) ? &world.braziers[static_cast<size_t>(idx)] : nullptr;
}

bool TryLightNearestBrazier(World &world, Player &player, bool isRainingOutdoors, float maxDist)
{
    if (isRainingOutdoors)
        return false;

    if (GetItemCount(player, ItemType::Fuel) <= 0)
        return false;

    int idx = FindNearestUnlitBrazierIndex(world, player.position, maxDist);
    if (idx < 0)
        return false;

    player.inventory[ItemType::Fuel] -= 1;
    Brazier &brazier = world.braziers[static_cast<size_t>(idx)];
    brazier.isLit = true;
    brazier.flameStrength = 1.0f;
    return true;
}

bool UpdateBraziers(World &world, float rainIntensity, float dt)
{
    bool anyExtinguished = false;
    bool wetOutdoors = world.theme.isOutdoor && (rainIntensity > 0.35f);

    for (auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;

        if (wetOutdoors)
        {
            // Heavy outdoor rain dampens and extinguishes open braziers over ~10 seconds
            brazier.flameStrength -= dt * 0.10f * rainIntensity;
            if (brazier.flameStrength <= 0.0f)
            {
                brazier.flameStrength = 0.0f;
                brazier.isLit = false;
                anyExtinguished = true;
            }
        }
        else if (brazier.flameStrength < 1.0f)
        {
            brazier.flameStrength = fminf(1.0f, brazier.flameStrength + dt * 0.35f);
        }
    }

    return anyExtinguished;
}

float ComputeFirelightAt(const World &world, Vector3 pos, float timeSec)
{
    float total = 0.0f;
    for (const auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;
        float dx = brazier.position.x - pos.x;
        float dz = brazier.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        float rSq = brazier.lightRadius * brazier.lightRadius;
        if (distSq >= rSq)
            continue;

        float dist = sqrtf(distSq);
        float atten = 1.0f - (dist / brazier.lightRadius);
        float flick = 0.90f + 0.10f * sinf(timeSec * 10.0f + brazier.flickerPhase);
        total += atten * atten * flick;
    }
    return Clamp(total, 0.0f, 1.2f);
}

bool IsPointInBrazierLight(const World &world, Vector3 pos)
{
    for (const auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;
        float dx = brazier.position.x - pos.x;
        float dz = brazier.position.z - pos.z;
        if (dx * dx + dz * dz <= brazier.lightRadius * brazier.lightRadius)
            return true;
    }
    return false;
}

int CountLitBraziers(const World &world)
{
    int count = 0;
    for (const auto &brazier : world.braziers)
    {
        if (brazier.isLit)
            count++;
    }
    return count;
}

void RevealMinimapAround(World &world, Vector3 pos, float radius)
{
    const NavGrid &grid = world.navGrid;
    if (grid.width <= 0 || grid.height <= 0 || world.explored.size() != static_cast<size_t>(grid.width * grid.height))
        return;

    int cx = 0;
    int cy = 0;
    WorldToGrid(grid, pos, cx, cy);
    int tileRad = static_cast<int>(ceilf(radius / grid.blockSize));
    float radSq = radius * radius;

    int minY = std::max(0, cy - tileRad);
    int maxY = std::min(grid.height - 1, cy + tileRad);
    int minX = std::max(0, cx - tileRad);
    int maxX = std::min(grid.width - 1, cx + tileRad);

    for (int y = minY; y <= maxY; ++y)
    {
        for (int x = minX; x <= maxX; ++x)
        {
            Vector3 cellPos = GridToWorld(grid, x, y);
            float dx = cellPos.x - pos.x;
            float dz = cellPos.z - pos.z;
            if (dx * dx + dz * dz <= radSq)
                world.explored[static_cast<size_t>(y * grid.width + x)] = 1;
        }
    }
}

bool IsTileExplored(const World &world, int gx, int gy)
{
    const NavGrid &grid = world.navGrid;
    if (gx < 0 || gx >= grid.width || gy < 0 || gy >= grid.height)
        return false;
    size_t idx = static_cast<size_t>(gy * grid.width + gx);
    return idx < world.explored.size() && world.explored[idx] != 0;
}

const Portal *FindNearestPortal(const World &world, Vector3 pos, float maxDist)
{
    const Portal *nearest = nullptr;
    float bestDistSq = maxDist * maxDist;

    for (const auto &portal : world.portals)
    {
        float dx = portal.position.x - pos.x;
        float dz = portal.position.z - pos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            nearest = &portal;
        }
    }

    return nearest;
}

void DrawWorldLit(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader)
{
    Color floorColor = useShader ? world.theme.floorColor : ApplyAmbientLighting(world.theme.floorColor, lighting, 0.0f);
    DrawPlane({0.0f, -0.01f, 0.0f}, {200.0f, 200.0f}, floorColor);

    for (const auto &wall : world.wallObstacles)
    {
        Vector3 size = {
            wall.max.x - wall.min.x,
            wall.max.y - wall.min.y,
            wall.max.z - wall.min.z};
        Vector3 center = {
            (wall.min.x + wall.max.x) * 0.5f,
            (wall.min.y + wall.max.y) * 0.5f,
            (wall.min.z + wall.max.z) * 0.5f};

        if (useShader)
        {
            DrawCube(center, size.x, size.y, size.z, world.theme.wallColor);
        }
        else
        {
            float fire = ComputeFirelightAt(world, center, timeSec);
            Color wallCol = ApplyAmbientLighting(world.theme.wallColor, lighting, fire);
            Color wireCol = ApplyAmbientLighting(world.theme.wallWireColor, lighting, fire * 0.5f);
            DrawBoxAABB(wall, wallCol, wireCol);
        }
    }

    for (const auto &door : world.doors)
    {
        if (!door.isOpen)
        {
            if (useShader)
            {
                Vector3 size = {
                    door.box.max.x - door.box.min.x,
                    door.box.max.y - door.box.min.y,
                    door.box.max.z - door.box.min.z};
                Vector3 center = {
                    (door.box.min.x + door.box.max.x) * 0.5f,
                    (door.box.min.y + door.box.max.y) * 0.5f,
                    (door.box.min.z + door.box.max.z) * 0.5f};
                DrawCube(center, size.x, size.y, size.z, DARKBROWN);
                DrawCubeWires(center, size.x, size.y, size.z, GOLD);
            }
            else
            {
                float fire = ComputeFirelightAt(world, door.position, timeSec);
                DrawBoxAABB(door.box, ApplyAmbientLighting(DARKBROWN, lighting, fire),
                            ApplyAmbientLighting(GOLD, lighting, fire));
            }
        }
    }

    for (const auto &brazier : world.braziers)
        DrawBrazierPedestal(brazier, lighting, useShader);
}

void DrawWorldGroundDecals(const World &world, float timeSec)
{
    // Subtle dark base shadow beneath each Brazier pedestal (flush to -0.01f floor plane)
    for (const auto &brazier : world.braziers)
    {
        DrawCylinder({brazier.position.x, -0.006f, brazier.position.z}, 0.68f, 0.72f, 0.002f, 14,
                     Fade(BLACK, 0.30f));
    }

    // Soft shadow dot beneath floating pickups so they anchor visually to the floor
    for (const auto &pickup : world.pickups)
    {
        if (pickup.collected)
            continue;
        DrawCylinder({pickup.position.x, -0.006f, pickup.position.z}, 0.22f, 0.24f, 0.002f, 10,
                     Fade(BLACK, 0.32f));
    }

    // Portal base shadow + pulsing arcane rune pool on the floor
    for (const auto &portal : world.portals)
    {
        float pulse = 0.85f + 0.15f * sinf(timeSec * 3.6f);
        Color glowCol = portal.isReturn ? Color{155, 85, 255, 255} : Color{55, 210, 255, 255};
        DrawCylinder({portal.position.x, -0.006f, portal.position.z}, 1.25f, 1.32f, 0.002f, 20,
                     Fade(BLACK, 0.38f));
        DrawCylinder({portal.position.x, -0.004f, portal.position.z}, 1.05f * pulse, 1.12f * pulse, 0.002f, 20,
                     Fade(glowCol, 0.24f * pulse));
        DrawCylinder({portal.position.x, -0.002f, portal.position.z}, 0.56f * pulse, 0.62f * pulse, 0.002f, 16,
                     Fade(WHITE, 0.20f * pulse));
    }
}

void DrawWorldFlames(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader)
{
    for (const auto &brazier : world.braziers)
        DrawBrazierFlame(brazier, lighting, timeSec, useShader);
}

void DrawSinglePortalBillboard(const Portal &portal, const Camera3D &camera, float timeSec,
                               const LightingSystem &lightingSys, const Texture2D *portalSheet)
{
    const bool hasPortalSprite = (portalSheet != nullptr && portalSheet->id != 0);
    const bool hasPortalShader = (lightingSys.portalReady && lightingSys.whiteTex.id != 0);

    Vector3 toCam = {camera.position.x - portal.position.x, 0.0f, camera.position.z - portal.position.z};
    if (Vector3LengthSqr(toCam) > 0.0001f)
        toCam = Vector3Normalize(toCam);
    else
        toCam = {0.0f, 0.0f, 1.0f};

    // 1. Pixel-art carved stone archway (alpha-cutout shader removes transparent box artifacts)
    if (hasPortalSprite)
    {
        const int runeFrame = static_cast<int>(timeSec * 4.0f) % 4;
        Rectangle src = {static_cast<float>(runeFrame) * 200.0f,
                         portal.isReturn ? 200.0f : 0.0f,
                         200.0f, 200.0f};
        // Anchor stone arch base solidly onto the -0.01f floor plane (accounting for 3px bottom pad)
        Vector3 archPos = {portal.position.x, 1.33f, portal.position.z};

        if (lightingSys.cutoutReady)
            BeginShaderMode(lightingSys.cutoutShader);
        DrawBillboardRec(camera, *portalSheet, src, archPos, {2.80f, 2.80f}, WHITE);
        if (lightingSys.cutoutReady)
            EndShaderMode();
    }

    // 2. Smooth 60fps swirling arcane vortex rendered cleanly inside the stone arch
    if (hasPortalShader)
    {
        SetPortalShaderUniforms(lightingSys, timeSec, portal.isReturn);
        Vector2 vortexSize = hasPortalSprite ? Vector2{1.34f, 1.94f} : Vector2{1.90f, 2.45f};
        float vortexY = hasPortalSprite ? 1.18f : 1.30f;
        Vector3 vortexPos = {
            portal.position.x + toCam.x * 0.04f,
            vortexY,
            portal.position.z + toCam.z * 0.04f};
        Rectangle fullRect = {0.0f, 0.0f,
                              static_cast<float>(lightingSys.whiteTex.width),
                              static_cast<float>(lightingSys.whiteTex.height)};

        BeginShaderMode(lightingSys.portalShader);
        DrawBillboardRec(camera, lightingSys.whiteTex, fullRect, vortexPos, vortexSize, WHITE);
        EndShaderMode();
    }
    else if (!hasPortalSprite)
    {
        Vector3 pos = {portal.position.x, 1.1f, portal.position.z};
        float pulse = 0.58f + 0.14f * sinf(timeSec * 3.5f);
        Color col = portal.isReturn ? Color{155, 95, 255, 255} : SKYBLUE;
        DrawCube(pos, 0.9f, 2.2f, 0.9f, Fade(col, pulse));
        DrawCubeWires(pos, 0.9f, 2.2f, 0.9f, WHITE);
    }
}

void DrawWorldEmissive(const World &world, const AtmosphereLighting &lighting, const Camera3D &camera,
                       float timeSec, bool useShader, const Texture2D *portalSheet)
{
    DrawWorldFlames(world, lighting, timeSec, useShader);

    LightingSystem fallbackSys{};
    for (const auto &portal : world.portals)
        DrawSinglePortalBillboard(portal, camera, timeSec, fallbackSys, portalSheet);
}
