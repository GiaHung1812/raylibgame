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
    player.moveSpeed = 3.7f;
    player.sprintSpeed = 5.4f;
    player.maxHealth = 100.0f;
    player.health = player.maxHealth;
    player.maxMana = 100.0f;
    player.mana = player.maxMana;
    player.meleeUpgradeLevel = 0;
    player.staffUpgradeLevel = 0;
    player.vitalityUpgradeLevel = 0;
    player.armorUpgradeLevel = 0;
    player.hasEmberStaff = false;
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
    player.dodgeTimer = 0.0f;
    player.dodgeInvulnTimer = 0.0f;
    player.dodgeCooldown = 0.0f;
    player.hasteTimer = 0.0f;
    player.dodgeDir = {0.0f, 0.0f, 0.0f};
    player.relicsOwned = 0;
    player.equippedRelics = {-1, -1};
    player.inventory.clear();
}

bool TryStartPlayerDodge(Player &player, Vector3 moveDirection, Vector3 camForward)
{
    if (player.health <= 0.0f || player.dodgeCooldown > 0.0f || player.dodgeTimer > 0.0f)
        return false;

    Vector3 dir = {moveDirection.x, 0.0f, moveDirection.z};
    if (Vector3LengthSqr(dir) > 0.0001f)
    {
        dir = Vector3Normalize(dir);
    }
    else
    {
        // No directional key pressed: crisp Souls backstep away from camera facing
        Vector3 back = {-camForward.x, 0.0f, -camForward.z};
        dir = (Vector3LengthSqr(back) > 0.0001f) ? Vector3Normalize(back) : Vector3{0.0f, 0.0f, 1.0f};
    }

    player.dodgeDir = dir;
    player.dodgeTimer = 0.22f;
    player.dodgeInvulnTimer = 0.26f;
    player.dodgeCooldown = 1.15f;
    player.isBlocking = false;
    player.parryTimer = 0.0f;
    return true;
}

