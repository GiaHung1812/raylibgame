#include "projectile.h"
#include "player.h"
#include "world.h"
#include <raymath.h>
#include <cmath>

void SpawnProjectile(std::vector<Projectile> &projectiles, ProjectileKind kind,
                     Vector3 origin, Vector3 direction, float damage, float knockback,
                     int attackId, bool fromEnemy, float splashScale)
{
    Projectile p{};
    p.kind = kind;
    p.position = origin;
    Vector3 dir = (Vector3LengthSqr(direction) > 0.0001f) ? Vector3Normalize(direction) : Vector3{0.0f, 0.0f, -1.0f};

    if (kind == ProjectileKind::Bolt)
    {
        p.velocity = Vector3Scale(dir, 22.0f);
        p.splashRadius = 0.0f;
        p.life = 2.6f;
    }
    else if (kind == ProjectileKind::DarkOrb)
    {
        p.velocity = Vector3Scale(dir, 9.5f);
        p.splashRadius = 0.0f;
        p.life = 4.0f;
    }
    else
    {
        p.velocity = Vector3Scale(dir, 13.5f);
        p.splashRadius = 2.6f * fmaxf(0.5f, splashScale);
        p.life = 3.0f;
    }

    p.damage = damage;
    p.knockback = knockback;
    p.attackId = attackId;
    p.fromEnemy = fromEnemy;
    p.alive = true;
    projectiles.push_back(p);
}

