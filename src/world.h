#pragma once

#include <array>
#include <vector>
#include "atmosphere.h"
#include "collisions.h"
#include "enemy.h"
#include "item.h"
#include "pathfinding.h"

struct Player;
struct LightingSystem;

struct Door
{
    AABB box{};
    Vector3 position{};
    int gridX = 0;
    int gridY = 0;
    float yawDeg = 0.0f;
    float openAnim = 0.0f; // 0.0 = closed, animates smoothly to 1.0 when opened
    bool isOpen = false;
};

struct Brazier
{
    Vector3 position{};
    bool isLit = false;
    float lightRadius = 6.5f;
    float flickerPhase = 0.0f;
    float flameStrength = 1.0f; // 1.0 = full flame, shrinks toward 0.0 in outdoor rain
};

struct ZoneTheme
{
    const char *name = "Sunken Crypt";
    Color skyColor = {20, 24, 34, 255};
    Color floorColor = {45, 48, 56, 255};
    Color wallColor = {90, 95, 105, 255};
    Color wallWireColor = {55, 60, 70, 255};
    bool isOutdoor = false;
    int styleId = 0; // 0=Crypt, 1=Woods, 2=Mine, 3=Lighthouse
};

struct Portal
{
    Vector3 position{};
    int targetZone = 0;
    bool isReturn = false;
    float yawDeg = 0.0f;
};

struct Chest
{
    Vector3 position{};
    bool isOpen = false;
    bool isSecret = false;
    float openAnim = 0.0f; // 0.0 = sealed, animates smoothly to 1.0 when opened
};

struct PushableBox
{
    Vector3 position{};
    Vector3 startPos{};
    float yawDeg = 0.0f;
};

struct FloorSwitch
{
    Vector3 position{};
    Vector3 rewardPos{};
    float pressAnim = 0.0f;
    bool isPressed = false;
    bool rewardSpawned = false;
};

struct FireballTarget
{
    Vector3 position{};
    Vector3 rewardPos{};
    bool isLit = false;
};

struct PuzzleUpdateResult
{
    bool switchActivated = false;
    bool boxPushed = false;
    Vector3 rewardPos{};
};

struct SecretWall
{
    AABB box{};
    Vector3 position{};
    int gridX = 0;
    int gridY = 0;
    int hp = 2;
    bool isBroken = false;
};

struct SpikeTrap
{
    Vector3 position{};
    float cycleOffset = 0.0f;
    float phaseTimer = 0.0f;
    float playerHitCooldown = 0.0f;
    bool isWarning = false;
    bool isActive = false;
};

struct LoreTablet
{
    Vector3 position{};
    int loreId = 0;
    bool isRead = false;
};

struct BreakableProp
{
    Vector3 position{};
    bool isBarrel = false;
    bool isBroken = false;
};

enum class WorldPropKind
{
    GrassTuft = 0,
    RockCluster,
    Tombstone,
    MineBeam,
    SeaStack,
    BonePile
};

struct WorldProp
{
    Vector3 position{};
    float scale = 1.0f;
    float yawDeg = 0.0f;
    WorldPropKind kind = WorldPropKind::RockCluster;
};

struct EnemySpawnRecord
{
    Vector3 position{};
    EnemyType type = EnemyType::Skeleton;
    bool isElite = false;
};

struct World
{
    std::vector<AABB> wallObstacles;
    std::vector<uint8_t> wallIsPillar;
    std::vector<AABB> obstacles;
    std::vector<Door> doors;
    std::vector<Brazier> braziers;
    std::vector<Enemy> enemies;
    std::vector<EnemySpawnRecord> enemySpawns;
    std::vector<Pickup> pickups;
    std::vector<Portal> portals;
    std::vector<Chest> chests;
    std::vector<SecretWall> secretWalls;
    std::vector<SpikeTrap> spikeTraps;
    std::vector<LoreTablet> loreTablets;
    std::vector<BreakableProp> breakables;
    std::vector<WorldProp> props;
    std::vector<PushableBox> pushBoxes;
    std::vector<FloorSwitch> floorSwitches;
    std::vector<FireballTarget> fireballTargets;
    ZoneTheme theme;
    NavGrid navGrid;
    std::vector<uint8_t> wallGrid; // 1 = permanent wall tile
    std::vector<uint8_t> explored; // 1 = revealed on minimap (persistent per zone)
    bool hasKeeperNpc = false;
    Vector3 keeperPos{};
    bool hasStaffAltar = false;
    bool staffAltarTaken = false;
    Vector3 staffAltarPos{};
};

struct TrapUpdateResult
{
    bool playerHit = false;
    bool enemyKilled = false;
    bool enemyWasElite = false;
    Vector3 hitPos{};
    Vector3 killPos{};
};

struct NormalizedModel
{
    Model model{};
    float scale = 1.0f;
    float yOffset = 0.0f;
    bool loaded = false;
};

