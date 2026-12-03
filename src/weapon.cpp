#include "weapon.h"
#include <raymath.h>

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

    weapon.swingTimer = 0.0f;
    weapon.swingDuration = 0.35f;
    weapon.swingOffset = 0.0f;
    weapon.horizontalSwingOffset = 0.0f;
    weapon.verticalSwingOffset = 0.0f;

    weapon.attackForwardOffset = 0.0f;
    weapon.attackSideOffset = 0.0f;
    weapon.attackVerticalOffset = 0.0f;
    weapon.attackPitchDeg = 0.0f;
    weapon.attackYawDeg = 0.0f;
    weapon.attackRollDeg = 0.0f;

    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;
    weapon.bobTimer = 0.0f;
    weapon.bobVertical = 0.0f;
    weapon.bobSide = 0.0f;

    weapon.hitTriggered = false;
}

void InitWeapon(Weapon &weapon)
{
    ResetWeapon(weapon);
    weapon.attackId = 0;
    weapon.model = LoadModel("assets/sword.glb");
}

static SwordAttackType GetComboAttack(int comboIndex)
{
    switch (comboIndex)
    {
    case 0:
        return SwordAttackType::RightSlash;
    case 1:
        return SwordAttackType::LeftSlash;
    case 2:
        return SwordAttackType::HeavySlash;
    default:
        return SwordAttackType::RightSlash;
    }
}

void StartWeaponSwing(Weapon &weapon)
{
    if (weapon.state != WeaponState::Idle)
        return;

    weapon.currentAttack = GetComboAttack(weapon.comboIndex);
    weapon.comboIndex = (weapon.comboIndex + 1) % 3;
    weapon.comboTimer = 0.0f;

    weapon.state = WeaponState::Attacking;
    weapon.swingTimer = 0.0f;
    weapon.hitTriggered = false;
    weapon.attackId++;
}

float GetWeaponDamage(const Weapon &weapon)
{
    switch (weapon.currentAttack)
    {
    case SwordAttackType::RightSlash:
        return 25.0f;
    case SwordAttackType::LeftSlash:
        return 25.0f;
    case SwordAttackType::HeavySlash:
        return 50.0f;
    }
    return 25.0f;
}

static void UpdateWeaponBobbing(Weapon &weapon, bool isMoving, float dt)
{
    if (isMoving)
    {
        weapon.bobTimer += dt * 10.0f;
        weapon.bobVertical = sinf(weapon.bobTimer) * 0.015f;
        weapon.bobSide = sinf(weapon.bobTimer * 0.5f) * 0.012f;
        return;
    }

    weapon.bobTimer = 0.0f;
    weapon.bobVertical = Lerp(weapon.bobVertical, 0.0f, dt * 8.0f);
    weapon.bobSide = Lerp(weapon.bobSide, 0.0f, dt * 8.0f);
}

struct SlashPose
{
    float forward;
    float side;
    float vertical;
    float pitchDeg;
    float yawDeg;
    float rollDeg;
};

// Interpolate smoothly: Rest(0) -> Windup corner -> Fast diagonal slash -> Follow-through
static void ApplySlashMotion(Weapon &weapon, float t, float windupEnd, float slashEnd,
                             const SlashPose &windup, const SlashPose &endPose)
{
    float forward = 0.0f;
    float side = 0.0f;
    float vertical = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;

    if (t < windupEnd)
    {
        float p = sinf((t / windupEnd) * PI * 0.5f);
        forward = windup.forward * p;
        side = windup.side * p;
        vertical = windup.vertical * p;
        pitch = windup.pitchDeg * p;
        yaw = windup.yawDeg * p;
        roll = windup.rollDeg * p;
    }
    else if (t < slashEnd)
    {
        float p = sinf(((t - windupEnd) / (slashEnd - windupEnd)) * PI * 0.5f);
        forward = Lerp(windup.forward, endPose.forward, p) + sinf(p * PI) * 0.12f;
        side = Lerp(windup.side, endPose.side, p);
        vertical = Lerp(windup.vertical, endPose.vertical, p);
        pitch = Lerp(windup.pitchDeg, endPose.pitchDeg, p);
        yaw = Lerp(windup.yawDeg, endPose.yawDeg, p);
        roll = Lerp(windup.rollDeg, endPose.rollDeg, p);
    }
    else
    {
        float p = (t - slashEnd) / (1.0f - slashEnd);
        float settle = 1.0f - 0.12f * p;
        forward = endPose.forward * settle;
        side = endPose.side * settle;
        vertical = endPose.vertical * settle;
        pitch = endPose.pitchDeg * settle;
        yaw = endPose.yawDeg * settle;
        roll = endPose.rollDeg * settle;
    }

    weapon.swingOffset = forward;
    weapon.horizontalSwingOffset = side;
    weapon.verticalSwingOffset = vertical;
    weapon.attackForwardOffset = 0.0f;
    weapon.attackSideOffset = 0.0f;
    weapon.attackVerticalOffset = 0.0f;
    weapon.attackPitchDeg = pitch;
    weapon.attackYawDeg = yaw;
    weapon.attackRollDeg = roll;
}