ProjectileEvents UpdateProjectiles(std::vector<Projectile> &projectiles, World &world, Player &player,
                                   bool isNight, bool isRainingOutdoors, float dt,
                                   int remainingTideAnchors)
{
    ProjectileEvents events{};

    auto igniteNearbyBraziers = [&](Vector3 impactPos, float radius)
    {
        if (isRainingOutdoors)
            return;
        float rSq = radius * radius;
        for (auto &brazier : world.braziers)
        {
            if (brazier.isLit)
                continue;
            float dx = brazier.position.x - impactPos.x;
            float dz = brazier.position.z - impactPos.z;
            if (dx * dx + dz * dz <= rSq)
            {
                brazier.isLit = true;
                brazier.flameStrength = 1.0f;
                events.brazierIgnited = true;
                events.brazierPos = brazier.position;
            }
        }
    };

    for (auto &p : projectiles)
    {
        if (!p.alive)
            continue;

        p.life -= dt;
        if (p.life <= 0.0f)
        {
            p.alive = false;
            continue;
        }

        if (p.kind == ProjectileKind::Bolt)
            p.velocity.y -= 3.8f * dt;

        Vector3 step = Vector3Scale(p.velocity, dt);
        float stepLen = Vector3Length(step);
        if (stepLen <= 0.0001f)
            continue;

        Vector3 rayDir = Vector3Scale(step, 1.0f / stepLen);
        Ray moveRay = {p.position, rayDir};

        RayCollision wallHit = RaycastWorld(moveRay, stepLen, world.obstacles);
        float maxDist = wallHit.hit ? wallHit.distance : stepLen;
        Vector3 nextPos = Vector3Add(p.position, step);
        float floorY = GetWorldGroundHeight(world, nextPos.x, nextPos.z);
        bool hitFloor = (nextPos.y <= floorY + 0.05f);

        // Enemy-fired projectile (Boss DarkOrb) checks collision against Player
        if (p.fromEnemy)
        {
            AABB pBox = GetPlayerAABB(player);
            pBox.min.x -= 0.16f;
            pBox.min.z -= 0.16f;
            pBox.max.x += 0.16f;
            pBox.max.z += 0.16f;

            RayCollision pHit = GetRayCollisionBox(moveRay, {pBox.min, pBox.max});
            if (pHit.hit && pHit.distance >= 0.0f && pHit.distance <= maxDist)
            {
                DamageResult res = DamagePlayer(player, p.damage, p.position);
                events.eventPos = pHit.point;
                if (res == DamageResult::Parried)
                {
                    // PARRY REFLECT! Send the Dark Orb blazing back at enemies as a supercharged Fireball!
                    p.fromEnemy = false;
                    p.kind = ProjectileKind::Fireball;
                    p.velocity = Vector3Scale(p.velocity, -1.85f);
                    p.damage *= 2.4f;
                    p.knockback = 12.0f;
                    p.splashRadius = 2.6f;
                    p.life = 3.0f;
                    p.attackId = -1;
                    events.playerParried = true;
                }
                else
                {
                    p.alive = false;
                    if (res == DamageResult::Blocked)
                        events.playerBlocked = true;
                    else if (res == DamageResult::Hit)
                        events.playerHit = true;
                }
                continue;
            }

            if (wallHit.hit || hitFloor)
            {
                p.alive = false;
                events.hitWall = true;
                events.eventPos = wallHit.hit ? wallHit.point : Vector3{nextPos.x, floorY + 0.05f, nextPos.z};
            }
            else
            {
                p.position = nextPos;
            }
            continue;
        }

        // Player-fired projectile checks collision against Enemies
        Enemy *hitEnemy = nullptr;
        RayCollision bestEnemyHit{};
        for (auto &enemy : world.enemies)
        {
            if (enemy.state == EnemyState::Dead)
                continue;
            AABB box = GetEnemyAABB(enemy);
            box.min.x -= 0.12f;
            box.min.z -= 0.12f;
            box.max.x += 0.12f;
            box.max.z += 0.12f;

            RayCollision hit = GetRayCollisionBox(moveRay, {box.min, box.max});
            if (hit.hit && hit.distance >= 0.0f && hit.distance <= maxDist &&
                (!hitEnemy || hit.distance < bestEnemyHit.distance))
            {
                hitEnemy = &enemy;
                bestEnemyHit = hit;
            }
        }

        bool hitAnchor = false;
        RayCollision bestAnchorHit{};
        if (p.kind == ProjectileKind::Fireball)
        {
            for (const auto &ta : world.tideAnchors)
            {
                if (ta.destroyed)
                    continue;
                BoundingBox aBox = {
                    {ta.position.x - 1.0f, ta.position.y, ta.position.z - 1.0f},
                    {ta.position.x + 1.0f, ta.position.y + 4.4f, ta.position.z + 1.0f}};
                RayCollision hit = GetRayCollisionBox(moveRay, aBox);
                if (hit.hit && hit.distance >= 0.0f && hit.distance <= maxDist &&
                    (!hitAnchor || hit.distance < bestAnchorHit.distance))
                {
                    hitAnchor = true;
                    bestAnchorHit = hit;
                }
            }
        }

        if (p.kind == ProjectileKind::Fireball)
        {
            igniteNearbyBraziers(nextPos, 1.35f);
            Vector3 litPos{};
            if (TriggerFireballTargetRadius(world, nextPos, 0.95f, litPos))
            {
                events.targetIgnited = true;
                events.targetPos = litPos;
            }
        }

        bool hitBarrel = false;
        RayCollision bestBarrelHit{};
        if (p.kind == ProjectileKind::Fireball)
        {
            for (const auto &bp : world.breakables)
            {
                if (bp.isBroken || !bp.isExplosive)
                    continue;
                BoundingBox bBox = {
                    {bp.position.x - 0.55f, bp.position.y, bp.position.z - 0.55f},
                    {bp.position.x + 0.55f, bp.position.y + 1.25f, bp.position.z + 0.55f}};
                RayCollision hit = GetRayCollisionBox(moveRay, bBox);
                if (hit.hit && hit.distance >= 0.0f && hit.distance <= maxDist &&
                    (!hitBarrel || hit.distance < bestBarrelHit.distance))
                {
                    hitBarrel = true;
                    bestBarrelHit = hit;
                }
            }
        }

        if (hitEnemy != nullptr || hitAnchor || hitBarrel || wallHit.hit || hitFloor)
        {
            Vector3 impactPos = hitEnemy
                                    ? bestEnemyHit.point
                                    : (hitAnchor ? bestAnchorHit.point
                                                 : (hitBarrel ? bestBarrelHit.point
                                                              : (wallHit.hit ? wallHit.point : Vector3{nextPos.x, floorY + 0.05f, nextPos.z})));
            p.alive = false;

            if (p.kind == ProjectileKind::Fireball)
            {
                events.fireballBurst = true;
                events.eventPos = impactPos;
                igniteNearbyBraziers(impactPos, p.splashRadius);

                // Detonate any Explosive Oil Barrel inside the fireball blast radius!
                for (auto &bp : world.breakables)
                {
                    if (bp.isBroken || !bp.isExplosive)
                        continue;
                    if (Vector3Distance(bp.position, impactPos) <= p.splashRadius + 0.85f)
                    {
                        bp.isBroken = true;
                        events.barrelDetonated = true;
                        events.barrelPos = bp.position;
                        break;
                    }
                }

                Vector3 litTargetPos{};
                if (TriggerFireballTargetRadius(world, impactPos, p.splashRadius, litTargetPos))
                {
                    events.targetIgnited = true;
                    events.targetPos = litTargetPos;
                }

                Vector3 destroyedAnchorPos{};
                if (DamageTideAnchorRadius(world, impactPos, p.splashRadius * 1.15f, p.damage * 1.25f, destroyedAnchorPos))
                {
                    events.anchorDestroyed = true;
                    events.anchorPos = destroyedAnchorPos;
                }
                else if (hitAnchor)
                {
                    events.anchorHit = true;
                    events.anchorPos = impactPos;
                }

                Vector3 brokenPos{};
                if (DamageSecretWallRadius(world, impactPos, p.splashRadius * 0.75f, 2, brokenPos))
                {
                    events.secretBroken = true;
                    events.secretPos = brokenPos;
                }

                float rSq = p.splashRadius * p.splashRadius;
                for (auto &enemy : world.enemies)
                {
                    if (enemy.state == EnemyState::Dead)
                        continue;
                    Vector3 enemyCenter = {enemy.position.x, enemy.position.y + enemy.height * 0.5f, enemy.position.z};
                    float dSq = Vector3DistanceSqr(enemyCenter, impactPos);
                    if (&enemy == hitEnemy || dSq <= rSq)
                    {
                        float dmg = p.damage;
                        if (&enemy != hitEnemy)
                        {
                            float atten = 1.0f - Clamp(sqrtf(dSq) / p.splashRadius, 0.0f, 1.0f);
                            dmg *= (0.45f + 0.55f * atten);
                        }
                        if (isNight)
                            dmg *= 1.25f;
                        if (IsRelicEquipped(player, RelicId::CinderSigil))
                            dmg *= 1.25f;
                        if (enemy.type == EnemyType::Boss && remainingTideAnchors > 0)
                        {
                            dmg *= (1.0f - 0.20f * static_cast<float>(remainingTideAnchors));
                        }

                        bool lit = IsPointInBrazierLight(world, enemy.position);
                        bool wasElite = enemy.isElite;
                        bool wasMiniBoss = enemy.isMiniBoss;
                        int mbId = enemy.miniBossId;
                        EnemyType eType = enemy.type;
                        float actualDmg = 0.0f;
                        if (DamageEnemy(enemy, dmg, p.attackId, impactPos, p.knockback, lit, true, &actualDmg))
                        {
                            bool killed = (enemy.state == EnemyState::Dead);
                            events.hitEnemy = true;
                            events.enemyHits.push_back({enemyCenter, actualDmg, eType, false,
                                                        eType == EnemyType::ShadowWraith, killed, wasElite,
                                                        wasMiniBoss, mbId});
                            if (killed)
                                DropEnemyLoot(world.pickups, enemy);
                        }
                    }
                }
            }
            else
            {
                if (hitEnemy != nullptr)
                {
                    float dmg = p.damage;
                    bool lit = IsPointInBrazierLight(world, hitEnemy->position);
                    if (isNight && lit)
                        dmg *= 1.25f;

                    // Crossbow headshot bonus (skill shot to upper 28% of body deals 1.75x CRIT!)
                    bool headshot = (impactPos.y >= hitEnemy->position.y + hitEnemy->height * 0.72f);
                    if (headshot)
                        dmg *= 1.75f;

                    bool wasElite = hitEnemy->isElite;
                    EnemyType eType = hitEnemy->type;
                    float actualDmg = 0.0f;
                    if (DamageEnemy(*hitEnemy, dmg, p.attackId, p.position, p.knockback, lit, false, &actualDmg))
                    {
                        bool killed = (hitEnemy->state == EnemyState::Dead);
                        events.hitEnemy = true;
                        events.eventPos = impactPos;
                        events.enemyHits.push_back({impactPos, actualDmg, eType, headshot,
                                                    (eType == EnemyType::ShadowWraith && lit), killed, wasElite});
                        if (killed)
                            DropEnemyLoot(world.pickups, *hitEnemy);
                    }
                }
                else
                {
                    events.hitWall = true;
                    events.eventPos = impactPos;
                }
            }
        }
        else
        {
            p.position = nextPos;
        }
    }

    size_t write = 0;
    for (size_t i = 0; i < projectiles.size(); ++i)
    {
        if (projectiles[i].alive)
            projectiles[write++] = projectiles[i];
    }
    projectiles.resize(write);
    return events;
}

