#pragma once

#include <raylib.h>
#include <array>
#include <vector>
#include "atmosphere.h"
#include "collisions.h"
#include "item.h"
#include "pathfinding.h"

struct Player;
struct LightingSystem;

enum class EnemyType
{
    Skeleton = 0,
    Goblin = 1,
    ShadowWraith = 2,
    Boss = 3,
    CursedGuard = 4,
    AshCultist = 5,
    CryptBrute = 6,
    Count
};

enum class EnemyState
{
    Idle,
    Chase,
    Attack,
    Dead
};

struct EnemyLootEntry
{
    ItemType type = ItemType::Gold;
    int amount = 0;
};

struct EnemyDef
{
    const char *name = "Enemy";
    const char *spritePath = "";
    float frameSize = 200.0f;
    bool removeBlackBg = false;
    bool has4DirSheet = false;
    float radius = 0.4f;
    float height = 1.75f;
    float speed = 2.6f;
    float maxHealth = 100.0f;
    float attackDamage = 10.0f;
    float attackRange = 1.4f;
    float attackCooldown = 1.0f;
    std::array<EnemyLootEntry, 3> drops{};
};

struct EnemySprite
{
    Texture2D texture{};
    float baseFrameHeight = 200.0f;
    float cellW = 200.0f;
    float cellH = 200.0f;
    // Exact bottom transparent padding ratio [row][col] measured from sprite pixels so boots touch floor
    std::array<std::array<float, 5>, 6> cellFootPad{};
};

struct Enemy
{
    EnemyType type = EnemyType::Skeleton;
    Vector3 position = {0.0f, 0.0f, 0.0f};
    Vector3 velocity = {0.0f, 0.0f, 0.0f};
    Vector3 facingDir = {0.0f, 0.0f, 1.0f};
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
    float staggerTimer = 0.0f;
    float attackCooldown = 0.0f;
    float rangedCooldown = 2.6f;
    int bossPhase = 1;
    bool isElite = false;
    bool isMiniBoss = false;
    int miniBossId = 0; // 1=Vaelor (Z1), 2=Malakor (Z2), 3=Lady Nyx (Z3)
    bool isGuarding = false;
    float guardTimer = 0.0f;
    float specialCooldown = 3.2f;
    float lungeTimer = 0.0f;
    Vector3 lungeDir = {0.0f, 0.0f, 0.0f};
    float burnTimer = 0.0f;
    float burnTickAccum = 0.0f;
    bool currentSwingUnblockable = false;
    int swingCounter = 0;
    float deathTimer = 0.0f;

    Vector3 spawnPos = {0.0f, 0.0f, 0.0f};
    Vector3 patrolTarget = {0.0f, 0.0f, 0.0f};
    float patrolWaitTimer = 0.0f;
    float patrolMoveTimer = 0.0f;
    bool hasPatrolTarget = false;
    bool isPatrolling = false;

    bool attackSwinging = false;
    bool attackHitApplied = false;
    bool isStrafing = false;
    float strafeSign = 1.0f;
    float strafeSwitchTimer = 0.0f;

    // 6-direction billboard hysteresis:
    // 0=FrontRight, 1=FrontLeft, 2=SideRight, 3=SideLeft, 4=BackRight, 5=BackLeft
    int facingView = 0;
    int candidateFacingView = 0;
    int facingStreak = 0;

    std::vector<Vector3> path;
    size_t pathIndex = 0;
    float repathTimer = 0.0f;
    float forgetTimer = 0.0f;
    Vector3 lastKnownPlayerPos{};
    bool hasLastKnownPos = false;
};

struct EnemyShot
{
    Vector3 origin{};
    Vector3 direction{};
    float damage = 14.0f;
};

struct EnemyUpdateResult
{
    bool playerHit = false;
    bool playerBlocked = false;
    bool playerParried = false;
    bool playerDodged = false;
    bool wraithBlinked = false;
    bool enemyAggroed = false;
    bool unblockableTelegraph = false;
    bool bossPhaseTriggered = false;
    bool bossDefeated = false;
    bool miniBossDefeated = false;
    int defeatedMiniBossId = 0;
    bool burnKilled = false;
    int attackerIndex = -1;
    Vector3 eventPos = {0.0f, 0.0f, 0.0f};
    Vector3 aggroPos = {0.0f, 0.0f, 0.0f};
    Vector3 blinkFrom = {0.0f, 0.0f, 0.0f};
    Vector3 blinkTo = {0.0f, 0.0f, 0.0f};
    Vector3 burnKillPos = {0.0f, 0.0f, 0.0f};
    std::vector<EnemyShot> shots;
};

const EnemyDef &GetEnemyDef(EnemyType type);
const char *GetEnemyDisplayName(const Enemy &enemy);
EnemySprite LoadEnemySprite(const char *imagePath, float baseFrameHeight, bool removeBlackBg = false);
void UnloadEnemySprite(EnemySprite &sprite);
std::vector<EnemySprite> LoadAllEnemySprites();
void UnloadAllEnemySprites(std::vector<EnemySprite> &sprites);
void InitEnemy(Enemy &enemy, Vector3 startPos, EnemyType type = EnemyType::Skeleton);
void PromoteEnemyToElite(Enemy &enemy);
void PromoteEnemyToMiniBoss(Enemy &enemy, int zoneIndex);
void ApplyBurnToEnemy(Enemy &enemy, float duration);
void ApplyEnemyNgPlusScaling(Enemy &enemy, int ngPlusLevel);
void DropEnemyLoot(std::vector<Pickup> &pickups, const Enemy &enemy, int ngPlusLevel = 0);
AABB GetEnemyAABB(const Enemy &enemy);
bool HasLineOfSight(Vector3 from, Vector3 to, const CollisionList &obstacles);
void StaggerEnemy(Enemy &enemy, float duration, Vector3 attackerPos, float knockbackForce);
bool DamageEnemy(Enemy &enemy, float damage, int attackId, Vector3 attackerPos, float knockbackForce,
                 bool inFirelight = false, bool isFireDamage = false, float *outActualDamage = nullptr,
                 bool isHeavyOrGuardBreak = false, bool *outGuarded = nullptr, bool *outGuardBroken = nullptr);
EnemyUpdateResult UpdateEnemies(std::vector<Enemy> &enemies, Player &player, float dt,
                                const CollisionList &obstacles, const NavGrid &navGrid,
                                bool isNight = false, int ngPlusLevel = 0,
                                const std::vector<FireLight> *fireLights = nullptr);
void DrawEnemyGroundShadows(const std::vector<Enemy> &enemies, float timeSec = 0.0f,
                            const LightingSystem *lightingSys = nullptr);
void DrawSingleEnemyBillboard(const Enemy &enemy, const Camera3D &camera,
                              const std::vector<EnemySprite> &sprites, float timeSec,
                              const AtmosphereLighting *lighting = nullptr,
                              const std::vector<FireLight> *fireLights = nullptr,
                              float fogDensity = 0.0f);
void DrawEnemies(const std::vector<Enemy> &enemies, const Camera3D &camera,
                 const std::vector<EnemySprite> &sprites, const AtmosphereLighting *lighting = nullptr,
                 const std::vector<FireLight> *fireLights = nullptr, float fogDensity = 0.0f,
                 float timeSec = 0.0f);
