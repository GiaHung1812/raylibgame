#pragma once

#include <raylib.h>
#include <vector>

struct Player;
struct World;

enum class ProjectileKind
{
    Bolt,
    Fireball,
    DarkOrb
};

struct Projectile
{
    ProjectileKind kind = ProjectileKind::Bolt;
    Vector3 position{};
    Vector3 velocity{};
    float damage = 35.0f;
    float knockback = 6.0f;
    float splashRadius = 0.0f;
    float life = 2.5f;
    int attackId = 0;
    bool fromEnemy = false;
    bool alive = true;
};

struct ProjectileEvents
{
    bool hitEnemy = false;
    bool hitWall = false;
    bool fireballBurst = false;
    bool brazierIgnited = false;
    bool playerHit = false;
    bool playerBlocked = false;
    bool playerParried = false;
    Vector3 eventPos{};
    Vector3 brazierPos{};
};

void SpawnProjectile(std::vector<Projectile> &projectiles, ProjectileKind kind,
                     Vector3 origin, Vector3 direction, float damage, float knockback,
                     int attackId, bool fromEnemy = false);
ProjectileEvents UpdateProjectiles(std::vector<Projectile> &projectiles, World &world, Player &player,
                                   bool isNight, bool isRainingOutdoors, float dt);
void DrawProjectiles3D(const std::vector<Projectile> &projectiles, float timeSec);
