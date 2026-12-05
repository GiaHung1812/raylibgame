#include "world.h"
#include "player.h"

constexpr float BLOCK_SIZE = 2.0f;
constexpr float WALL_HEIGHT = 2.5f;

namespace
{
    enum class MapTileKind
    {
        Empty,
        Wall,
        PlayerSpawn,
        Skeleton,
        Goblin,
        LockedDoor,
        KeyPickup,
        PotionPickup,
        Portal
    };

    MapTileKind ClassifyMapPixel(Color c)
    {
        if (c.a == 0)
            return MapTileKind::Empty;
        if (c.r < 30 && c.g < 30 && c.b < 30)
            return MapTileKind::Wall;
        if (c.g > 200 && c.r < 50 && c.b < 50)
            return MapTileKind::PlayerSpawn;
        if (c.r > 200 && c.g < 50 && c.b < 50)
            return MapTileKind::Skeleton;
        if (c.b > 200 && c.r < 50 && c.g < 50)
            return MapTileKind::Goblin;
        if (c.r > 200 && c.g > 90 && c.g < 185 && c.b < 60)
            return MapTileKind::LockedDoor;
        if (c.r > 200 && c.g > 200 && c.b < 60)
            return MapTileKind::KeyPickup;
        if (c.r > 200 && c.g < 80 && c.b > 200)
            return MapTileKind::PotionPickup;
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

    void ClearWorldData(World &world)
    {
        world.wallObstacles.clear();
        world.obstacles.clear();
        world.doors.clear();
        world.enemies.clear();
        world.pickups.clear();
        world.portals.clear();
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

    float halfWidth = (float)mapImage.width * 0.5f;
    float halfHeight = (float)mapImage.height * 0.5f;
    playerSpawnPos = {0.0f, 0.0f, 0.0f};

    InitNavGrid(world.navGrid, mapImage.width, mapImage.height, BLOCK_SIZE);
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

            case MapTileKind::KeyPickup:
                SpawnPickup(world.pickups, ItemType::Key, tilePos, 1);
                break;

            case MapTileKind::PotionPickup:
                SpawnPickup(world.pickups, ItemType::HealthPotion, tilePos, 1);
                break;

            case MapTileKind::Empty:
                break;

            case MapTileKind::Portal:
            {
                Portal portal;
                portal.position = tilePos;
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
    return (idx >= 0) ? &world.doors[idx] : nullptr;
}

bool TryOpenNearestDoor(World &world, Player &player, float maxDist)
{
    if (GetItemCount(player, ItemType::Key) <= 0)
        return false;

    int idx = FindNearestClosedDoorIndex(world, player.position, maxDist);
    if (idx < 0)
        return false;

    Door &door = world.doors[idx];
    player.inventory[ItemType::Key] -= 1;
    door.isOpen = true;
    SetTileWalkable(world.navGrid, door.gridX, door.gridY, true);
    RefreshWorldObstacles(world);
    return true;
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

void DrawWorld(const World &world)
{
    DrawPlane({0.0f, -0.01f, 0.0f}, {200.0f, 200.0f}, world.theme.floorColor);

    for (const auto &wall : world.wallObstacles)
        DrawBoxAABB(wall, world.theme.wallColor, world.theme.wallWireColor);

    for (const auto &door : world.doors)
    {
        if (!door.isOpen)
            DrawBoxAABB(door.box, DARKBROWN, GOLD);
    }
    for (const auto &portal : world.portals)
    {
        Vector3 pos = {portal.position.x, 1.1f, portal.position.z};
        DrawCube(pos, 0.9f, 2.2f, 0.9f, Fade(SKYBLUE, 0.65f));
        DrawCubeWires(pos, 0.9f, 2.2f, 0.9f, WHITE);
    }
}
