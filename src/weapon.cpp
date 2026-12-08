#include "weapon.h"
#include <raymath.h>
#include <cmath>

namespace
{
struct AttackSpec
{
    float duration;
    float hitStart;
    float hitEnd;
    float damage;
    float range;
    float knockback;
};

const AttackSpec &GetAttackSpec(WeaponType type, SwordAttackType attack)
{
    // Sword specs (deliberate, weighty swings)
    static constexpr AttackSpec SWORD_RIGHT = {0.44f, 0.14f, 0.28f, 25.0f, 2.5f, 6.0f};
    static constexpr AttackSpec SWORD_LEFT = {0.44f, 0.14f, 0.28f, 28.0f, 2.5f, 6.5f};
    static constexpr AttackSpec SWORD_THRUST = {0.54f, 0.17f, 0.32f, 50.0f, 3.2f, 10.5f};

    // Battleaxe specs (slower, devastating cleave & knockback)
    static constexpr AttackSpec AXE_RIGHT = {0.60f, 0.21f, 0.36f, 42.0f, 2.7f, 10.5f};
    static constexpr AttackSpec AXE_LEFT = {0.60f, 0.21f, 0.36f, 46.0f, 2.7f, 11.5f};
    static constexpr AttackSpec AXE_HEAVY = {0.72f, 0.26f, 0.44f, 68.0f, 3.0f, 15.0f};

    // Ranged / magic specs
    static constexpr AttackSpec CROSSBOW_SHOT = {0.68f, 0.02f, 0.10f, 40.0f, 30.0f, 5.5f};
    static constexpr AttackSpec STAFF_CAST = {0.62f, 0.11f, 0.21f, 44.0f, 26.0f, 8.5f};

    if (type == WeaponType::Crossbow)
        return CROSSBOW_SHOT;
    if (type == WeaponType::EmberStaff)
        return STAFF_CAST;

    if (type == WeaponType::Battleaxe)
    {
        switch (attack)
        {
        case SwordAttackType::RightSlash:
            return AXE_RIGHT;
        case SwordAttackType::LeftSlash:
            return AXE_LEFT;
        case SwordAttackType::Thrust:
            return AXE_HEAVY;
        }
        return AXE_RIGHT;
    }

    switch (attack)
    {
    case SwordAttackType::RightSlash:
        return SWORD_RIGHT;
    case SwordAttackType::LeftSlash:
        return SWORD_LEFT;
    case SwordAttackType::Thrust:
        return SWORD_THRUST;
    }
    return SWORD_RIGHT;
}

SwordAttackType GetComboAttack(int comboIndex)
{
    switch (comboIndex)
    {
    case 0:
        return SwordAttackType::RightSlash;
    case 1:
        return SwordAttackType::LeftSlash;
    case 2:
        return SwordAttackType::Thrust;
    default:
        return SwordAttackType::RightSlash;
    }
}

float EaseOutCubic(float u)
{
    float inv = 1.0f - Clamp(u, 0.0f, 1.0f);
    return 1.0f - inv * inv * inv;
}

float EaseInOutSine(float u)
{
    float clamped = Clamp(u, 0.0f, 1.0f);
    return 0.5f - 0.5f * cosf(clamped * PI);
}

WeaponPose LerpPose(const WeaponPose &a, const WeaponPose &b, float t)
{
    WeaponPose out;
    out.forward = Lerp(a.forward, b.forward, t);
    out.side = Lerp(a.side, b.side, t);
    out.vertical = Lerp(a.vertical, b.vertical, t);
    out.pitchDeg = Lerp(a.pitchDeg, b.pitchDeg, t);
    out.yawDeg = Lerp(a.yawDeg, b.yawDeg, t);
    out.rollDeg = Lerp(a.rollDeg, b.rollDeg, t);
    return out;
}

void ApplySlashMotion(Weapon &weapon, float t, float windupEnd, float slashEnd,
                      const WeaponPose &windup, const WeaponPose &finish, const WeaponPose &settle)
{
    if (t < windupEnd)
    {
        float p = EaseInOutSine(t / windupEnd);
        weapon.pose = LerpPose(weapon.startPose, windup, p);
    }
    else if (t < slashEnd)
    {
        float u = (t - windupEnd) / (slashEnd - windupEnd);
        float p = EaseOutCubic(u);
        weapon.pose = LerpPose(windup, finish, p);

        float arc = sinf(u * PI);
        weapon.pose.forward += arc * 0.18f;
    }
    else
    {
        float p = EaseInOutSine((t - slashEnd) / (1.0f - slashEnd));
        weapon.pose = LerpPose(finish, settle, p);
    }
}

void UpdateSwordRightSlash(Weapon &weapon, float t)
{
    // Exact right-side mirror of LeftSlash for sword.glb
    const WeaponPose windup = {-0.08f, -0.02f, 0.22f, 16.0f, -8.0f, -36.0f};
    const WeaponPose finish = {0.02f, -0.84f, -0.16f, -102.0f, 62.0f, -68.0f};
    const WeaponPose settle = {-0.02f, -0.78f, -0.12f, -92.0f, 54.0f, -64.0f};
    ApplySlashMotion(weapon, t, 0.22f, 0.60f, windup, finish, settle);
}

void UpdateSwordLeftSlash(Weapon &weapon, float t)
{
    const WeaponPose windup = {-0.08f, -0.58f, 0.22f, 15.0f, 12.0f, 55.0f};
    const WeaponPose finish = {0.02f, 0.24f, -0.16f, -140.0f, -24.0f, 55.0f};
    const WeaponPose settle = {-0.02f, 0.18f, -0.12f, -125.0f, -20.0f, 55.0f};
    ApplySlashMotion(weapon, t, 0.22f, 0.60f, windup, finish, settle);
}

void UpdateSwordThrust(Weapon &weapon, float t)
{
    const WeaponPose chamber = {-0.16f, -0.16f, 0.20f, -73.0f, 9.0f, -10.0f};
    const WeaponPose extended = {0.46f, -0.22f, 0.26f, -73.0f, 9.0f, -10.0f};
    const WeaponPose holdPose = {0.40f, -0.21f, 0.25f, -73.0f, 9.0f, -10.0f};
    const WeaponPose rest{};

    constexpr float chamberEnd = 0.26f;
    constexpr float thrustEnd = 0.54f;
    constexpr float holdEnd = 0.68f;

    if (t < chamberEnd)
        weapon.pose = LerpPose(weapon.startPose, chamber, EaseInOutSine(t / chamberEnd));
    else if (t < thrustEnd)
        weapon.pose = LerpPose(chamber, extended, EaseOutCubic((t - chamberEnd) / (thrustEnd - chamberEnd)));
    else if (t < holdEnd)
        weapon.pose = LerpPose(extended, holdPose, (t - thrustEnd) / (holdEnd - thrustEnd));
    else
        weapon.pose = LerpPose(holdPose, rest, EaseInOutSine((t - holdEnd) / (1.0f - holdEnd)));
}

void UpdateAxeMotion(Weapon &weapon, float t)
{
    if (weapon.currentAttack == SwordAttackType::RightSlash)
    {
        const WeaponPose windup = {-0.10f, 0.12f, 0.24f, 18.0f, -14.0f, -52.0f};
        const WeaponPose finish = {0.04f, -0.68f, -0.18f, -128.0f, 24.0f, -52.0f};
        const WeaponPose settle = {-0.02f, -0.60f, -0.14f, -112.0f, 18.0f, -52.0f};
        ApplySlashMotion(weapon, t, 0.28f, 0.64f, windup, finish, settle);
    }
    else if (weapon.currentAttack == SwordAttackType::LeftSlash)
    {
        const WeaponPose windup = {-0.10f, -0.64f, 0.24f, 18.0f, 14.0f, 52.0f};
        const WeaponPose finish = {0.04f, 0.16f, -0.18f, -128.0f, -24.0f, 52.0f};
        const WeaponPose settle = {-0.02f, 0.10f, -0.14f, -112.0f, -18.0f, 52.0f};
        ApplySlashMotion(weapon, t, 0.28f, 0.64f, windup, finish, settle);
    }
    else
    {
        // Attack 3 for Battleaxe: heavy overhead execution cleave straight down center
        const WeaponPose windup = {-0.12f, -0.26f, 0.36f, 38.0f, 0.0f, 0.0f};
        const WeaponPose finish = {0.12f, -0.28f, -0.26f, -118.0f, 0.0f, 0.0f};
        const WeaponPose settle = {0.04f, -0.26f, -0.18f, -98.0f, 0.0f, 0.0f};
        ApplySlashMotion(weapon, t, 0.32f, 0.66f, windup, finish, settle);
    }
}

void UpdateCrossbowShotMotion(Weapon &weapon, float t)
{
    WeaponPose aimOffset = weapon.isAiming ? WeaponPose{0.02f, -0.26f, 0.12f, 0.0f, 0.0f, 0.0f}
                                           : WeaponPose{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    WeaponPose kick = aimOffset;
    kick.forward -= 0.14f;
    kick.vertical += 0.04f;
    kick.pitchDeg += 11.0f;

    WeaponPose reloadDip = aimOffset;
    reloadDip.vertical -= 0.14f;
    reloadDip.pitchDeg -= 16.0f;

    if (t < 0.18f)
        weapon.pose = LerpPose(weapon.startPose, kick, EaseOutCubic(t / 0.18f));
    else if (t < 0.62f)
        weapon.pose = LerpPose(kick, reloadDip, EaseInOutSine((t - 0.18f) / 0.44f));
    else
        weapon.pose = LerpPose(reloadDip, aimOffset, EaseInOutSine((t - 0.62f) / 0.38f));
}

void UpdateStaffCastMotion(Weapon &weapon, float t)
{
    const WeaponPose windup = {-0.10f, -0.04f, 0.08f, 14.0f, 0.0f, 6.0f};
    const WeaponPose castOut = {0.22f, -0.14f, 0.14f, -26.0f, 6.0f, -6.0f};
    const WeaponPose rest{};

    if (t < 0.22f)
        weapon.pose = LerpPose(weapon.startPose, windup, EaseInOutSine(t / 0.22f));
    else if (t < 0.48f)
        weapon.pose = LerpPose(windup, castOut, EaseOutCubic((t - 0.22f) / 0.26f));
    else
        weapon.pose = LerpPose(castOut, rest, EaseInOutSine((t - 0.48f) / 0.52f));
}

void UpdateWeaponBobbing(Weapon &weapon, bool isMoving, bool isSprinting, float dt)
{
    if (isMoving && weapon.state != WeaponState::Blocking && !weapon.isAiming)
    {
        float freq = isSprinting ? 9.8f : 7.6f;
        float ampScale = isSprinting ? 1.25f : 0.92f;
        weapon.bobTimer += dt * freq;
        weapon.bobVertical = sinf(weapon.bobTimer) * 0.015f * ampScale;
        weapon.bobSide = sinf(weapon.bobTimer * 0.5f) * 0.012f * ampScale;
        return;
    }

    weapon.bobTimer = 0.0f;
    float damp = Clamp(dt * 8.0f, 0.0f, 1.0f);
    weapon.bobVertical = Lerp(weapon.bobVertical, 0.0f, damp);
    weapon.bobSide = Lerp(weapon.bobSide, 0.0f, damp);
}

void DrawWeaponPart(const Model &partModel, Vector3 anchorPos, Matrix rotMatrix,
                    Vector3 localOffset, Vector3 localScale, Color color)
{
    Vector3 worldPos = Vector3Add(anchorPos, Vector3Transform(localOffset, rotMatrix));
    Vector3 axis = {1.0f, 0.0f, 0.0f};
    float angleRad = 0.0f;
    QuaternionToAxisAngle(QuaternionFromMatrix(rotMatrix), &axis, &angleRad);
    DrawModelEx(partModel, worldPos, axis, angleRad * RAD2DEG, localScale, color);
}
} // namespace

void ResetWeapon(Weapon &weapon)
{
    weapon.activeType = WeaponType::Sword;
    weapon.state = WeaponState::Idle;
    weapon.currentAttack = SwordAttackType::RightSlash;
    weapon.forwardOffset = 0.46f;
    weapon.sideOffset = 0.30f;
    weapon.verticalOffset = -0.41f;
    weapon.basePitchDeg = 29.8f;
    weapon.baseYawDeg = -2.3f;
    weapon.baseRollDeg = 14.7f;
    weapon.scale = {0.017f, 0.017f, 0.017f};

    weapon.pose = {};
    weapon.startPose = {};

    weapon.swingTimer = 0.0f;
    weapon.swingDuration = 0.44f;
    weapon.hitWindowStart = 0.14f;
    weapon.hitWindowEnd = 0.28f;
    weapon.hitTriggered = false;

    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;
    weapon.blockRecoil = 0.0f;
    weapon.parryRaisePulse = 0.0f;
    weapon.parryAnimTimer = 0.0f;
    weapon.inParryDeflect = false;
    weapon.isAiming = false;
    weapon.aimBlend = 0.0f;
    weapon.equipTimer = 0.0f;
    weapon.visualTime = 0.0f;

    weapon.bobTimer = 0.0f;
    weapon.bobVertical = 0.0f;
    weapon.bobSide = 0.0f;
}

void InitWeapon(Weapon &weapon)
{
    ResetWeapon(weapon);
    weapon.attackId = 0;
    weapon.model = LoadModel("assets/sword.glb");
    weapon.cubeModel = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    weapon.sphereModel = LoadModelFromMesh(GenMeshSphere(0.5f, 12, 12));
}

void SwitchWeapon(Weapon &weapon, WeaponType nextType)
{
    if (weapon.activeType == nextType || nextType == WeaponType::Count)
        return;

    weapon.activeType = nextType;
    weapon.state = WeaponState::Idle;
    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;
    weapon.swingTimer = 0.0f;
    weapon.hitTriggered = false;
    weapon.inParryDeflect = false;
    weapon.parryAnimTimer = 0.0f;
    weapon.isAiming = false;
    weapon.aimBlend = 0.0f;
    weapon.equipTimer = 0.20f;
    weapon.pose = {0.0f, 0.0f, -0.26f, -18.0f, 0.0f, 0.0f};
}

const char *GetWeaponName(WeaponType type)
{
    switch (type)
    {
    case WeaponType::Sword:
        return "Iron Sword";
    case WeaponType::Battleaxe:
        return "Battleaxe";
    case WeaponType::Crossbow:
        return "Crossbow";
    case WeaponType::EmberStaff:
        return "Ember Staff";
    case WeaponType::Count:
        break;
    }
    return "Weapon";
}

bool IsMeleeWeapon(const Weapon &weapon)
{
    return weapon.activeType == WeaponType::Sword || weapon.activeType == WeaponType::Battleaxe;
}

bool StartWeaponSwing(Weapon &weapon)
{
    if (weapon.state != WeaponState::Idle)
        return false;

    if (IsMeleeWeapon(weapon))
    {
        weapon.currentAttack = GetComboAttack(weapon.comboIndex);
        weapon.comboIndex = (weapon.comboIndex + 1) % 3;
    }
    else
    {
        weapon.currentAttack = SwordAttackType::RightSlash;
        weapon.comboIndex = 0;
    }

    weapon.comboTimer = 0.0f;
    const AttackSpec &spec = GetAttackSpec(weapon.activeType, weapon.currentAttack);
    weapon.swingDuration = spec.duration;
    weapon.hitWindowStart = spec.hitStart;
    weapon.hitWindowEnd = spec.hitEnd;

    weapon.startPose = weapon.pose;
    weapon.state = WeaponState::Attacking;
    weapon.swingTimer = 0.0f;
    weapon.hitTriggered = false;
    weapon.attackId++;
    return true;
}

bool StartWeaponRiposte(Weapon &weapon)
{
    if (!IsMeleeWeapon(weapon))
        return false;

    weapon.currentAttack = SwordAttackType::Thrust;
    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;

    weapon.swingDuration = (weapon.activeType == WeaponType::Battleaxe) ? 0.52f : 0.42f;
    weapon.hitWindowStart = 0.11f;
    weapon.hitWindowEnd = 0.28f;

    weapon.inParryDeflect = false;
    weapon.parryAnimTimer = 0.0f;
    weapon.startPose = weapon.pose;
    weapon.state = WeaponState::Attacking;
    weapon.swingTimer = 0.0f;
    weapon.hitTriggered = false;
    weapon.attackId++;
    return true;
}

bool CanStartWeaponBlock(const Weapon &weapon)
{
    if (!IsMeleeWeapon(weapon))
        return false;
    if (weapon.state == WeaponState::Idle || weapon.state == WeaponState::Blocking)
        return true;

    float t = (weapon.swingDuration > 0.0f) ? (weapon.swingTimer / weapon.swingDuration) : 1.0f;
    return t >= 0.72f;
}

void SetWeaponBlocking(Weapon &weapon, bool blocking)
{
    if (!IsMeleeWeapon(weapon))
    {
        if (weapon.state == WeaponState::Blocking)
            weapon.state = WeaponState::Idle;
        return;
    }

    if (blocking)
    {
        if (weapon.state != WeaponState::Blocking && CanStartWeaponBlock(weapon))
        {
            weapon.state = WeaponState::Blocking;
            weapon.swingTimer = 0.0f;
            weapon.comboIndex = 0;
            weapon.parryRaisePulse = 1.0f;
        }
    }
    else if (weapon.state == WeaponState::Blocking)
    {
        weapon.state = WeaponState::Idle;
        weapon.inParryDeflect = false;
        weapon.parryAnimTimer = 0.0f;
    }
}

void SetWeaponAiming(Weapon &weapon, bool aiming)
{
    weapon.isAiming = (weapon.activeType == WeaponType::Crossbow) && aiming;
}

void TriggerWeaponBlockRecoil(Weapon &weapon, bool parried)
{
    if (parried)
    {
        weapon.inParryDeflect = true;
        weapon.parryAnimTimer = 0.0f;
        weapon.startPose = weapon.pose;
        weapon.blockRecoil = 0.0f;
    }
    else
    {
        weapon.blockRecoil = 1.0f;
    }
}

float GetWeaponDamage(const Weapon &weapon)
{
    return GetAttackSpec(weapon.activeType, weapon.currentAttack).damage;
}

float GetWeaponRange(const Weapon &weapon)
{
    return GetAttackSpec(weapon.activeType, weapon.currentAttack).range;
}

float GetWeaponKnockback(const Weapon &weapon)
{
    return GetAttackSpec(weapon.activeType, weapon.currentAttack).knockback;
}

int GetWeaponMaxTargets(const Weapon &weapon)
{
    return (weapon.activeType == WeaponType::Battleaxe) ? 2 : 1;
}

bool UpdateWeapon(Weapon &weapon, bool isMoving, bool isSprinting, float dt)
{
    weapon.visualTime += dt;
    UpdateWeaponBobbing(weapon, isMoving, isSprinting, dt);

    if (weapon.blockRecoil > 0.0f)
        weapon.blockRecoil = fmaxf(0.0f, weapon.blockRecoil - dt * 6.5f);
    if (weapon.parryRaisePulse > 0.0f)
        weapon.parryRaisePulse = fmaxf(0.0f, weapon.parryRaisePulse - dt * 6.0f);
    if (weapon.equipTimer > 0.0f)
        weapon.equipTimer = fmaxf(0.0f, weapon.equipTimer - dt);

    float targetAim = weapon.isAiming ? 1.0f : 0.0f;
    weapon.aimBlend = Lerp(weapon.aimBlend, targetAim, Clamp(dt * 12.0f, 0.0f, 1.0f));

    bool shouldCheckHit = false;
    weapon.comboTimer += dt;

    if (weapon.state == WeaponState::Attacking)
    {
        weapon.swingTimer += dt;
        float t = Clamp(weapon.swingTimer / weapon.swingDuration, 0.0f, 1.0f);

        if (weapon.activeType == WeaponType::Sword)
        {
            switch (weapon.currentAttack)
            {
            case SwordAttackType::RightSlash:
                UpdateSwordRightSlash(weapon, t);
                break;
            case SwordAttackType::LeftSlash:
                UpdateSwordLeftSlash(weapon, t);
                break;
            case SwordAttackType::Thrust:
                UpdateSwordThrust(weapon, t);
                break;
            }
        }
        else if (weapon.activeType == WeaponType::Battleaxe)
        {
            UpdateAxeMotion(weapon, t);
        }
        else if (weapon.activeType == WeaponType::Crossbow)
        {
            UpdateCrossbowShotMotion(weapon, t);
        }
        else
        {
            UpdateStaffCastMotion(weapon, t);
        }

        if (!weapon.hitTriggered &&
            weapon.swingTimer >= weapon.hitWindowStart &&
            weapon.swingTimer <= weapon.hitWindowEnd)
        {
            weapon.hitTriggered = true;
            shouldCheckHit = true;
        }

        if (weapon.swingTimer >= weapon.swingDuration)
        {
            weapon.state = WeaponState::Idle;
            weapon.swingTimer = 0.0f;
        }
    }
    else if (weapon.state == WeaponState::Blocking)
    {
        WeaponPose guard = {0.06f, -0.16f, 0.16f, -12.0f, 18.0f, 62.0f};

        if (weapon.inParryDeflect)
        {
            weapon.parryAnimTimer += dt;
            float t = Clamp(weapon.parryAnimTimer / weapon.parryAnimDuration, 0.0f, 1.0f);

            const WeaponPose catchPose = {-0.02f, -0.22f, 0.12f, -4.0f, 24.0f, 76.0f};
            const WeaponPose deflectPose = {0.22f, 0.14f, 0.20f, -42.0f, -26.0f, -38.0f};

            constexpr float catchEnd = 0.18f;
            constexpr float deflectEnd = 0.58f;

            if (t < catchEnd)
                weapon.pose = LerpPose(weapon.startPose, catchPose, EaseOutCubic(t / catchEnd));
            else if (t < deflectEnd)
                weapon.pose = LerpPose(catchPose, deflectPose, EaseOutCubic((t - catchEnd) / (deflectEnd - catchEnd)));
            else
                weapon.pose = LerpPose(deflectPose, guard, EaseInOutSine((t - deflectEnd) / (1.0f - deflectEnd)));

            if (weapon.parryAnimTimer >= weapon.parryAnimDuration)
            {
                weapon.inParryDeflect = false;
                weapon.parryAnimTimer = 0.0f;
            }
        }
        else
        {
            if (weapon.parryRaisePulse > 0.0f)
            {
                float snap = sinf(weapon.parryRaisePulse * PI);
                guard.forward += snap * 0.07f;
                guard.pitchDeg -= snap * 8.0f;
                guard.rollDeg -= snap * 6.0f;
            }
            if (weapon.blockRecoil > 0.0f)
            {
                float jolts = sinf(weapon.blockRecoil * PI * 0.5f);
                guard.forward -= jolts * 0.10f;
                guard.vertical -= jolts * 0.04f;
                guard.pitchDeg += jolts * 12.0f;
                guard.rollDeg += jolts * 12.0f;
            }

            float blend = Clamp(dt * 22.0f, 0.0f, 1.0f);
            weapon.pose = LerpPose(weapon.pose, guard, blend);
        }
    }
    else
    {
        if (weapon.comboTimer > weapon.comboResetTime)
            weapon.comboIndex = 0;

        bool comboAlive = IsMeleeWeapon(weapon) && (weapon.comboTimer <= weapon.comboResetTime && weapon.comboIndex > 0);
        float returnSpeed = comboAlive ? 8.0f : 15.0f;
        float blend = Clamp(dt * returnSpeed, 0.0f, 1.0f);

        WeaponPose rest{};
        if (weapon.activeType == WeaponType::Crossbow && weapon.isAiming)
            rest = {0.02f, -0.26f, 0.12f, 0.0f, 0.0f, 0.0f};

        weapon.pose = LerpPose(weapon.pose, rest, blend);
    }

    return shouldCheckHit;
}

void DrawWeapon(const Weapon &weapon, const Camera3D &camera)
{
    Matrix lookAt = MatrixLookAt(camera.position, camera.target, (Vector3){0.0f, 1.0f, 0.0f});
    Matrix swordRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(swordRotation);

    Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, (Vector3){0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camForward);

    float blendedForward = weapon.forwardOffset + weapon.pose.forward;
    float blendedSide = weapon.sideOffset + weapon.pose.side + weapon.bobSide;
    float blendedVertical = weapon.verticalOffset + weapon.pose.vertical + weapon.bobVertical;

    Vector3 anchorPos = camera.position;
    anchorPos = Vector3Add(anchorPos, Vector3Scale(camForward, blendedForward));
    anchorPos = Vector3Add(anchorPos, Vector3Scale(camRight, blendedSide));
    anchorPos = Vector3Add(anchorPos, Vector3Scale(camUp, blendedVertical));

    Matrix cameraRot = QuaternionToMatrix(q);
    Matrix attackPitch = MatrixRotateX(weapon.pose.pitchDeg * DEG2RAD);
    Matrix attackYaw = MatrixRotateY(weapon.pose.yawDeg * DEG2RAD);
    Matrix attackRoll = MatrixRotateZ(weapon.pose.rollDeg * DEG2RAD);
    Matrix attackRot = MatrixMultiply(MatrixMultiply(attackPitch, attackRoll), attackYaw);

    if (weapon.activeType == WeaponType::Sword)
    {
        Matrix baseRoll = MatrixRotateZ(weapon.baseRollDeg * DEG2RAD);
        Matrix basePitch = MatrixRotateX(weapon.basePitchDeg * DEG2RAD);
        Matrix baseYaw = MatrixRotateY(weapon.baseYawDeg * DEG2RAD);
        Matrix baseRot = MatrixMultiply(MatrixMultiply(baseRoll, basePitch), baseYaw);
        Matrix finalRot = MatrixMultiply(MatrixMultiply(baseRot, attackRot), cameraRot);

        Vector3 finalAxis = {1.0f, 0.0f, 0.0f};
        float finalAngleRad = 0.0f;
        QuaternionToAxisAngle(QuaternionFromMatrix(finalRot), &finalAxis, &finalAngleRad);
        DrawModelEx(weapon.model, anchorPos, finalAxis, finalAngleRad * RAD2DEG, weapon.scale, WHITE);
        return;
    }

    if (weapon.activeType == WeaponType::Battleaxe)
    {
        // Slight forward & inward idle cant for heavy battleaxe
        Matrix restTilt = MatrixMultiply(MatrixRotateZ(10.0f * DEG2RAD), MatrixRotateX(-16.0f * DEG2RAD));
        Matrix finalRot = MatrixMultiply(MatrixMultiply(restTilt, attackRot), cameraRot);

        Color wood = {96, 62, 38, 255};
        Color steel = {168, 174, 184, 255};
        Color edge = {215, 222, 232, 255};
        Color iron = {72, 74, 82, 255};

        // Long oak shaft + iron pommel + steel head collar
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.22f, 0.0f}, {0.042f, 0.72f, 0.042f}, wood);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, -0.16f, 0.0f}, {0.058f, 0.07f, 0.058f}, iron);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.50f, 0.0f}, {0.068f, 0.14f, 0.085f}, iron);
        // Main forward bearded blade + bright sharpened edge + rear spike
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.49f, -0.11f}, {0.024f, 0.26f, 0.16f}, steel);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.48f, -0.19f}, {0.014f, 0.30f, 0.045f}, edge);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.52f, 0.09f}, {0.022f, 0.08f, 0.12f}, steel);
        return;
    }

    if (weapon.activeType == WeaponType::Crossbow)
    {
        Vector3 xbowAnchor = Vector3Add(anchorPos, Vector3Scale(camUp, 0.14f));
        xbowAnchor = Vector3Add(xbowAnchor, Vector3Scale(camForward, 0.12f));
        Matrix finalRot = MatrixMultiply(attackRot, cameraRot);

        Color stock = {104, 68, 42, 255};
        Color steel = {135, 142, 154, 255};
        Color stringCol = {210, 205, 195, 255};
        Color boltCol = {190, 145, 80, 255};

        // Wooden stock & rail along -Z
        DrawWeaponPart(weapon.cubeModel, xbowAnchor, finalRot, {0.0f, 0.0f, -0.12f}, {0.065f, 0.065f, 0.52f}, stock);
        DrawWeaponPart(weapon.cubeModel, xbowAnchor, finalRot, {0.0f, 0.036f, -0.18f}, {0.04f, 0.015f, 0.42f}, steel);
        // Bow prod / steel limbs across X at front
        DrawWeaponPart(weapon.cubeModel, xbowAnchor, finalRot, {0.0f, 0.01f, -0.34f}, {0.48f, 0.028f, 0.042f}, steel);
        DrawWeaponPart(weapon.cubeModel, xbowAnchor, finalRot, {0.0f, 0.01f, -0.14f}, {0.42f, 0.008f, 0.008f}, stringCol);
        // Loaded bolt (hidden briefly right after shot)
        bool showBolt = (weapon.state != WeaponState::Attacking) || (weapon.swingTimer > weapon.swingDuration * 0.65f);
        if (showBolt)
        {
            DrawWeaponPart(weapon.cubeModel, xbowAnchor, finalRot, {0.0f, 0.048f, -0.22f}, {0.016f, 0.016f, 0.36f}, boltCol);
            DrawWeaponPart(weapon.cubeModel, xbowAnchor, finalRot, {0.0f, 0.048f, -0.41f}, {0.026f, 0.026f, 0.05f}, WHITE);
        }
        return;
    }

    // Ember Staff
    Matrix restTilt = MatrixMultiply(MatrixRotateZ(8.0f * DEG2RAD), MatrixRotateX(-14.0f * DEG2RAD));
    Matrix finalRot = MatrixMultiply(MatrixMultiply(restTilt, attackRot), cameraRot);

    Color darkWood = {64, 44, 34, 255};
    Color brass = {196, 152, 62, 255};
    float pulse = 0.90f + 0.14f * sinf(weapon.visualTime * 6.5f);

    DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.22f, 0.0f}, {0.038f, 0.78f, 0.038f}, darkWood);
    DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.56f, 0.0f}, {0.068f, 0.055f, 0.068f}, brass);
    DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {-0.045f, 0.63f, 0.0f}, {0.02f, 0.12f, 0.02f}, brass);
    DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.045f, 0.63f, 0.0f}, {0.02f, 0.12f, 0.02f}, brass);
    // Glowing ember crystal orb (drawn unlit by toggling diffuse bright amber/gold)
    DrawWeaponPart(weapon.sphereModel, anchorPos, finalRot, {0.0f, 0.67f, 0.0f},
                   {0.11f * pulse, 0.13f * pulse, 0.11f * pulse}, ORANGE);
    DrawWeaponPart(weapon.sphereModel, anchorPos, finalRot, {0.0f, 0.67f, 0.0f},
                   {0.065f * pulse, 0.075f * pulse, 0.065f * pulse}, YELLOW);
}

void UnloadWeapon(Weapon &weapon)
{
    UnloadModel(weapon.model);
    UnloadModel(weapon.cubeModel);
    UnloadModel(weapon.sphereModel);
}