void DrawProjectiles3D(const std::vector<Projectile> &projectiles, float timeSec)
{
    for (const auto &p : projectiles)
    {
        if (!p.alive)
            continue;

        if (p.kind == ProjectileKind::Bolt)
        {
            Vector3 dir = Vector3Normalize(p.velocity);
            Vector3 tail = Vector3Subtract(p.position, Vector3Scale(dir, 0.42f));
            DrawLine3D(tail, p.position, Color{220, 185, 120, 255});
            DrawCube(p.position, 0.045f, 0.045f, 0.045f, LIGHTGRAY);
        }
        else if (p.kind == ProjectileKind::DarkOrb)
        {
            float pulse = 0.88f + 0.18f * sinf(timeSec * 16.0f);
            Vector3 dir = Vector3Normalize(p.velocity);
            Vector3 trail = Vector3Subtract(p.position, Vector3Scale(dir, 0.25f));
            DrawSphere(trail, 0.14f * pulse, Fade(PURPLE, 0.55f));
            DrawSphere(p.position, 0.20f * pulse, Fade(Color{220, 25, 95, 255}, 0.88f));
            DrawSphere(p.position, 0.10f * pulse, WHITE);
        }
        else
        {
            float pulse = 0.90f + 0.16f * sinf(timeSec * 18.0f);
            Vector3 dir = Vector3Normalize(p.velocity);
            Vector3 trail = Vector3Subtract(p.position, Vector3Scale(dir, 0.24f));
            DrawSphere(trail, 0.11f * pulse, Fade(RED, 0.55f));
            DrawSphere(p.position, 0.16f * pulse, Fade(ORANGE, 0.88f));
            DrawSphere(p.position, 0.09f * pulse, YELLOW);
        }
    }
}
