#pragma once

#include <raylib.h>
#include <string>
#include <vector>
#include "atmosphere.h"
#include "audio.h"
#include "camera.h"
#include "enemy.h"
#include "lighting.h"
#include "player.h"
#include "projectile.h"
#include "weapon.h"
#include "world.h"

enum class GameState
{
    Title,
    Playing,
    Crafting,
    DeadScene
};

enum class InteractHint
{
    None,
    BrazierCanLight,
    BrazierNeedFuel,
    BrazierRainBlocked,
    DoorNeedKey,
    DoorCanOpen,
    Portal
};

struct ZoneConfig
{
    const char *mapPath = "";
    ZoneTheme theme{};
    int nextZone = 0;
};

struct ZoneState
{
    World world{};
    Vector3 spawnPos = {0.0f, 0.0f, 0.0f};
    bool initialized = false;
    bool cleared = false;
};

struct CombatSpark
{
    Vector3 position{};
    Vector3 velocity{};
    float life = 0.0f;
    float maxLife = 0.28f;
    Color color = GOLD;
};

struct Game
{
    std::vector<ZoneState> zones;
    int currentZone = 0;
    Player player{};
    GameCamera camera{};
    Weapon weapon{};
    AudioSystem audio{};
    WorldClock clock{};
    WeatherState weather{};
    AtmosphereLighting lighting{};
    LightingSystem lightingSys{};
    std::vector<EnemySprite> enemySprites;
    std::vector<CombatSpark> sparks;
    std::vector<Projectile> projectiles;

    GameState state = GameState::Title;
    InteractHint interactHint = InteractHint::None;
    Vector3 lastHitPoint = {0.0f, 0.0f, 0.0f};
    float hitIndicatorTimer = 0.0f;
    float hitStopTimer = 0.0f;
    float riposteWindowTimer = 0.0f;
    float deadTimer = 0.0f;
    float footstepTimer = 0.0f;
    float elapsedTime = 0.0f;
    bool playerInFirelight = false;

    std::string statusToast;
    float statusToastTimer = 0.0f;
};

void InitGame(Game &game);
void UnloadGame(Game &game);
void UpdateGame(Game &game, float dt);
void DrawGame3D(const Game &game);
ZoneState &GetActiveZone(Game &game);
const ZoneState &GetActiveZone(const Game &game);
