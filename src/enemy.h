#pragma once

#include <raylib.h>
#include <vector>
#include "collisions.h"
#include "pathfinding.h"

enum class EnemyType
{
    Skeleton,
    Goblin
};

enum class EnemyState
{
    Idle,
    Chase,
    Attack,
    Dead
};

struct EnemySprite
{
    Texture2D texture{};
    float baseFrameHeight = 200.0f;
};

struct Enemy
{
    EnemyType type = EnemyType::Skeleton;
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    float radius = 0.4f;
    float height = 1.75f;
    float speed = 2.6f;

    float health = 100.0f;
    float maxHealth = 100.0f;
    EnemyState state = EnemyState::Idle;

    int animFrame = 0;
    int animFrameCount = 1;
    float animTimer = 0.0f;
    float animSpeed = 0.15f;
    bool animLoop = true;

    int lastAttackId = -1;
    float hitFlashTimer = 0.0f;
    float attackCooldown = 0.0f;
    float deathTimer = 0.0f;

    std::vector<Vector3> path;
    size_t pathIndex = 0;
    float repathTimer = 0.0f;
    float forgetTimer = 0.0f;
    Vector3 lastKnownPlayerPos{};
    bool hasLastKnownPos = false;
};

EnemySprite LoadEnemySprite(const char *imagePath, float baseFrameHeight, bool removeBlackBg = false);
void UnloadEnemySprite(EnemySprite &sprite);
void InitEnemy(Enemy &enemy, Vector3 startPos, EnemyType type = EnemyType::Skeleton);
AABB GetEnemyAABB(const Enemy &enemy);
bool DamageEnemy(Enemy &enemy, float damage, int attackId, Vector3 attackerPos, float knockbackForce);
void UpdateEnemies(std::vector<Enemy> &enemies, Vector3 playerPos, float &playerHealth, float dt, const CollisionList &obstacles, const NavGrid &navGrid);
void DrawEnemies(const std::vector<Enemy> &enemies, const Camera3D &camera, const std::vector<EnemySprite> &sprites);
