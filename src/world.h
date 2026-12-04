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

struct World
{
    std::vector<AABB> wallObstacles;
    std::vector<AABB> obstacles;
    std::vector<Door> doors;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    NavGrid navGrid;
};

void InitWorld(World &world);
void DrawWorld(const World &world);
bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos);
const Door *FindNearestClosedDoor(const World &world, Vector3 pos, float maxDist = 2.6f);
bool TryOpenNearestDoor(World &world, Player &player, float maxDist = 2.6f);