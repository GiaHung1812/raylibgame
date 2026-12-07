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

const AttackSpec &GetAttackSpec(SwordAttackType attack)
{
    static constexpr AttackSpec RIGHT_SLASH = {0.34f, 0.11f, 0.22f, 25.0f, 2.5f, 6.0f};
    static constexpr AttackSpec LEFT_SLASH = {0.34f, 0.11f, 0.22f, 28.0f, 2.5f, 6.5f};
    static constexpr AttackSpec THRUST = {0.42f, 0.13f, 0.25f, 50.0f, 3.2f, 10.5f};

    switch (attack)
    {
    case SwordAttackType::RightSlash:
        return RIGHT_SLASH;
    case SwordAttackType::LeftSlash:
        return LEFT_SLASH;
    case SwordAttackType::Thrust:
        return THRUST;
    }
    return RIGHT_SLASH;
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

// Smoothly interpolates: startPose -> cocked windup -> true cutting-plane slash -> follow-through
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

        // Extend arm forward through the middle of the cut so the tip sweeps in a real arc
        float arc = sinf(u * PI);
        weapon.pose.forward += arc * 0.18f;
    }
    else
    {
        float p = EaseInOutSine((t - slashEnd) / (1.0f - slashEnd));
        weapon.pose = LerpPose(finish, settle, p);
    }
}

void UpdateRightSlashMotion(Weapon &weapon, float t)
{
    // Exact right-side mirror of LeftSlash (matching screen-space X and blade arc)
    const WeaponPose windup = {-0.08f, -0.02f, 0.22f, 16.0f, -8.0f, -36.0f};
    const WeaponPose finish = {0.02f, -0.84f, -0.16f, -102.0f, 62.0f, -68.0f};
    const WeaponPose settle = {-0.02f, -0.78f, -0.12f, -92.0f, 54.0f, -64.0f};
    ApplySlashMotion(weapon, t, 0.22f, 0.60f, windup, finish, settle);
}

void UpdateLeftSlashMotion(Weapon &weapon, float t)
{
    // True reverse diagonal cutting plane (constant Roll = +55 deg):
    // Blade cocks upper-left -> slices straight forward through crosshair -> finishes lower-right
    const WeaponPose windup = {-0.08f, -0.58f, 0.22f, 15.0f, 12.0f, 55.0f};
    const WeaponPose finish = {0.02f, 0.24f, -0.16f, -140.0f, -24.0f, 55.0f};
    const WeaponPose settle = {-0.02f, 0.18f, -0.12f, -125.0f, -20.0f, 55.0f};
    ApplySlashMotion(weapon, t, 0.22f, 0.60f, windup, finish, settle);
}

void UpdateThrustMotion(Weapon &weapon, float t)
{
    // Attack 3: align blade dead-straight along crosshair (R=0, U=0, Fwd=1) -> drive straight forward -> retract
    const WeaponPose chamber = {-0.16f, -0.16f, 0.20f, -73.0f, 9.0f, -10.0f};
    const WeaponPose extended = {0.46f, -0.22f, 0.26f, -73.0f, 9.0f, -10.0f};
    const WeaponPose holdPose = {0.40f, -0.21f, 0.25f, -73.0f, 9.0f, -10.0f};
    const WeaponPose rest{};

    constexpr float chamberEnd = 0.26f;
    constexpr float thrustEnd = 0.54f;
    constexpr float holdEnd = 0.68f;

    if (t < chamberEnd)
    {
        float p = EaseInOutSine(t / chamberEnd);
        weapon.pose = LerpPose(weapon.startPose, chamber, p);
    }
    else if (t < thrustEnd)
    {
        float p = EaseOutCubic((t - chamberEnd) / (thrustEnd - chamberEnd));
        weapon.pose = LerpPose(chamber, extended, p);
    }
    else if (t < holdEnd)
    {
        float p = (t - thrustEnd) / (holdEnd - thrustEnd);
        weapon.pose = LerpPose(extended, holdPose, p);
    }
    else
    {
        float p = EaseInOutSine((t - holdEnd) / (1.0f - holdEnd));
        weapon.pose = LerpPose(holdPose, rest, p);
    }
}

