#pragma once

#include <raylib.h>
#include <string>
#include <vector>
#include "atmosphere.h"
#include "audio.h"
#include "camera.h"
#include "enemy.h"
#include "lighting.h"
#include "lore.h"
#include "player.h"
#include "postfx.h"
#include "projectile.h"
#include "weapon.h"
#include "world.h"

enum class GameState
{
    Title,
    Intro,
    Playing,
    Paused,
    Crafting,
    ReadingLore,
    Codex,
    FullMap,
    NpcDialogue,
    Victory,
    DeadScene
};

enum class InteractHint
{
    None,
    BloodstainRecover,
    StaffAltarClaim,
    KeeperTalk,
    ChestCanOpen,
    LoreTabletRead,
    DoorCanOpenFree,
    DoorNeedKey,
    DoorCanOpen,
    Portal
};

struct DroppedGold
{
    bool active = false;
    int zoneIndex = 0;
    Vector3 position{};
    int amount = 0;
};

struct ZoneConfig
{
    const char *mapPath = "";
    ZoneTheme theme{};
    int prevZone = -1;
    int nextZone = -1;
};

struct ZoneState
{
    World world{};
    Vector3 spawnPos = {0.0f, 0.0f, 0.0f};
    bool initialized = false;
    bool cleared = false;
};

enum class SparkStyle
{
    Spark = 0,
    BloodDrop,
    BoneShard,
    ArmorShard,
    SpectralWisp,
    WoodShard
};

struct CombatSpark
{
    Vector3 position{};
    Vector3 velocity{};
    float life = 0.0f;
    float maxLife = 0.28f;
    Color color = GOLD;
    float size = 0.022f;
    SparkStyle style = SparkStyle::Spark;
    float angle = 0.0f;
    float spinSpeed = 0.0f;
    float gravity = 11.0f;
    bool landed = false;
};

struct SlashArc
{
    Vector3 center{};
    Vector3 axisA{};
    Vector3 axisB{};
    float radius = 0.62f;
    float thickness = 0.075f;
    float life = 0.0f;
    float maxLife = 0.18f;
    Color coreColor = WHITE;
    Color glowColor = {255, 195, 95, 255};
    bool isThrust = false;
};

struct FloatingNumber
{
    Vector3 worldPos{};
    std::string text;
    Color color = WHITE;
    float life = 0.0f;
    float maxLife = 0.85f;
    float scale = 1.0f;
};

struct NovaWave
{
    Vector3 origin{};
    float life = 0.0f;
    float maxLife = 0.42f;
    float maxRadius = 5.0f;
    Color color = ORANGE;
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
    WorldAssets worldAssets{};
    PostFxSystem postFx{};
    Texture2D portalTexture{};
    std::vector<EnemySprite> enemySprites;
    std::vector<CombatSpark> sparks;
    std::vector<SlashArc> slashArcs;
    std::vector<FloatingNumber> floatingNumbers;
    std::vector<NovaWave> novaWaves;
    std::vector<Projectile> projectiles;

    DroppedGold droppedGold{};
    int activeLoreId = -1;
    int codexSelectedLore = 0;
    int deathCount = 0;
    int totalKills = 0;
    int secretsFound = 0;
    int ngPlusLevel = 0;
    int highestZoneReached = 0;
    float mouseSensitivity = 0.0025f;
    int visualMode = 0; // 0=Hybrid (Glow+PS1 Dither), 1=Modern Glow, 2=Heavy PS1 Retro
    int menuSelectedIdx = 0;
    int menuPanel = 0; // 0=Realm Chronicle Preview, 1=Options, 2=Controls
    int menuSelectedZone = 0;
    int menuDraggingSlider = 0; // 0=None, 1=Sensitivity, 2=Volume
    float lightningFlash = 0.0f;
    float lightningCooldown = 9.0f;
    float screenAberration = 0.0f;
    float portalProximity = 0.0f;
    float fadeBlack = 0.0f;
    float letterboxAmount = 0.0f;
    float bossCutsceneTimer = 0.0f;
    Vector3 bossCutsceneTarget = {0.0f, 0.0f, 0.0f};
    bool shouldQuit = false;
    std::array<bool, LORE_ENTRY_COUNT> loreDiscovered{};
    float zoneBannerTimer = 0.0f;
    std::string dialogueText;
    float dialogueTimer = 0.0f;
    bool bossIntroSpoken = false;

    GameState state = GameState::Title;
    InteractHint interactHint = InteractHint::None;
    Vector3 lastHitPoint = {0.0f, 0.0f, 0.0f};
    float hitIndicatorTimer = 0.0f;
    float hitStopTimer = 0.0f;
    float riposteWindowTimer = 0.0f;
    float swordChargeHold = 0.0f;
    bool swordCharging = false;
    float emberNovaCooldown = 0.0f;
    float enemyLavaTickTimer = 0.0f;
    float deadTimer = 0.0f;
    float footstepTimer = 0.0f;
    float elapsedTime = 0.0f;
    float waterLevel = -0.35f;
    std::string currentRegionName = "Sunken Crypt";
    std::array<bool, 3> tideAnchorsBroken{};
    bool bossWardNotified = false;
    bool playerInFirelight = false;
    bool bossDefeated = false;

    std::string statusToast;
    float statusToastTimer = 0.0f;
};

void InitGame(Game &game);
void ResetGame(Game &game);
void LaunchGameFromMenu(Game &game, bool loadSaved, int startZone);
void StartNewGamePlus(Game &game);
bool IsLoreDiscovered(const Game &game, int loreId);
int CountDiscoveredLore(const Game &game);
int CountRemainingGlobalTideAnchors(const Game &game);
void EnsureZoneInitialized(Game &game, int zoneIndex);
void UnloadGame(Game &game);
void UpdateGame(Game &game, float dt);
void DrawGame3D(const Game &game);
void DrawGameScene(Game &game);
ZoneState &GetActiveZone(Game &game);
const ZoneState &GetActiveZone(const Game &game);
