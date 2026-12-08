#include "projectile.h"
#include "world.h"
#include <raymath.h>
#include <cmath>

void SpawnProjectile(std::vector<Projectile> &projectiles, ProjectileKind kind,
                     Vector3 origin, Vector3 direction, float damage, float knockback, int attackId)
{
    Projectile p{};
    p.kind = kind;
    p.position = origin;
    Vector3 dir = (Vector3LengthSqr(direction) > 0.0001f) ? Vector3Normalize(direction) : Vector3{0.0f, 0.0f, -1.0f};

    if (kind == ProjectileKind::Bolt)
    {
        p.velocity = Vector3Scale(dir, 28.0f);
        p.splashRadius = 0.0f;
        p.life = 2.2f;
    }
    else
    {
        p.velocity = Vector3Scale(dir, 17.5f);
        p.splashRadius = 2.6f;
        p.life = 2.6f;
    }

    p.damage = damage;
    p.knockback = knockback;
    p.attackId = attackId;
    p.alive = true;
    projectiles.push_back(p);
}

ProjectileEvents UpdateProjectiles(std::vector<Projectile> &projectiles, World &world,
                                   bool isNight, bool isRainingOutdoors, float dt)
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

        // Subtle gravity on bolts; fireballs fly straight
        if (p.kind == ProjectileKind::Bolt)
            p.velocity.y -= 3.8f * dt;

        Vector3 step = Vector3Scale(p.velocity, dt);
        float stepLen = Vector3Length(step);
        if (stepLen <= 0.0001f)
            continue;

        Vector3 rayDir = Vector3Scale(step, 1.0f / stepLen);
        Ray moveRay = {p.position, rayDir};

        // Check world obstacles & floor
        RayCollision wallHit = RaycastWorld(moveRay, stepLen, world.obstacles);
        float maxDist = wallHit.hit ? wallHit.distance : stepLen;

        // Check direct enemy hit along flight segment
        Enemy *hitEnemy = nullptr;
        RayCollision bestEnemyHit{};
        for (auto &enemy : world.enemies)
        {
            if (enemy.state == EnemyState::Dead)
                continue;
            AABB box = GetEnemyAABB(enemy);
            // Slightly generous hitbox for crisp projectile feel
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

        Vector3 nextPos = Vector3Add(p.position, step);
        bool hitFloor = (nextPos.y <= 0.05f);

        // Fireball can ignite unlit braziers in flight if it passes right over them
        if (p.kind == ProjectileKind::Fireball)
            igniteNearbyBraziers(nextPos, 1.35f);

        if (hitEnemy != nullptr || wallHit.hit || hitFloor)
        {
            Vector3 impactPos = hitEnemy ? bestEnemyHit.point : (wallHit.hit ? wallHit.point : Vector3{nextPos.x, 0.05f, nextPos.z});
            p.alive = false;

            if (p.kind == ProjectileKind::Fireball)
            {
                events.fireballBurst = true;
                events.eventPos = impactPos;
                igniteNearbyBraziers(impactPos, p.splashRadius);

                // Splash damage to all enemies in blast radius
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
                            dmg *= 1.25f; // Fire magic burns night creatures harder!

                        if (DamageEnemy(enemy, dmg, p.attackId, impactPos, p.knockback))
                        {
                            events.hitEnemy = true;
                            if (enemy.state == EnemyState::Dead)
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
                    if (isNight && IsPointInBrazierLight(world, hitEnemy->position))
                        dmg *= 1.25f;

                    if (DamageEnemy(*hitEnemy, dmg, p.attackId, p.position, p.knockback))
                    {
                        events.hitEnemy = true;
                        events.eventPos = impactPos;
                        if (hitEnemy->state == EnemyState::Dead)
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
