#pragma once

#include <raylib.h>
#include <vector>

enum class ItemType
{
    HealthPotion,
    ManaPotion,
    Gold,
    Key,
    Fuel,
    Bone,
    Fang,
    Bolt
};

struct Pickup
{
    ItemType type = ItemType::Gold;
    Vector3 position = {0.0f, 0.0f, 0.0f};
    int amount = 0;
    float bobTimer = 0.0f;
    bool collected = false;
};

struct Player;

void SpawnPickup(std::vector<Pickup> &pickups, ItemType type, const Vector3 &position, int amount = 1);
void UpdatePickups(std::vector<Pickup> &pickups, Player &player, float dt);
void DrawPickups(const std::vector<Pickup> &pickups);
void DrawPickupOutlines(const std::vector<Pickup> &pickups, float timeSec);
int GetItemCount(const Player &player, ItemType type);