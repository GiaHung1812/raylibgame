#pragma once

#include <raylib.h>
#include <map>
#include <vector>
#include "collisions.h"
#include "item.h"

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
    Vector3 dodgeDir;
    std::map<ItemType, int> inventory;
};

void InitPlayer(Player &player, Vector3 startPos);
bool TryStartPlayerDodge(Player &player, Vector3 moveDirection, Vector3 camForward);
void UpdatePlayer(Player &player, Vector3 moveDirection, bool jumpPressed, bool sprintHeld,
                  float deltaTime, const std::vector<AABB> &obstacles, float groundY = 0.0f);
DamageResult DamagePlayer(Player &player, float damage, Vector3 sourcePos = {0.0f, 0.0f, 0.0f});
bool HealPlayer(Player &player, float amount);
bool ConsumeMana(Player &player, float amount);
bool RestoreMana(Player &player, float amount);
float GetMeleeDamageMultiplier(const Player &player);
float GetStaffDamageMultiplier(const Player &player);
float GetArmorDamageMultiplier(const Player &player);
Vector3 GetPlayerEyePosition(const Player &player);
AABB GetPlayerAABB(const Player &player);