void UpdateWeaponBobbing(Weapon &weapon, bool isMoving, bool isSprinting, float dt)
{
    if (isMoving && weapon.state != WeaponState::Blocking)
    {
        float freq = isSprinting ? 13.0f : 10.0f;
        float ampScale = isSprinting ? 1.35f : 1.0f;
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
} // namespace

void ResetWeapon(Weapon &weapon)
{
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
    weapon.swingDuration = 0.32f;
    weapon.hitWindowStart = 0.09f;
    weapon.hitWindowEnd = 0.19f;
    weapon.hitTriggered = false;

    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;
    weapon.blockRecoil = 0.0f;
    weapon.parryRaisePulse = 0.0f;
    weapon.parryAnimTimer = 0.0f;
    weapon.inParryDeflect = false;

    weapon.bobTimer = 0.0f;
    weapon.bobVertical = 0.0f;
    weapon.bobSide = 0.0f;
}

void InitWeapon(Weapon &weapon)
{
    ResetWeapon(weapon);
    weapon.attackId = 0;
    weapon.model = LoadModel("assets/sword.glb");
}

bool StartWeaponSwing(Weapon &weapon)
{
    if (weapon.state != WeaponState::Idle)
        return false;

    weapon.currentAttack = GetComboAttack(weapon.comboIndex);
    weapon.comboIndex = (weapon.comboIndex + 1) % 3;
    weapon.comboTimer = 0.0f;

    const AttackSpec &spec = GetAttackSpec(weapon.currentAttack);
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
    // Instant counter-thrust straight out of a successful parry
    weapon.currentAttack = SwordAttackType::Thrust;
    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;

    const AttackSpec &spec = GetAttackSpec(SwordAttackType::Thrust);
    weapon.swingDuration = 0.34f; // Snappier riposte speed
    weapon.hitWindowStart = 0.08f;
    weapon.hitWindowEnd = 0.20f;
    (void)spec;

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
    if (weapon.state == WeaponState::Idle || weapon.state == WeaponState::Blocking)
        return true;

    // Allow canceling late swing recovery into guard for crisp defensive timing
    float t = (weapon.swingDuration > 0.0f) ? (weapon.swingTimer / weapon.swingDuration) : 1.0f;
    return t >= 0.72f;
}

void SetWeaponBlocking(Weapon &weapon, bool blocking)
{
    if (blocking)
    {
        if (weapon.state != WeaponState::Blocking && CanStartWeaponBlock(weapon))
        {
            weapon.state = WeaponState::Blocking;
            weapon.swingTimer = 0.0f;
            weapon.comboIndex = 0;
            weapon.parryRaisePulse = 1.0f; // Crisp active-parry flick when raising guard
        }
    }
    else if (weapon.state == WeaponState::Blocking)
    {
        weapon.state = WeaponState::Idle;
        weapon.inParryDeflect = false;
        weapon.parryAnimTimer = 0.0f;
    }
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
    return GetAttackSpec(weapon.currentAttack).damage;
}

float GetWeaponRange(const Weapon &weapon)
{
    return GetAttackSpec(weapon.currentAttack).range;
}

float GetWeaponKnockback(const Weapon &weapon)
{
    return GetAttackSpec(weapon.currentAttack).knockback;
}

bool UpdateWeapon(Weapon &weapon, bool isMoving, bool isSprinting, float dt)
{
    UpdateWeaponBobbing(weapon, isMoving, isSprinting, dt);

    if (weapon.blockRecoil > 0.0f)
        weapon.blockRecoil = fmaxf(0.0f, weapon.blockRecoil - dt * 6.5f);
    if (weapon.parryRaisePulse > 0.0f)
        weapon.parryRaisePulse = fmaxf(0.0f, weapon.parryRaisePulse - dt * 6.0f);

    bool shouldCheckHit = false;
    weapon.comboTimer += dt;

    if (weapon.state == WeaponState::Attacking)
    {
        weapon.swingTimer += dt;
        float t = Clamp(weapon.swingTimer / weapon.swingDuration, 0.0f, 1.0f);

        switch (weapon.currentAttack)
        {
        case SwordAttackType::RightSlash:
            UpdateRightSlashMotion(weapon, t);
            break;
        case SwordAttackType::LeftSlash:
            UpdateLeftSlashMotion(weapon, t);
            break;
        case SwordAttackType::Thrust:
            UpdateThrustMotion(weapon, t);
            break;
        }

        // Trigger hit detection once inside active strike window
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
        // Solid diagonal high guard across front-left (blade R=-0.80, U=+0.55, Fwd=+0.24)
        WeaponPose guard = {0.06f, -0.16f, 0.16f, -12.0f, 18.0f, 62.0f};

        if (weapon.inParryDeflect)
        {
            // 3-phase realistic steel deflection: Catch impact -> Whip outward right -> Recover
            weapon.parryAnimTimer += dt;
            float t = Clamp(weapon.parryAnimTimer / weapon.parryAnimDuration, 0.0f, 1.0f);

            const WeaponPose catchPose = {-0.02f, -0.22f, 0.12f, -4.0f, 24.0f, 76.0f};
            const WeaponPose deflectPose = {0.22f, 0.14f, 0.20f, -42.0f, -26.0f, -38.0f};

            constexpr float catchEnd = 0.18f;
            constexpr float deflectEnd = 0.58f;

            if (t < catchEnd)
            {
                float p = EaseOutCubic(t / catchEnd);
                weapon.pose = LerpPose(weapon.startPose, catchPose, p);
            }
            else if (t < deflectEnd)
            {
                float p = EaseOutCubic((t - catchEnd) / (deflectEnd - catchEnd));
                weapon.pose = LerpPose(catchPose, deflectPose, p);
            }
            else
            {
                float p = EaseInOutSine((t - deflectEnd) / (1.0f - deflectEnd));
                weapon.pose = LerpPose(deflectPose, guard, p);
            }

            if (weapon.parryAnimTimer >= weapon.parryAnimDuration)
            {
                weapon.inParryDeflect = false;
                weapon.parryAnimTimer = 0.0f;
            }
        }
        else
        {
            // Crisp forward wrist-check during initial parry window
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

        bool comboAlive = (weapon.comboTimer <= weapon.comboResetTime && weapon.comboIndex > 0);
        float returnSpeed = comboAlive ? 8.0f : 15.0f;
        float blend = Clamp(dt * returnSpeed, 0.0f, 1.0f);
        WeaponPose rest{};
        weapon.pose = LerpPose(weapon.pose, rest, blend);
    }

    return shouldCheckHit;
}

void DrawWeapon(const Weapon &weapon, const Camera3D &camera)
{
    // Camera basis and view rotation inversion
    Matrix lookAt = MatrixLookAt(camera.position, camera.target, (Vector3){0.0f, 1.0f, 0.0f});
    Matrix swordRotation = MatrixInvert(lookAt);
    Quaternion q = QuaternionFromMatrix(swordRotation);

    Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, (Vector3){0.0f, 1.0f, 0.0f}));
    Vector3 camUp = Vector3CrossProduct(camRight, camForward);

    // Composite offset position in view-space
    float blendedForward = weapon.forwardOffset + weapon.pose.forward;
    float blendedSide = weapon.sideOffset + weapon.pose.side + weapon.bobSide;
    float blendedVertical = weapon.verticalOffset + weapon.pose.vertical + weapon.bobVertical;

    Vector3 swordPos = camera.position;
    swordPos = Vector3Add(swordPos, Vector3Scale(camForward, blendedForward));
    swordPos = Vector3Add(swordPos, Vector3Scale(camRight, blendedSide));
    swordPos = Vector3Add(swordPos, Vector3Scale(camUp, blendedVertical));

    // Apply rest pose to GLB model, then attack/guard pose in view space, then transform to world space
    Matrix cameraRot = QuaternionToMatrix(q);
    Matrix baseRoll = MatrixRotateZ(weapon.baseRollDeg * DEG2RAD);
    Matrix basePitch = MatrixRotateX(weapon.basePitchDeg * DEG2RAD);
    Matrix baseYaw = MatrixRotateY(weapon.baseYawDeg * DEG2RAD);
    Matrix baseRot = MatrixMultiply(MatrixMultiply(baseRoll, basePitch), baseYaw);

    Matrix attackPitch = MatrixRotateX(weapon.pose.pitchDeg * DEG2RAD);
    Matrix attackYaw = MatrixRotateY(weapon.pose.yawDeg * DEG2RAD);
    Matrix attackRoll = MatrixRotateZ(weapon.pose.rollDeg * DEG2RAD);
    Matrix attackRot = MatrixMultiply(MatrixMultiply(attackPitch, attackRoll), attackYaw);

    Matrix finalRot = MatrixMultiply(MatrixMultiply(baseRot, attackRot), cameraRot);

    Vector3 finalAxis = {1.0f, 0.0f, 0.0f};
    float finalAngleRad = 0.0f;
    QuaternionToAxisAngle(QuaternionFromMatrix(finalRot), &finalAxis, &finalAngleRad);

    DrawModelEx(weapon.model, swordPos, finalAxis, finalAngleRad * RAD2DEG, weapon.scale, WHITE);
}

void UnloadWeapon(Weapon &weapon)
{
    UnloadModel(weapon.model);
}