struct WorldAssets
{
    Model cubeModel{};
    Model planeModel{};
    Model terrainMireModel{};
    Model terrainCoastModel{};
    // Auto-normalized real 3D .glb prop models (assets/models/*.glb)
    NormalizedModel chestModel{};
    NormalizedModel brazierModel{};     // campFire.glb (outdoor firepit)
    NormalizedModel candelabraModel{};  // candelabraLit.glb (indoor gothic brazier)
    NormalizedModel crateModel{};       // box.glb
    NormalizedModel barrelModel{};      // barrel.glb
    NormalizedModel brokeBarrelModel{}; // brokeBarrel.glb
    NormalizedModel bonePileModel{};    // bonePile.glb
    NormalizedModel doorModel{};        // doorModel.glb
    NormalizedModel treeModel{};
    NormalizedModel keeperModel{};

    std::array<Texture2D, 4> wallTextures{};
    std::array<Texture2D, 4> floorTextures{};
    std::array<Texture2D, 2> ceilingTextures{};
    Texture2D barkTexture{};
    Texture2D doorTexture{};
    bool ready = false;
};

void InitWorldAssets(WorldAssets &assets, const LightingSystem &lightingSys);
void UnloadWorldAssets(WorldAssets &assets);
void InitWorld(World &world);
float GetWorldGroundHeight(const World &world, float x, float z);
float GetTerrainHeightForStyle(int styleId, float x, float z);
bool IsNearStaffAltar(const World &world, Vector3 pos, float maxDist = 2.5f);
bool TryClaimStaffAltar(World &world, Player &player, Vector3 &outAltarPos, float maxDist = 2.5f);
bool DamageBreakableRay(World &world, Ray ray, float maxDist, Vector3 &outBrokenPos, int ngPlusLevel = 0);
bool DamageBreakableRadius(World &world, Vector3 center, float radius, Vector3 &outBrokenPos, int ngPlusLevel = 0);
void UpdateWorldAnimations(World &world, float dt);
PuzzleUpdateResult UpdateWorldPuzzles(World &world, Player &player, float dt);
bool TriggerFireballTargetRadius(World &world, Vector3 center, float radius, Vector3 &outLitPos);
void DrawWorldLit(const World &world, const AtmosphereLighting &lighting, float timeSec,
                  bool useShader, const LightingSystem *lightingSys = nullptr,
                  const WorldAssets *assets = nullptr);
void DrawWorldGroundDecals(const World &world, float timeSec, const LightingSystem *lightingSys = nullptr);
void DrawWorldFlames(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader);
void DrawWorldGlowHalos(const World &world, const Camera3D &camera, const LightingSystem &lightingSys, float timeSec);
void DrawSinglePortalBillboard(const Portal &portal, const Camera3D &camera, float timeSec,
                               const LightingSystem &lightingSys, const Texture2D *portalSheet = nullptr);
void DrawWorldEmissive(const World &world, const AtmosphereLighting &lighting, const Camera3D &camera,
                       float timeSec, bool useShader, const Texture2D *portalSheet = nullptr);
bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos,
                          int zoneIndex = 0, int ngPlusLevel = 0);
void RespawnZoneEnemies(World &world, int ngPlusLevel = 0);
bool IsNearKeeperNpc(const World &world, Vector3 pos, float maxDist = 2.6f);
TrapUpdateResult UpdateSpikeTraps(World &world, Player &player, float dt);
const Door *FindNearestClosedDoor(const World &world, Vector3 pos, float maxDist = 2.6f);
bool TryOpenNearestDoor(World &world, Player &player, float maxDist = 2.6f);
void SyncWorldDoorsToGrid(World &world);
const Brazier *FindNearestUnlitBrazier(const World &world, Vector3 pos, float maxDist = 2.6f);
bool TryLightNearestBrazier(World &world, Player &player, bool isRainingOutdoors = false, float maxDist = 2.6f);
bool UpdateBraziers(World &world, float rainIntensity, float dt);
float ComputeFirelightAt(const World &world, Vector3 pos, float timeSec);
bool IsPointInBrazierLight(const World &world, Vector3 pos);
int CountLitBraziers(const World &world);
void RevealMinimapAround(World &world, Vector3 pos, float radius = 9.0f);
bool IsTileExplored(const World &world, int gx, int gy);
const Portal *FindNearestPortal(const World &world, Vector3 pos, float maxDist = 1.6f);
const Chest *FindNearestClosedChest(const World &world, Vector3 pos, float maxDist = 2.4f);
bool TryOpenNearestChest(World &world, Player &player, Vector3 &outChestPos, int &outGoldAmount, float maxDist = 2.4f);
const LoreTablet *FindNearestLoreTablet(const World &world, Vector3 pos, float maxDist = 2.4f);
int TryReadNearestLoreTablet(World &world, Vector3 pos, bool &outFirstTimeRead, float maxDist = 2.4f);
int DamageSecretWallRay(World &world, Ray ray, float maxDist, int damage, Vector3 &outHitPos);
bool DamageSecretWallRadius(World &world, Vector3 center, float radius, int damage, Vector3 &outBrokenPos);
