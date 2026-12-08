#include "player.h"
#include <raymath.h>
#include <cmath>

// Physics constants
constexpr float GRAVITY = -20.0f;       // Downward acceleration (m/s^2)
constexpr float JUMP_FORCE = 7.6f;      // Upward impulse on jump (m/s)
constexpr float BOB_FREQUENCY = 7.6f;   // Head bobbing speed (steps/sec)
constexpr float BOB_AMPLITUDE = 0.042f; // Head bobbing vertical offset (meters)
constexpr float MANA_REGEN_RATE = 4.0f; // Passive mana regen per second

void InitPlayer(Player &player, Vector3 startPos)
{
    player.position = startPos;
    player.velocity = {0.0f, 0.0f, 0.0f};
    player.moveSpeed = 3.8f;
    player.sprintSpeed = 5.6f;
    player.maxHealth = 100.0f;
    player.health = player.maxHealth;
    player.maxMana = 100.0f;
    player.mana = player.maxMana;
    player.meleeUpgradeLevel = 0;
    player.staffUpgradeLevel = 0;
    player.eyeHeight = 1.6f;
    player.colliderSize = {0.5f, 1.8f, 0.5f};
    player.isGrounded = false;
    player.isSprinting = false;
    player.isBlocking = false;
    player.parryTimer = 0.0f;
    player.bobTimer = 0.0f;
    player.bobOffset = 0.0f;
    player.damageFlashTimer = 0.0f;
    player.blockFlashTimer = 0.0f;
    player.parryFlashTimer = 0.0f;
    player.inventory.clear();
}

void UpdatePlayer(Player &player, Vector3 moveDirection, bool jumpPressed, bool sprintHeld,
                  float deltaTime, const std::vector<AABB> &obstacles)
{
    if (player.damageFlashTimer > 0.0f)
        player.damageFlashTimer = fmaxf(0.0f, player.damageFlashTimer - deltaTime);
    if (player.blockFlashTimer > 0.0f)
        player.blockFlashTimer = fmaxf(0.0f, player.blockFlashTimer - deltaTime);
    if (player.parryFlashTimer > 0.0f)
        player.parryFlashTimer = fmaxf(0.0f, player.parryFlashTimer - deltaTime);
    if (player.parryTimer > 0.0f)
        player.parryTimer = fmaxf(0.0f, player.parryTimer - deltaTime);

    if (player.mana < player.maxMana)
        player.mana = fminf(player.maxMana, player.mana + MANA_REGEN_RATE * deltaTime);

    bool hasMoveInput = Vector3LengthSqr(moveDirection) > 0.0001f;
    if (hasMoveInput)
        moveDirection = Vector3Normalize(moveDirection);

    // Sprint requires moving and not blocking
    player.isSprinting = sprintHeld && hasMoveInput && !player.isBlocking;

    float currentSpeed = player.moveSpeed;
    if (player.isBlocking)
        currentSpeed = player.moveSpeed * 0.65f;
    else if (player.isSprinting)
        currentSpeed = player.sprintSpeed;

    // Calculate horizontal velocity
    player.velocity.x = moveDirection.x * currentSpeed;
    player.velocity.z = moveDirection.z * currentSpeed;

    // Apply jump impulse when on ground
    if (jumpPressed && player.isGrounded)
    {
        player.velocity.y = JUMP_FORCE;
        player.isGrounded = false;
    }

    // Apply gravity
    player.velocity.y += GRAVITY * deltaTime;

    // X-axis movement and obstacle collision
    player.position.x += player.velocity.x * deltaTime;
    if (CheckWorldCollision(GetPlayerAABB(player), obstacles))
    {
        player.position.x -= player.velocity.x * deltaTime;
        player.velocity.x = 0.0f;
    }

    // Z-axis movement and obstacle collision
    player.position.z += player.velocity.z * deltaTime;
    if (CheckWorldCollision(GetPlayerAABB(player), obstacles))
    {
        player.position.z -= player.velocity.z * deltaTime;
        player.velocity.z = 0.0f;
    }

    // Y-axis movement and obstacle collision
    player.position.y += player.velocity.y * deltaTime;
    player.isGrounded = false;

    if (CheckWorldCollision(GetPlayerAABB(player), obstacles))
    {
        player.position.y -= player.velocity.y * deltaTime;
        if (player.velocity.y < 0.0f)
            player.isGrounded = true; // Landed on top of obstacle
        player.velocity.y = 0.0f;
    }

    // Ground plane fallback (Y = 0)
    if (player.position.y <= 0.0f)
    {
        player.position.y = 0.0f;
        player.velocity.y = 0.0f;
        player.isGrounded = true;
    }

    // Head bobbing simulation during ground movement
    float speed = sqrtf(player.velocity.x * player.velocity.x + player.velocity.z * player.velocity.z);
    float targetBob = 0.0f;

    if (player.isGrounded && speed > 0.1f)
    {
        float freq = player.isSprinting ? BOB_FREQUENCY * 1.3f : BOB_FREQUENCY;
        player.bobTimer += deltaTime * freq;
        targetBob = sinf(player.bobTimer) * BOB_AMPLITUDE;
    }
    else
    {
        player.bobTimer = 0.0f;
    }

    // Smoothly interpolate bobbing offset back to rest position
    player.bobOffset += (targetBob - player.bobOffset) * 10.0f * deltaTime;
}

