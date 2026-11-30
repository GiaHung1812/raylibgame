#pragma once
#include <raylib.h>
#include <vector>

struct AABB
{
    Vector3 min;
    Vector3 max;
};

using CollisionList = std::vector<AABB>;

bool CheckAABBCollision(const AABB &a, const AABB &b);
bool CheckWorldCollision(const AABB &box, const CollisionList &obstacles);
RayCollision RaycastWorld(Ray ray, float maxDistance, const CollisionList &obstacles);
