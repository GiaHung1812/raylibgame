#pragma once

#include <raylib.h>
#include <array>
#include <cstdint>
#include <map>
#include <vector>
#include "collisions.h"
#include "item.h"

enum class RelicId
{
    CrimsonFang = 0,  // Parry heals +18 HP / +20 MP; Riposte deals +45% DMG
    AshStepRing = 1,  // Dodge leaves an explosive fiery ember shockwave (32 DMG + Burn)
    CinderSigil = 2,  // Charged Cleave & Fireball deal +25% DMG and burn foes for 3.5s
    WardensCrest = 3, // -18% incoming damage & +25% longer Parry window
    GoldDrinker = 4,  // +35% bonus Gold & brief +18% Haste on kill
    Count
};

constexpr int RELIC_COUNT = static_cast<int>(RelicId::Count);

enum class DamageResult
{
    Ignored,
    Hit,
    Blocked,
    Parried,
    Dodged
};

struct Player
{
    Vector3 position;
    Vector3 velocity;
    Vector3 colliderSize;
    float moveSpeed;
    float sprintSpeed;
    float health;
    float maxHealth;
    float mana;
    float maxMana;
    int meleeUpgradeLevel;
    int staffUpgradeLevel;
    int vitalityUpgradeLevel;
    int armorUpgradeLevel;
    bool hasEmberStaff;
    float eyeHeight;
    bool isGrounded;
    bool isSprinting;
    bool isBlocking;
    float parryTimer;
    float bobTimer;
    float bobOffset;
    float damageFlashTimer;
    float blockFlashTimer;
    float parryFlashTimer;
    float dodgeTimer;
    float dodgeInvulnTimer;
    float dodgeCooldown;
    float hasteTimer;
    Vector3 dodgeDir;
    uint8_t relicsOwned;
    std::array<int, 2> equippedRelics;
    std::map<ItemType, int> inventory;
};

void InitPlayer(Player &player, Vector3 startPos);
bool TryStartPlayerDodge(Player &player, Vector3 moveDirection, Vector3 camForward);
void UpdatePlayer(Player &player, Vector3 moveDirection, bool jumpPressed, bool sprintHeld,
                  float deltaTime, const std::vector<AABB> &obstacles, float groundY = 0.0f);
DamageResult DamagePlayer(Player &player, float damage, Vector3 sourcePos = {0.0f, 0.0f, 0.0f}, bool unblockable = false);
bool HealPlayer(Player &player, float amount);
bool ConsumeMana(Player &player, float amount);
bool RestoreMana(Player &player, float amount);
float GetMeleeDamageMultiplier(const Player &player);
float GetStaffDamageMultiplier(const Player &player);
float GetArmorDamageMultiplier(const Player &player);
const char *GetRelicName(int relicIdx);
const char *GetRelicDescription(int relicIdx);
bool HasRelic(const Player &player, RelicId id);
bool IsRelicEquipped(const Player &player, RelicId id);
bool UnlockRelic(Player &player, RelicId id);
int GrantNextUnownedRelic(Player &player);
bool ToggleEquipRelic(Player &player, int relicIdx);
int CountOwnedRelics(const Player &player);
Vector3 GetPlayerEyePosition(const Player &player);
AABB GetPlayerAABB(const Player &player);
