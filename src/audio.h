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
    CritHit,
    EnemyKill,
    ChestOpen,
    SecretReveal,
    Dodge,
    ShieldClang,
    WraithBlink,
    CrateBreak,
    SwitchPress,
    EnemyAlert,
    BoneHit,
    PotionDrink,
    Unlock,
    Thunder,
    Explosion,
    LockedDoor,
    PageTurn,
    Count
};

enum class AmbientTrack
{
    CavernWind = 0,
    Rain = 1,
    BrazierFire = 2,
    BossTheme = 3,
    ExploreTheme = 4,
    OceanWaves = 5,
    PortalHum = 6,
    Count
};

struct AudioSystem
{
    bool initialized = false;
    float masterVolume = 0.85f;
    std::array<Sound, static_cast<size_t>(SfxId::Count)> sounds{};
    std::array<Sound, static_cast<size_t>(AmbientTrack::Count)> ambient{};
    std::array<float, static_cast<size_t>(AmbientTrack::Count)> ambientVol{};
};

void InitAudioSystem(AudioSystem &audio);
void UnloadAudioSystem(AudioSystem &audio);
void SetAudioMasterVolume(AudioSystem &audio, float volume);
void UpdateAmbientAudio(AudioSystem &audio, bool activeGameplay, bool isOutdoor,
                        float rainIntensity, float nearestLitBrazierDist,
                        bool bossActive, int bossPhase, float dt,
                        float nearestPortalDist = 999.0f);
void PlaySfx(AudioSystem &audio, SfxId id, float volume = 0.7f, float pitchVar = 0.06f);
void PlaySfx3D(AudioSystem &audio, SfxId id, Vector3 soundPos, const Camera3D &camera,
               float baseVolume = 0.8f, float maxDist = 18.0f);
