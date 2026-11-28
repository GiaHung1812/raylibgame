#pragma once

#include <raylib.h>
#include <vector>
#include <cstdint>

struct NavGrid
{
    int width = 0;
    int height = 0;
    float blockSize = 2.0f;
    std::vector<uint8_t> walkable; // 1 = walkable, 0 = blocked
};

void InitNavGrid(NavGrid &grid, int width, int height, float blockSize);
void SetTileWalkable(NavGrid &grid, int gx, int gy, bool isWalkable);
bool IsWalkable(const NavGrid &grid, int gx, int gy);
void WorldToGrid(const NavGrid &grid, Vector3 worldPos, int &outX, int &outY);
Vector3 GridToWorld(const NavGrid &grid, int gx, int gy);
std::vector<Vector3> FindPath(const NavGrid &grid, Vector3 startPos, Vector3 goalPos, int maxVisited = 1024);
