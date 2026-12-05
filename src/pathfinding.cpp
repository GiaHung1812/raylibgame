#include "pathfinding.h"
#include <cmath>
#include <algorithm>

static bool InBounds(const NavGrid &grid, int gx, int gy)
{
    return gx >= 0 && gx < grid.width && gy >= 0 && gy < grid.height;
}

void InitNavGrid(NavGrid &grid, int width, int height, float blockSize)
{
    grid.width = width;
    grid.height = height;
    grid.blockSize = blockSize;

    if (width <= 0 || height <= 0)
    {
        grid.walkable.clear();
        return;
    }

    grid.walkable.assign(static_cast<size_t>(width) * height, 1);
}

void SetTileWalkable(NavGrid &grid, int gx, int gy, bool isWalkable)
{
    if (!InBounds(grid, gx, gy))
        return;

    grid.walkable[gy * grid.width + gx] = isWalkable ? 1 : 0;
}

bool IsWalkable(const NavGrid &grid, int gx, int gy)
{
    if (!InBounds(grid, gx, gy))
        return false;

    return grid.walkable[gy * grid.width + gx] != 0;
}

void WorldToGrid(const NavGrid &grid, Vector3 worldPos, int &outX, int &outY)
{
    outX = static_cast<int>(roundf(worldPos.x / grid.blockSize + grid.width * 0.5f));
    outY = static_cast<int>(roundf(worldPos.z / grid.blockSize + grid.height * 0.5f));
}

std::vector<Vector3> FindPath(const NavGrid &grid, Vector3 startPos, Vector3 goalPos, int maxVisited)
{
    int sx, sy, gx, gy;
    WorldToGrid(grid, startPos, sx, sy);
    WorldToGrid(grid, goalPos, gx, gy);

    if (!IsWalkable(grid, sx, sy) || !IsWalkable(grid, gx, gy))
        return {};
    if (sx == gx && sy == gy)
        return {};

    // Reuse scratch buffers to avoid repeated heap allocation across path queries
    const int totalTiles = grid.width * grid.height;
    static std::vector<int> parent;
    static std::vector<int> frontier;
    parent.assign(static_cast<size_t>(totalTiles), -1);
    frontier.clear();

    int startIdx = sy * grid.width + sx;
    int goalIdx = gy * grid.width + gx;

    parent[startIdx] = startIdx;
    frontier.push_back(startIdx);

    // BFS
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    bool reached = false;
    int visited = 1;
    size_t head = 0;

    while (head < frontier.size())
    {
        int curIdx = frontier[head++];

        if (curIdx == goalIdx)
        {
            reached = true;
            break;
        }

        int cx = curIdx % grid.width;
        int cy = curIdx / grid.width;

        for (int i = 0; i < 4; i++)
        {
            int nx = cx + dx[i];
            int ny = cy + dy[i];
            if (!IsWalkable(grid, nx, ny))
                continue;

            int nextIdx = ny * grid.width + nx;
            if (parent[nextIdx] != -1)
                continue;
            parent[nextIdx] = curIdx;
            visited++;
            if (visited > maxVisited)
                return {};
            frontier.push_back(nextIdx);
        }
    }
    if (!reached)
        return {};
    std::vector<Vector3> path;
    for (int cur = goalIdx; cur != startIdx; cur = parent[cur])
    {
        int cx = cur % grid.width;
        int cy = cur / grid.width;
        path.push_back(GridToWorld(grid, cx, cy));
    }

    std::reverse(path.begin(), path.end());
    return path;
}

Vector3 GridToWorld(const NavGrid &grid, int gx, int gy)
{
    float worldX = (gx - grid.width * 0.5f) * grid.blockSize;
    float worldZ = (gy - grid.height * 0.5f) * grid.blockSize;
    return {worldX, 0.0f, worldZ};
}
