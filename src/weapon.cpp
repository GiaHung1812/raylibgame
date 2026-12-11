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
    // Ashen Longsword specs (deliberate, weighty swings; 3rd-hit Thrust & Charged Cinder Cleave shatter shields!)
    static constexpr AttackSpec SWORD_RIGHT = {0.44f, 0.14f, 0.28f, 27.0f, 2.6f, 6.2f};
    static constexpr AttackSpec SWORD_LEFT = {0.44f, 0.14f, 0.28f, 30.0f, 2.6f, 6.8f};
    static constexpr AttackSpec SWORD_THRUST = {0.54f, 0.17f, 0.32f, 54.0f, 3.3f, 11.0f};
    static constexpr AttackSpec SWORD_CLEAVE = {0.58f, 0.15f, 0.34f, 62.0f, 3.4f, 12.5f};

    // Sacred Ember Staff specs (Fireball spell — ignites targets, shatters secret walls & Wraith shroud)
    static constexpr AttackSpec STAFF_CAST = {0.60f, 0.11f, 0.21f, 46.0f, 26.0f, 8.5f};

    if (type == WeaponType::EmberStaff)
        return STAFF_CAST;

    switch (attack)
    {
    case SwordAttackType::RightSlash:
        return SWORD_RIGHT;
    case SwordAttackType::LeftSlash:
        return SWORD_LEFT;
    case SwordAttackType::Thrust:
        return SWORD_THRUST;
    case SwordAttackType::CinderCleave:
        return SWORD_CLEAVE;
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
    weapon.bloodLevel = 0.0f;
    weapon.chargeRatio = 0.0f;
    weapon.isCastingNova = false;

    weapon.bobTimer = 0.0f;
    weapon.bobVertical = 0.0f;
    weapon.bobSide = 0.0f;
}

void InitWeapon(Weapon &weapon)
{
    ResetWeapon(weapon);
    weapon.attackId = 0;
    weapon.model = LoadModel("assets/sword.glb");
    weapon.hasStaffModel = false;
    if (FileExists("assets/models/ember_staff.glb"))
    {
        weapon.staffModel = LoadModel("assets/models/ember_staff.glb");
        weapon.hasStaffModel = (weapon.staffModel.meshCount > 0);
        if (weapon.hasStaffModel)
        {
            BoundingBox bb = GetModelBoundingBox(weapon.staffModel);
            float h = fmaxf(0.001f, fmaxf(bb.max.y - bb.min.y, fmaxf(bb.max.x - bb.min.x, bb.max.z - bb.min.z)));
            weapon.staffScale = 0.92f / h;
            weapon.staffYOffset = -bb.min.y * weapon.staffScale - 0.16f;
        }
    }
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
    weapon.chargeRatio = 0.0f;
    weapon.isCastingNova = false;
    weapon.equipTimer = 0.20f;
    weapon.pose = {0.0f, 0.0f, -0.26f, -18.0f, 0.0f, 0.0f};
}

const char *GetWeaponName(WeaponType type)
{
    switch (type)
    {
    case WeaponType::Sword:
        return "Corsair's Longsword";
    case WeaponType::EmberStaff:
        return "Sacred Ember Staff";
    case WeaponType::Count:
        break;
    }
    return "Weapon";
}

bool IsMeleeWeapon(const Weapon &weapon)
{
    return weapon.activeType == WeaponType::Sword;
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

    weapon.isCastingNova = false;
    weapon.chargeRatio = 0.0f;
    weapon.startPose = weapon.pose;
    weapon.state = WeaponState::Attacking;
    weapon.swingTimer = 0.0f;
    weapon.hitTriggered = false;
    weapon.attackId++;
    return true;
}

