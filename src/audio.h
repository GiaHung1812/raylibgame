#pragma once

#include <raylib.h>
#include <array>
#include <cstddef>

enum class SfxId
{
    SwingLight = 0,
    SwingThrust,
    CrossbowFire,
    FireballCast,
    HitFlesh,
    HitWall,
    Block,
    Parry,
    PlayerHurt,
    Pickup,
    DoorOpen,
    BrazierLight,
    Craft,
    BossRoar,
    Footstep,
    Count
};

struct AudioSystem
{
    bool initialized = false;
    std::array<Sound, static_cast<size_t>(SfxId::Count)> sounds{};
};

void InitAudioSystem(AudioSystem &audio);
void UnloadAudioSystem(AudioSystem &audio);
void PlaySfx(AudioSystem &audio, SfxId id, float volume = 0.7f, float pitchVar = 0.06f);
void PlaySfx3D(AudioSystem &audio, SfxId id, Vector3 soundPos, const Camera3D &camera,
               float baseVolume = 0.8f, float maxDist = 18.0f);