void UpdatePlayer(Player &player, Vector3 moveDirection, bool jumpPressed, bool sprintHeld,
                  float deltaTime, const std::vector<AABB> &obstacles, float groundY)
{
    if (player.damageFlashTimer > 0.0f)
        player.damageFlashTimer = fmaxf(0.0f, player.damageFlashTimer - deltaTime);
    if (player.blockFlashTimer > 0.0f)
        player.blockFlashTimer = fmaxf(0.0f, player.blockFlashTimer - deltaTime);
    if (player.parryFlashTimer > 0.0f)
        player.parryFlashTimer = fmaxf(0.0f, player.parryFlashTimer - deltaTime);
    if (player.parryTimer > 0.0f)
        player.parryTimer = fmaxf(0.0f, player.parryTimer - deltaTime);
    if (player.dodgeTimer > 0.0f)
        player.dodgeTimer = fmaxf(0.0f, player.dodgeTimer - deltaTime);
    if (player.dodgeInvulnTimer > 0.0f)
        player.dodgeInvulnTimer = fmaxf(0.0f, player.dodgeInvulnTimer - deltaTime);
    if (player.dodgeCooldown > 0.0f)
        player.dodgeCooldown = fmaxf(0.0f, player.dodgeCooldown - deltaTime);
    if (player.hasteTimer > 0.0f)
        player.hasteTimer = fmaxf(0.0f, player.hasteTimer - deltaTime);

    if (player.mana < player.maxMana)
        player.mana = fminf(player.maxMana, player.mana + MANA_REGEN_RATE * deltaTime);

    bool hasMoveInput = Vector3LengthSqr(moveDirection) > 0.0001f;
    if (hasMoveInput)
        moveDirection = Vector3Normalize(moveDirection);

    // Sprint requires moving and not blocking
    player.isSprinting = sprintHeld && hasMoveInput && !player.isBlocking;

    float currentSpeed = player.moveSpeed;
    if (player.isBlocking)
        currentSpeed = player.moveSpeed * 0.62f;
    else if (player.isSprinting)
        currentSpeed = player.sprintSpeed;
    if (player.hasteTimer > 0.0f)
        currentSpeed *= 1.18f;

    // Calculate horizontal velocity (Quickstep Dodge overrides movement briefly with burst impulse)
    if (player.dodgeTimer > 0.0f)
    {
        constexpr float DODGE_SPEED = 10.8f;
        player.velocity.x = player.dodgeDir.x * DODGE_SPEED;
        player.velocity.z = player.dodgeDir.z * DODGE_SPEED;
    }
    else
    {
        player.velocity.x = moveDirection.x * currentSpeed;
        player.velocity.z = moveDirection.z * currentSpeed;
    }

    // Apply jump impulse when on ground
    const bool wasGrounded = player.isGrounded;
    if (jumpPressed && wasGrounded)
    {
        player.velocity.y = JUMP_FORCE;
        player.isGrounded = false;
    }

    // Apply gravity
    player.velocity.y += GRAVITY * deltaTime;

    auto checkHorizontalCollision = [&](Vector3 testPos) -> bool
    {
        float halfW = player.colliderSize.x * 0.5f;
        float halfD = player.colliderSize.z * 0.5f;
        AABB box{};
        box.min = {testPos.x - halfW, testPos.y + 0.02f, testPos.z - halfD};
        box.max = {testPos.x + halfW, testPos.y + player.colliderSize.y, testPos.z + halfD};
        return CheckWorldCollision(box, obstacles);
    };

    auto tryHorizontalMove = [&](float dx, float dz) -> bool
    {
        Vector3 cand = {player.position.x + dx, player.position.y, player.position.z + dz};
        if (!checkHorizontalCollision(cand))
        {
            player.position.x = cand.x;
            player.position.z = cand.z;
            return true;
        }

        // Smooth step-up onto stair landings, upper-floor ledges, or low curbs (up to 0.62m)
        if (groundY > player.position.y && (groundY - player.position.y) <= 0.62f)
        {
            cand.y = groundY + 0.01f;
            if (!checkHorizontalCollision(cand))
            {
                player.position = cand;
                return true;
            }
        }

        return false;
    };

    // X-axis movement and obstacle collision
    if (!tryHorizontalMove(player.velocity.x * deltaTime, 0.0f))
        player.velocity.x = 0.0f;

    // Z-axis movement and obstacle collision
    if (!tryHorizontalMove(0.0f, player.velocity.z * deltaTime))
        player.velocity.z = 0.0f;

    // Y-axis movement and obstacle collision (ceiling/headroom & landing on platforms)
    player.position.y += player.velocity.y * deltaTime;
    player.isGrounded = false;

    if (CheckWorldCollision(GetPlayerAABB(player), obstacles))
    {
        player.position.y -= player.velocity.y * deltaTime;
        if (player.velocity.y < 0.0f)
            player.isGrounded = true; // Landed on top of obstacle
        player.velocity.y = 0.0f;
    }

    // Rolling 3D terrain, staircases, upper platforms & crate top support
    if (player.position.y <= groundY)
    {
        player.position.y = groundY;
        player.velocity.y = 0.0f;
        player.isGrounded = true;
    }
    else if (wasGrounded && !jumpPressed && (player.position.y - groundY) < 0.48f && player.velocity.y <= 0.0f)
    {
        // Stick smoothly when walking down stairs or downhill slopes
        player.position.y = groundY;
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

DamageResult DamagePlayer(Player &player, float damage, Vector3 sourcePos, bool unblockable)
{
    (void)sourcePos;
    if (damage <= 0.0f || player.health <= 0.0f)
        return DamageResult::Ignored;

    // Quickstep Dodge i-frames: completely evade ALL strikes (including Crimson Unblockables!)
    if (player.dodgeInvulnTimer > 0.0f)
        return DamageResult::Dodged;

    // Perfect Parry: zero damage (fails against Crimson Unblockable Smashes!)
    if (!unblockable && player.isBlocking && player.parryTimer > 0.0f)
    {
        player.parryTimer = 0.0f;
        player.parryFlashTimer = 0.30f;
        return DamageResult::Parried;
    }

    // Standard Block: absorbs 75% damage (crushed by Crimson Unblockable Smashes!)
    float effectiveDamage = damage * GetArmorDamageMultiplier(player);
    if (!unblockable && player.isBlocking)
    {
        player.health = fmaxf(0.0f, player.health - effectiveDamage * 0.25f);
        player.blockFlashTimer = 0.22f;
        return DamageResult::Blocked;
    }

    if (unblockable && player.isBlocking)
    {
        player.isBlocking = false;
        player.parryTimer = 0.0f;
    }

    player.health = fmaxf(0.0f, player.health - effectiveDamage);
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
    return 1.0f + static_cast<float>(player.meleeUpgradeLevel) * 0.18f;
}

float GetStaffDamageMultiplier(const Player &player)
{
    return 1.0f + static_cast<float>(player.staffUpgradeLevel) * 0.20f;
}

float GetArmorDamageMultiplier(const Player &player)
{
    float mult = 1.0f - static_cast<float>(player.armorUpgradeLevel) * 0.10f;
    if (IsRelicEquipped(player, RelicId::WardensCrest))
        mult *= 0.82f;
    return Clamp(mult, 0.45f, 1.0f);
}

const char *GetRelicName(int relicIdx)
{
    static constexpr const char *NAMES[RELIC_COUNT] = {
        "Crimson Fang",
        "Ash-Step Ring",
        "Cinder Sigil",
        "Warden's Iron Crest",
        "Gold-Drinker Coin"};
    if (relicIdx < 0 || relicIdx >= RELIC_COUNT)
        return "Empty Slot";
    return NAMES[relicIdx];
}

const char *GetRelicDescription(int relicIdx)
{
    static constexpr const char *DESCS[RELIC_COUNT] = {
        "Parry heals +18 HP & +20 MP; Riposte deals +45% DMG.",
        "Dodging leaves a fiery blast behind you (32 DMG + Burn).",
        "Cinder Cleave, Nova & Fireball deal +25% DMG and burn foes.",
        "-18% incoming damage and +25% wider Parry timing window.",
        "+35% Gold from kills & chests; slaying foes grants Haste."};
    if (relicIdx < 0 || relicIdx >= RELIC_COUNT)
        return "Defeat Mini-Bosses or open Secret Chests to claim Relics.";
    return DESCS[relicIdx];
}

bool HasRelic(const Player &player, RelicId id)
{
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= RELIC_COUNT)
        return false;
    return (player.relicsOwned & (1u << idx)) != 0;
}

bool IsRelicEquipped(const Player &player, RelicId id)
{
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= RELIC_COUNT || !HasRelic(player, id))
        return false;
    return player.equippedRelics[0] == idx || player.equippedRelics[1] == idx;
}

