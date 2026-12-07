#pragma once

#include <raylib.h>
#include <map>
#include <vector>
#include "collisions.h"
#include "item.h"

struct Player
{
    Vector3 position;
    Vector3 velocity;
    Vector3 colliderSize;
    float moveSpeed;
    float health;
    float maxHealth;
    float eyeHeight;
    bool isGrounded;
    float bobTimer;
    float bobOffset;
    float damageFlashTimer;
    std::map<ItemType, int> inventory;
};

void InitPlayer(Player &player, Vector3 startPos);
void UpdatePlayer(Player &player, Vector3 moveDirection, bool jumpPressed, float deltaTime, const std::vector<AABB> &obstacles);
bool DamagePlayer(Player &player, float damage, Vector3 sourcePos = {0.0f, 0.0f, 0.0f});
bool HealPlayer(Player &player, float amount);
Vector3 GetPlayerEyePosition(const Player &player);
AABB GetPlayerAABB(const Player &player);