bool StartWeaponChargedCleave(Weapon &weapon)
{
    if (!IsMeleeWeapon(weapon) || weapon.state != WeaponState::Idle)
        return false;

    weapon.currentAttack = SwordAttackType::CinderCleave;
    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;
    weapon.chargeRatio = 0.0f;
    weapon.isCastingNova = false;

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

bool StartStaffEmberNova(Weapon &weapon)
{
    if (weapon.activeType != WeaponType::EmberStaff || weapon.state != WeaponState::Idle)
        return false;

    weapon.currentAttack = SwordAttackType::RightSlash;
    weapon.comboIndex = 0;
    weapon.comboTimer = 0.0f;
    weapon.isCastingNova = true;
    weapon.swingDuration = 0.48f;
    weapon.hitWindowStart = 0.08f;
    weapon.hitWindowEnd = 0.18f;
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

    weapon.swingDuration = 0.42f;
    weapon.hitWindowStart = 0.11f;
    weapon.hitWindowEnd = 0.28f;

    weapon.inParryDeflect = false;
    weapon.parryAnimTimer = 0.0f;
    weapon.isCastingNova = false;
    weapon.chargeRatio = 0.0f;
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
    (void)aiming;
    weapon.isAiming = false;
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

void AddWeaponBlood(Weapon &weapon, float amount)
{
    weapon.bloodLevel = Clamp(weapon.bloodLevel + amount, 0.0f, 1.0f);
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
    if (weapon.activeType == WeaponType::Sword && weapon.currentAttack == SwordAttackType::CinderCleave)
        return 3;
    return 1;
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
            case SwordAttackType::CinderCleave:
            {
                const WeaponPose windup = {-0.14f, 0.14f, 0.24f, 22.0f, -24.0f, -52.0f};
                const WeaponPose finish = {0.14f, -0.96f, -0.14f, -110.0f, 78.0f, -84.0f};
                const WeaponPose settle = {0.02f, -0.82f, -0.10f, -92.0f, 58.0f, -70.0f};
                ApplySlashMotion(weapon, t, 0.18f, 0.56f, windup, finish, settle);
                break;
            }
            }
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
        if (weapon.activeType == WeaponType::Sword && weapon.chargeRatio > 0.02f)
        {
            float c = Clamp(weapon.chargeRatio, 0.0f, 1.0f);
            float tremor = (c >= 0.72f) ? (sinf(weapon.visualTime * 46.0f) * 0.008f) : 0.0f;
            rest = {-0.12f * c, 0.12f * c + tremor, 0.16f * c, 18.0f * c, -18.0f * c, -42.0f * c};
        }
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
        // Subtle crimson bloodstain sheen on sword blade
        Color bladeTint = {
            255,
            static_cast<unsigned char>(Lerp(255.0f, 168.0f, weapon.bloodLevel)),
            static_cast<unsigned char>(Lerp(255.0f, 164.0f, weapon.bloodLevel)),
            255};
        DrawModelEx(weapon.model, anchorPos, finalAxis, finalAngleRad * RAD2DEG, weapon.scale, bladeTint);
        return;
    }

    // Sacred Ember Staff (uses drop-in assets/models/ember_staff.glb if present, else lantern-staff mesh)
    Matrix restTilt = MatrixMultiply(MatrixRotateZ(8.0f * DEG2RAD), MatrixRotateX(-14.0f * DEG2RAD));
    Matrix finalRot = MatrixMultiply(MatrixMultiply(restTilt, attackRot), cameraRot);

    if (weapon.hasStaffModel)
    {
        Vector3 axis = {1.0f, 0.0f, 0.0f};
        float angleRad = 0.0f;
        QuaternionToAxisAngle(QuaternionFromMatrix(finalRot), &axis, &angleRad);
        Vector3 staffPos = Vector3Add(anchorPos, Vector3Transform({0.0f, weapon.staffYOffset, 0.0f}, finalRot));
        float s = weapon.staffScale;
        DrawModelEx(weapon.staffModel, staffPos, axis, angleRad * RAD2DEG, {s, s, s}, WHITE);
    }
    else
    {
        Color darkWood = {64, 44, 34, 255};
        Color iron = {58, 60, 68, 255};
        Color brass = {196, 152, 62, 255};
        float pulse = 0.90f + 0.14f * sinf(weapon.visualTime * 6.5f);

        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.22f, 0.0f}, {0.036f, 0.78f, 0.036f}, darkWood);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.56f, 0.0f}, {0.072f, 0.055f, 0.072f}, brass);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {-0.048f, 0.64f, 0.0f}, {0.018f, 0.14f, 0.018f}, iron);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.048f, 0.64f, 0.0f}, {0.018f, 0.14f, 0.018f}, iron);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.64f, -0.048f}, {0.018f, 0.14f, 0.018f}, iron);
        DrawWeaponPart(weapon.cubeModel, anchorPos, finalRot, {0.0f, 0.72f, 0.0f}, {0.085f, 0.025f, 0.085f}, brass);
        DrawWeaponPart(weapon.sphereModel, anchorPos, finalRot, {0.0f, 0.66f, 0.0f},
                       {0.105f * pulse, 0.125f * pulse, 0.105f * pulse}, ORANGE);
        DrawWeaponPart(weapon.sphereModel, anchorPos, finalRot, {0.0f, 0.66f, 0.0f},
                       {0.062f * pulse, 0.072f * pulse, 0.062f * pulse}, YELLOW);
    }
}

void UnloadWeapon(Weapon &weapon)
{
    UnloadModel(weapon.model);
    if (weapon.hasStaffModel)
        UnloadModel(weapon.staffModel);
    UnloadModel(weapon.cubeModel);
    UnloadModel(weapon.sphereModel);
}
