#pragma once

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
};

struct Portal
{
    Vector3 position{};
    int targetZone = 0;
    bool isReturn = false;
};

struct World
{
    std::vector<AABB> wallObstacles;
    std::vector<AABB> obstacles;
    std::vector<Door> doors;
    std::vector<Brazier> braziers;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    std::vector<Portal> portals;
    ZoneTheme theme;
    NavGrid navGrid;
    std::vector<uint8_t> wallGrid; // 1 = permanent wall tile
    std::vector<uint8_t> explored; // 1 = revealed on minimap (persistent per zone)
};

void InitWorld(World &world);
void DrawWorldLit(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader);
void DrawWorldGroundDecals(const World &world, float timeSec);
void DrawWorldFlames(const World &world, const AtmosphereLighting &lighting, float timeSec, bool useShader);
void DrawSinglePortalBillboard(const Portal &portal, const Camera3D &camera, float timeSec,
                               const LightingSystem &lightingSys, const Texture2D *portalSheet = nullptr);
void DrawWorldEmissive(const World &world, const AtmosphereLighting &lighting, const Camera3D &camera,
                       float timeSec, bool useShader, const Texture2D *portalSheet = nullptr);
bool LoadDungeonFromImage(World &world, const char *imagePath, Vector3 &playerSpawnPos);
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
