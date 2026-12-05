#pragma once

#include <vector>
#include "collisions.h"
#include "enemy.h"
#include "item.h"
#include "pathfinding.h"

struct Player;

struct Door
{
    AABB box{};
    Vector3 position{};
    int gridX = 0;
    int gridY = 0;
    bool isOpen = false;
};

struct ZoneTheme
{
    const char *name = "Ashen Dungeon";
    Color skyColor = {20, 24, 34, 255};
    Color floorColor = {45, 48, 56, 255};
    Color wallColor = {90, 95, 105, 255};
    Color wallWireColor = {55, 60, 70, 255};
};

struct Portal
{
    Vector3 position{};
    int targetZone = 0;
};

struct World
{
    std::vector<AABB> wallObstacles;
    std::vector<AABB> obstacles;
    std::vector<Door> doors;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    std::vector<Portal> portals;
    ZoneTheme theme;
    NavGrid navGrid;
};

void InitWorld(World &world);
void DrawWorld(const World &world);
bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos);
const Door *FindNearestClosedDoor(const World &world, Vector3 pos, float maxDist = 2.6f);
bool TryOpenNearestDoor(World &world, Player &player, float maxDist = 2.6f);
const Portal *FindNearestPortal(const World &world, Vector3 pos, float maxDist = 1.6f);