bool UnlockRelic(Player &player, RelicId id)
{
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= RELIC_COUNT)
        return false;
    if (HasRelic(player, id))
        return false;
    player.relicsOwned |= static_cast<uint8_t>(1u << idx);
    // Auto-equip into the first empty slot so the player feels the power immediately!
    if (player.equippedRelics[0] < 0)
        player.equippedRelics[0] = idx;
    else if (player.equippedRelics[1] < 0)
        player.equippedRelics[1] = idx;
    return true;
}

int GrantNextUnownedRelic(Player &player)
{
    for (int i = 0; i < RELIC_COUNT; ++i)
    {
        if (UnlockRelic(player, static_cast<RelicId>(i)))
            return i;
    }
    return -1;
}

bool ToggleEquipRelic(Player &player, int relicIdx)
{
    if (relicIdx < 0 || relicIdx >= RELIC_COUNT || !HasRelic(player, static_cast<RelicId>(relicIdx)))
        return false;
    if (player.equippedRelics[0] == relicIdx)
    {
        player.equippedRelics[0] = player.equippedRelics[1];
        player.equippedRelics[1] = -1;
        return true;
    }
    if (player.equippedRelics[1] == relicIdx)
    {
        player.equippedRelics[1] = -1;
        return true;
    }
    if (player.equippedRelics[0] < 0)
        player.equippedRelics[0] = relicIdx;
    else if (player.equippedRelics[1] < 0)
        player.equippedRelics[1] = relicIdx;
    else
    {
        // Rotate oldest slot out and equip the new Relic cleanly
        player.equippedRelics[0] = player.equippedRelics[1];
        player.equippedRelics[1] = relicIdx;
    }
    return true;
}

int CountOwnedRelics(const Player &player)
{
    int c = 0;
    for (int i = 0; i < RELIC_COUNT; ++i)
        if ((player.relicsOwned & (1u << i)) != 0)
            c++;
    return c;
}

Vector3 GetPlayerEyePosition(const Player &player)
{
    float dodgeDip = (player.dodgeTimer > 0.0f) ? (-0.15f * (player.dodgeTimer / 0.22f)) : 0.0f;
    return {player.position.x, player.position.y + player.eyeHeight + player.bobOffset + dodgeDip, player.position.z};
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