DamageResult DamagePlayer(Player &player, float damage, Vector3 sourcePos)
{
    (void)sourcePos;
    if (damage <= 0.0f || player.health <= 0.0f)
        return DamageResult::Ignored;

    // Perfect Parry: zero damage
    if (player.isBlocking && player.parryTimer > 0.0f)
    {
        player.parryTimer = 0.0f;
        player.parryFlashTimer = 0.30f;
        return DamageResult::Parried;
    }

    // Standard Block: absorbs 75% damage
    if (player.isBlocking)
    {
        player.health = fmaxf(0.0f, player.health - damage * 0.25f);
        player.blockFlashTimer = 0.22f;
        return DamageResult::Blocked;
    }

    player.health = fmaxf(0.0f, player.health - damage);
    player.damageFlashTimer = 0.25f;
    return DamageResult::Hit;
}

bool HealPlayer(Player &player, float amount)
{
    if (amount <= 0.0f || player.health <= 0.0f || player.health >= player.maxHealth)
        return false;

    player.health = fminf(player.maxHealth, player.health + amount);
    return true;
}

bool ConsumeMana(Player &player, float amount)
{
    if (amount <= 0.0f)
        return true;
    if (player.mana < amount)
        return false;

    player.mana -= amount;
    return true;
}

bool RestoreMana(Player &player, float amount)
{
    if (amount <= 0.0f || player.mana >= player.maxMana)
        return false;

    player.mana = fminf(player.maxMana, player.mana + amount);
    return true;
}

float GetMeleeDamageMultiplier(const Player &player)
{
    return 1.0f + static_cast<float>(player.meleeUpgradeLevel) * 0.15f;
}

float GetStaffDamageMultiplier(const Player &player)
{
    return 1.0f + static_cast<float>(player.staffUpgradeLevel) * 0.15f;
}

Vector3 GetPlayerEyePosition(const Player &player)
{
    return {player.position.x, player.position.y + player.eyeHeight + player.bobOffset, player.position.z};
}

AABB GetPlayerAABB(const Player &player)
{
    float halfW = player.colliderSize.x * 0.5f;
    float halfD = player.colliderSize.z * 0.5f;

    AABB box;
    box.min = {
        player.position.x - halfW,
        player.position.y,
        player.position.z - halfD};
    box.max = {
        player.position.x + halfW,
        player.position.y + player.colliderSize.y,
        player.position.z + halfD};
    return box;
}