static void UpdateRightSlashMotion(Weapon &weapon, float t)
{
    // Diagonal slash: upper-right corner -> lower-left corner across crosshair
    const SlashPose windup = {-0.04f, 0.22f, 0.42f, 12.0f, -22.0f, -38.0f};
    const SlashPose finish = {0.10f, -0.58f, -0.14f, -34.0f, 48.0f, 65.0f};
    ApplySlashMotion(weapon, t, 0.20f, 0.58f, windup, finish);
}

static void UpdateLeftSlashMotion(Weapon &weapon, float t)
{
    // Reverse diagonal slash: upper-left corner -> lower-right corner across crosshair
    const SlashPose windup = {-0.04f, -0.68f, 0.38f, 10.0f, 34.0f, 54.0f};
    const SlashPose finish = {0.10f, 0.22f, -0.16f, -32.0f, -38.0f, -55.0f};
    ApplySlashMotion(weapon, t, 0.20f, 0.58f, windup, finish);
}

static void UpdateHeavySlashMotion(Weapon &weapon, float t)
{
    // High overhead diagonal cleave finishing heavy combo
    const SlashPose windup = {-0.06f, -0.05f, 0.52f, 22.0f, -8.0f, -16.0f};
    const SlashPose finish = {0.16f, -0.44f, -0.22f, -52.0f, 26.0f, 38.0f};
    ApplySlashMotion(weapon, t, 0.25f, 0.62f, windup, finish);
}

bool UpdateWeapon(Weapon &weapon, bool isMoving, float dt)
{
    UpdateWeaponBobbing(weapon, isMoving, dt);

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
        case SwordAttackType::HeavySlash:
            UpdateHeavySlashMotion(weapon, t);
            break;
        }

        // Trigger hit detection once inside active swing window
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
    else
    {
        if (weapon.comboTimer > weapon.comboResetTime)
            weapon.comboIndex = 0;

        // Smooth return to idle pose
        bool comboAlive = (weapon.comboTimer <= weapon.comboResetTime && weapon.comboIndex > 0);
        float returnSpeed = comboAlive ? 10.0f : 18.0f;

        weapon.swingOffset = Lerp(weapon.swingOffset, 0.0f, dt * returnSpeed);
        weapon.verticalSwingOffset = Lerp(weapon.verticalSwingOffset, 0.0f, dt * returnSpeed);
        weapon.horizontalSwingOffset = Lerp(weapon.horizontalSwingOffset, 0.0f, dt * returnSpeed);
        weapon.attackForwardOffset = Lerp(weapon.attackForwardOffset, 0.0f, dt * returnSpeed);
        weapon.attackSideOffset = Lerp(weapon.attackSideOffset, 0.0f, dt * returnSpeed);
        weapon.attackVerticalOffset = Lerp(weapon.attackVerticalOffset, 0.0f, dt * returnSpeed);
        weapon.attackPitchDeg = Lerp(weapon.attackPitchDeg, 0.0f, dt * returnSpeed);
        weapon.attackYawDeg = Lerp(weapon.attackYawDeg, 0.0f, dt * returnSpeed);
        weapon.attackRollDeg = Lerp(weapon.attackRollDeg, 0.0f, dt * returnSpeed);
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
    float blendedForward = weapon.forwardOffset + weapon.swingOffset + weapon.attackForwardOffset;
    float blendedSide = weapon.sideOffset + weapon.horizontalSwingOffset + weapon.attackSideOffset + weapon.bobSide;
    float blendedVertical = weapon.verticalOffset + weapon.verticalSwingOffset + weapon.attackVerticalOffset + weapon.bobVertical;

    Vector3 swordPos = camera.position;
    swordPos = Vector3Add(swordPos, Vector3Scale(camForward, blendedForward));
    swordPos = Vector3Add(swordPos, Vector3Scale(camRight, blendedSide));
    swordPos = Vector3Add(swordPos, Vector3Scale(camUp, blendedVertical));

    // Apply rest pose to GLB model, then slash in view space, then transform to camera world space
    Matrix cameraRot = QuaternionToMatrix(q);
    Matrix baseRoll = MatrixRotateZ(weapon.baseRollDeg * DEG2RAD);
    Matrix basePitch = MatrixRotateX(weapon.basePitchDeg * DEG2RAD);
    Matrix baseYaw = MatrixRotateY(weapon.baseYawDeg * DEG2RAD);
    Matrix baseRot = MatrixMultiply(MatrixMultiply(baseRoll, basePitch), baseYaw);

    Matrix attackPitch = MatrixRotateX(weapon.attackPitchDeg * DEG2RAD);
    Matrix attackYaw = MatrixRotateY(weapon.attackYawDeg * DEG2RAD);
    Matrix attackRoll = MatrixRotateZ(weapon.attackRollDeg * DEG2RAD);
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
