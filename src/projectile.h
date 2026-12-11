#pragma once

#include <raylib.h>
#include <vector>
#include "enemy.h"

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

struct ProjectileHitInfo
{
    Vector3 pos{};
    float damage = 0.0f;
    EnemyType enemyType = EnemyType::Skeleton;
    bool isCrit = false;
    bool isWeak = false;
    bool killed = false;
    bool wasElite = false;
    bool wasMiniBoss = false;
    int miniBossId = 0;
};

struct ProjectileEvents
{
    bool hitEnemy = false;
    bool hitWall = false;
    bool fireballBurst = false;
    bool brazierIgnited = false;
    bool targetIgnited = false;
    bool secretBroken = false;
    bool anchorHit = false;
    bool anchorDestroyed = false;
    bool barrelDetonated = false;
    bool playerHit = false;
    bool playerBlocked = false;
    bool playerParried = false;
    Vector3 eventPos{};
    Vector3 brazierPos{};
    Vector3 targetPos{};
    Vector3 secretPos{};
    Vector3 anchorPos{};
    Vector3 barrelPos{};
    std::vector<ProjectileHitInfo> enemyHits;
};

void SpawnProjectile(std::vector<Projectile> &projectiles, ProjectileKind kind,
                     Vector3 origin, Vector3 direction, float damage, float knockback,
                     int attackId, bool fromEnemy = false, float splashScale = 1.0f);
ProjectileEvents UpdateProjectiles(std::vector<Projectile> &projectiles, World &world, Player &player,
                                   bool isNight, bool isRainingOutdoors, float dt,
                                   int remainingTideAnchors = 0);
void DrawProjectiles3D(const std::vector<Projectile> &projectiles, float timeSec);
