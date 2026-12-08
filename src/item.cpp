#include "item.h"
#include "player.h"
#include <algorithm>
#include <cmath>

namespace
{
struct PickupVisual
{
    Vector3 size;
    Color color;
};

PickupVisual GetPickupVisual(ItemType type)
{
    switch (type)
    {
    case ItemType::HealthPotion:
        return {{0.28f, 0.36f, 0.28f}, RED};
    case ItemType::ManaPotion:
        return {{0.28f, 0.36f, 0.28f}, BLUE};
    case ItemType::Key:
        return {{0.40f, 0.14f, 0.14f}, YELLOW};
    case ItemType::Fuel:
        return {{0.34f, 0.24f, 0.24f}, ORANGE};
    case ItemType::Bone:
        return {{0.36f, 0.12f, 0.12f}, RAYWHITE};
    case ItemType::Fang:
        return {{0.16f, 0.28f, 0.16f}, LIME};
    case ItemType::Bolt:
        return {{0.42f, 0.08f, 0.08f}, BROWN};
    case ItemType::Gold:
    default:
        return {{0.26f, 0.26f, 0.14f}, GOLD};
    }
}
} // namespace

void SpawnPickup(std::vector<Pickup> &pickups, ItemType type, const Vector3 &position, int amount)
{
    Pickup pickup;
    pickup.type = type;
    pickup.position = position;
    pickup.amount = amount;
    pickups.push_back(pickup);
}

void UpdatePickups(std::vector<Pickup> &pickups, Player &player, float dt)
{
    const float pickupRadiusSq = 1.2f * 1.2f;

    for (auto &pickup : pickups)
    {
        if (pickup.collected)
            continue;

        pickup.bobTimer += dt * 3.0f;

        float dx = pickup.position.x - player.position.x;
        float dz = pickup.position.z - player.position.z;
        if (dx * dx + dz * dz <= pickupRadiusSq)
        {
            player.inventory[pickup.type] += pickup.amount;
            pickup.collected = true;
        }
    }

    pickups.erase(
        std::remove_if(pickups.begin(), pickups.end(),
                       [](const Pickup &p)
                       { return p.collected; }),
        pickups.end());
}

void DrawPickups(const std::vector<Pickup> &pickups)
{
    for (const auto &pickup : pickups)
    {
        if (pickup.collected)
            continue;

        PickupVisual visual = GetPickupVisual(pickup.type);
        float y = pickup.position.y + 0.35f + sinf(pickup.bobTimer) * 0.08f;
        Vector3 drawPos = {pickup.position.x, y, pickup.position.z};

        DrawCube(drawPos, visual.size.x, visual.size.y, visual.size.z, visual.color);
        DrawCubeWires(drawPos, visual.size.x, visual.size.y, visual.size.z, DARKGRAY);
    }
}

int GetItemCount(const Player &player, ItemType type)
{
    auto it = player.inventory.find(type);
    return (it != player.inventory.end()) ? it->second : 0;
}
