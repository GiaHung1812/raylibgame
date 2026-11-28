#pragma once

#include <vector>
#include "collisions.h"
#include "enemy.h"
#include "pathfinding.h"

struct World
{
    std::vector<AABB> obstacles;
    std::vector<Enemy> enemies;
    NavGrid navGrid;
};

void InitWorld(World &world);
void DrawWorld(const World &world);
bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos);