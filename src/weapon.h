#pragma once

#include <raylib.h>

enum class WeaponType
{
    Sword = 0,
    Battleaxe = 1,
    Crossbow = 2,
    EmberStaff = 3,
    Count
};

enum class WeaponState
{
    Idle,
    Attacking,
    Blocking
};

enum class SwordAttackType
{
    RightSlash,
    LeftSlash,
    Thrust
};

struct WeaponPose
{
    float forward = 0.0f;
    float side = 0.0f;
    float vertical = 0.0f;
    float pitchDeg = 0.0f;
    float yawDeg = 0.0f;
    float rollDeg = 0.0f;
};

struct Weapon
{
    WeaponType activeType = WeaponType::Sword;
    WeaponState state = WeaponState::Idle;
    SwordAttackType currentAttack = SwordAttackType::RightSlash;

    Model model{};       // Sword GLB model
    Model cubeModel{};   // Shared procedural cube for axe/crossbow/staff
    Model sphereModel{}; // Shared procedural sphere for staff ember orb
    Vector3 scale = {0.017f, 0.017f, 0.017f};

    // Rest pose offsets
    float forwardOffset = 0.46f;
    float sideOffset = 0.30f;
    float verticalOffset = -0.41f;
    float basePitchDeg = 29.8f;
    float baseYawDeg = -2.3f;
    float baseRollDeg = 14.7f;

    // Animated view-space delta pose
    WeaponPose pose{};
    WeaponPose startPose{};

    // Attack / fire timing
    float swingTimer = 0.0f;
    float swingDuration = 0.44f;
    float hitWindowStart = 0.14f;
    float hitWindowEnd = 0.28f;
    bool hitTriggered = false;
    int attackId = 0;

    // Combo chaining state
    int comboIndex = 0;
    float comboTimer = 0.0f;
    float comboResetTime = 1.15f;

    // Block / parry / equip / aim state
    float blockRecoil = 0.0f;
    float parryRaisePulse = 0.0f;
    float parryAnimTimer = 0.0f;
    float parryAnimDuration = 0.42f;
    bool inParryDeflect = false;
    bool isAiming = false;
    float aimBlend = 0.0f;
    float equipTimer = 0.0f;
    float visualTime = 0.0f;

    // Viewmodel bobbing state
    float bobTimer = 0.0f;
    float bobVertical = 0.0f;
    float bobSide = 0.0f;
};

void InitWeapon(Weapon &weapon);
void ResetWeapon(Weapon &weapon);
void SwitchWeapon(Weapon &weapon, WeaponType nextType);
const char *GetWeaponName(WeaponType type);
bool IsMeleeWeapon(const Weapon &weapon);
bool StartWeaponSwing(Weapon &weapon);
bool StartWeaponRiposte(Weapon &weapon);
bool CanStartWeaponBlock(const Weapon &weapon);
void SetWeaponBlocking(Weapon &weapon, bool blocking);
void SetWeaponAiming(Weapon &weapon, bool aiming);
void TriggerWeaponBlockRecoil(Weapon &weapon, bool parried);
bool UpdateWeapon(Weapon &weapon, bool isMoving, bool isSprinting, float dt);
float GetWeaponDamage(const Weapon &weapon);
float GetWeaponRange(const Weapon &weapon);
float GetWeaponKnockback(const Weapon &weapon);
int GetWeaponMaxTargets(const Weapon &weapon);
void DrawWeapon(const Weapon &weapon, const Camera3D &camera);
void UnloadWeapon(Weapon &weapon);
