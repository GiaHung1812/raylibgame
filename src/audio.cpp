#include "audio.h"
#include <raymath.h>
#include <cmath>
#include <cstdint>
#include <vector>

namespace
{
constexpr unsigned int SAMPLE_RATE = 44100;

float NextNoise(uint32_t &state)
{
    state = state * 1664525u + 1013904223u;
    return (static_cast<float>((state >> 8) & 0xFFFFu) / 32767.5f) - 1.0f;
}

Sound BuildSoundFromSamples(const std::vector<float> &samples)
{
    std::vector<int16_t> pcm(samples.size());
    for (size_t i = 0; i < samples.size(); ++i)
    {
        float clamped = Clamp(samples[i], -1.0f, 1.0f);
        pcm[i] = static_cast<int16_t>(clamped * 30000.0f);
    }

    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(pcm.size());
    wave.sampleRate = SAMPLE_RATE;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = pcm.data();
    return LoadSoundFromWave(wave);
}

Sound SynthesizeSfx(SfxId id)
{
    uint32_t rng = 1337u + static_cast<uint32_t>(id) * 9973u;
    std::vector<float> out;

    auto initDuration = [&](float seconds)
    {
        out.assign(static_cast<size_t>(seconds * SAMPLE_RATE), 0.0f);
    };

    switch (id)
    {
    case SfxId::SwingLight:
    {
        initDuration(0.16f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = sinf(u * PI) * (1.0f - 0.35f * u);
            float cutoff = 0.05f + 0.16f * sinf(u * PI);
            lp += (NextNoise(rng) - lp) * cutoff;
            float tone = sinf(2.0f * PI * (240.0f - 110.0f * u) * t) * 0.15f;
            out[i] = (lp * 1.4f + tone) * env * 0.65f;
        }
        break;
    }

    case SfxId::SwingThrust:
    {
        initDuration(0.20f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = powf(sinf(u * PI), 0.7f);
            float cutoff = 0.08f + 0.28f * (1.0f - u);
            lp += (NextNoise(rng) - lp) * cutoff;
            float whistle = sinf(2.0f * PI * (480.0f - 260.0f * u) * t) * 0.22f;
            out[i] = (lp * 1.5f + whistle) * env * 0.72f;
        }
        break;
    }

    case SfxId::CrossbowFire:
    {
        initDuration(0.18f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float snap = NextNoise(rng) * expf(-u * 22.0f) * 0.65f;
            float twang = sinf(2.0f * PI * (320.0f - 140.0f * u) * t) * expf(-u * 8.0f) * 0.55f;
            float click = sinf(2.0f * PI * 920.0f * t) * expf(-u * 30.0f) * 0.35f;
            out[i] = (snap + twang + click) * 0.85f;
        }
        break;
    }

    case SfxId::FireballCast:
    {
        initDuration(0.32f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 4.2f) * sinf(Clamp(u * 9.0f, 0.0f, 1.0f) * PI * 0.5f);
            lp += (NextNoise(rng) - lp) * (0.09f + 0.22f * (1.0f - u));
            float roar = sinf(2.0f * PI * (150.0f - 70.0f * u) * t) * 0.48f;
            out[i] = (lp * 1.6f + roar) * env * 0.85f;
        }
        break;
    }

    case SfxId::HitFlesh:
    {
        initDuration(0.15f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 6.5f);
            float thump = sinf(2.0f * PI * (135.0f * expf(-u * 3.0f) + 45.0f) * t);
            lp += (NextNoise(rng) - lp) * 0.28f;
            out[i] = (thump * 0.75f + lp * 0.85f) * env * 0.85f;
        }
        break;
    }

    case SfxId::HitWall:
    {
        initDuration(0.14f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 9.0f);
            float clang = sinf(2.0f * PI * 980.0f * t) * 0.5f +
                          sinf(2.0f * PI * 1540.0f * t) * 0.35f +
                          NextNoise(rng) * 0.25f * expf(-u * 18.0f);
            out[i] = clang * env * 0.65f;
        }
        break;
    }

    case SfxId::Block:
    {
        initDuration(0.16f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 8.0f);
            float body = sinf(2.0f * PI * 210.0f * t) * 0.55f +
                         sinf(2.0f * PI * 520.0f * t) * 0.35f +
                         NextNoise(rng) * 0.3f * expf(-u * 15.0f);
            out[i] = body * env * 0.82f;
        }
        break;
    }

    case SfxId::Parry:
    {
        initDuration(0.38f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float ringEnv = expf(-u * 4.5f);
            float snapEnv = expf(-u * 26.0f);
            float steel = sinf(2.0f * PI * 1120.0f * t) * 0.45f +
                          sinf(2.0f * PI * 1690.0f * t) * 0.35f +
                          sinf(2.0f * PI * 2460.0f * t) * 0.25f;
            float impact = NextNoise(rng) * 0.45f * snapEnv;
            out[i] = (steel * ringEnv + impact) * 0.80f;
        }
        break;
    }

    case SfxId::PlayerHurt:
    {
        initDuration(0.18f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 5.5f);
            float low = sinf(2.0f * PI * (110.0f - 55.0f * u) * t);
            out[i] = (low * 0.8f + NextNoise(rng) * 0.2f * expf(-u * 10.0f)) * env * 0.85f;
        }
        break;
    }

    case SfxId::Pickup:
    {
        initDuration(0.16f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float freq = (u < 0.45f) ? 660.0f : 880.0f;
            float env = expf(-u * 5.0f);
            out[i] = sinf(2.0f * PI * freq * t) * env * 0.50f;
        }
        break;
    }

    case SfxId::DoorOpen:
    {
        initDuration(0.32f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = sinf(u * PI);
            lp += (NextNoise(rng) - lp) * 0.06f;
            float rumble = sinf(2.0f * PI * (75.0f + 25.0f * u) * t) * 0.45f;
            out[i] = (rumble + lp * 1.3f) * env * 0.70f;
        }
        break;
    }

    case SfxId::BrazierLight:
    {
        initDuration(0.42f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float burst = expf(-u * 4.5f) * sinf(Clamp(u * 8.0f, 0.0f, 1.0f) * PI * 0.5f);
            float cutoff = 0.08f + 0.24f * expf(-u * 3.0f);
            lp += (NextNoise(rng) - lp) * cutoff;
            float warmth = sinf(2.0f * PI * (120.0f + 90.0f * (1.0f - u)) * t) * 0.30f;
            float crackle = (NextNoise(rng) > 0.94f) ? 0.35f : 0.0f;
            out[i] = (lp * 1.6f + warmth + crackle) * burst * 0.85f;
        }
        break;
    }

    case SfxId::Craft:
    {
        initDuration(0.28f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 5.2f);
            float anvil = sinf(2.0f * PI * 860.0f * t) * 0.45f +
                          sinf(2.0f * PI * 1290.0f * t) * 0.35f +
                          sinf(2.0f * PI * 1720.0f * t) * 0.20f;
            out[i] = anvil * env * 0.72f;
        }
        break;
    }

    case SfxId::BossRoar:
    {
        initDuration(0.75f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = sinf(Clamp(u * 4.5f, 0.0f, 1.0f) * PI * 0.5f) * expf(-u * 2.2f);
            lp += (NextNoise(rng) - lp) * 0.05f;
            float growl = sinf(2.0f * PI * (82.0f - 28.0f * u) * t) * 0.55f +
                          sinf(2.0f * PI * (124.0f - 40.0f * u) * t) * 0.30f;
            out[i] = (growl + lp * 1.4f) * env * 0.90f;
        }
        break;
    }

    case SfxId::Footstep:
    {
        initDuration(0.08f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 10.0f);
            lp += (NextNoise(rng) - lp) * 0.14f;
            float thud = sinf(2.0f * PI * (95.0f - 35.0f * u) * t) * 0.45f;
            out[i] = (thud + lp * 0.75f) * env * 0.42f;
        }
        break;
    }

    case SfxId::Count:
        break;
    }

    return BuildSoundFromSamples(out);
}

const char *GetCustomSfxPath(SfxId id)
{
    switch (id)
    {
    case SfxId::SwingLight:
        return "assets/sfx/swing_light.wav";
    case SfxId::SwingThrust:
        return "assets/sfx/swing_thrust.wav";
    case SfxId::CrossbowFire:
        return "assets/sfx/crossbow_fire.wav";
    case SfxId::FireballCast:
        return "assets/sfx/fireball_cast.wav";
    case SfxId::HitFlesh:
        return "assets/sfx/hit_flesh.wav";
    case SfxId::HitWall:
        return "assets/sfx/hit_wall.wav";
    case SfxId::Block:
        return "assets/sfx/block.wav";
    case SfxId::Parry:
        return "assets/sfx/parry.wav";
    case SfxId::PlayerHurt:
        return "assets/sfx/player_hurt.wav";
    case SfxId::Pickup:
        return "assets/sfx/pickup.wav";
    case SfxId::DoorOpen:
        return "assets/sfx/door_open.wav";
    case SfxId::BrazierLight:
        return "assets/sfx/brazier_light.wav";
    case SfxId::Craft:
        return "assets/sfx/craft.wav";
    case SfxId::BossRoar:
        return "assets/sfx/boss_roar.wav";
    case SfxId::Footstep:
        return "assets/sfx/footstep.wav";
    case SfxId::Count:
        break;
    }
    return "";
}
} // namespace

void InitAudioSystem(AudioSystem &audio)
{
    InitAudioDevice();
    if (!IsAudioDeviceReady())
        return;

    audio.initialized = true;
    for (size_t i = 0; i < static_cast<size_t>(SfxId::Count); ++i)
    {
        SfxId id = static_cast<SfxId>(i);
        const char *path = GetCustomSfxPath(id);
        if (path[0] != '\0' && FileExists(path))
            audio.sounds[i] = LoadSound(path);
        else
            audio.sounds[i] = SynthesizeSfx(id);
    }
}

void UnloadAudioSystem(AudioSystem &audio)
{
    if (!audio.initialized)
        return;

    for (auto &sound : audio.sounds)
    {
        if (sound.frameCount > 0)
        {
            UnloadSound(sound);
            sound = {};
        }
    }
    CloseAudioDevice();
    audio.initialized = false;
}

void PlaySfx(AudioSystem &audio, SfxId id, float volume, float pitchVar)
{
    if (!audio.initialized)
        return;

    size_t idx = static_cast<size_t>(id);
    if (idx >= audio.sounds.size() || audio.sounds[idx].frameCount == 0)
        return;

    Sound &snd = audio.sounds[idx];
    float pitch = 1.0f;
    if (pitchVar > 0.0f)
    {
        float r = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f;
        pitch = 1.0f + r * pitchVar;
    }

    SetSoundVolume(snd, Clamp(volume, 0.0f, 1.0f));
    SetSoundPitch(snd, pitch);
    SetSoundPan(snd, 0.5f);
    PlaySound(snd);
}

void PlaySfx3D(AudioSystem &audio, SfxId id, Vector3 soundPos, const Camera3D &camera,
               float baseVolume, float maxDist)
{
    if (!audio.initialized)
        return;

    size_t idx = static_cast<size_t>(id);
    if (idx >= audio.sounds.size() || audio.sounds[idx].frameCount == 0)
        return;

    Vector3 toSound = Vector3Subtract(soundPos, camera.position);
    float dist = Vector3Length(toSound);
    if (dist >= maxDist)
        return;

    float attenuation = 1.0f - Clamp(dist / maxDist, 0.0f, 1.0f);
    float volume = baseVolume * attenuation * attenuation;

    // Stereo pan relative to camera right vector (Raylib pan: 0.0 = right, 0.5 = center, 1.0 = left)
    float pan = 0.5f;
    if (dist > 0.05f)
    {
        Vector3 camForward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, {0.0f, 1.0f, 0.0f}));
        Vector3 dir = Vector3Scale(toSound, 1.0f / dist);
        float rightDot = Clamp(Vector3DotProduct(dir, camRight), -1.0f, 1.0f);
        pan = Clamp(0.5f - rightDot * 0.42f, 0.08f, 0.92f);
    }

    Sound &snd = audio.sounds[idx];
    float pitch = 1.0f + (static_cast<float>(GetRandomValue(-100, 100)) / 100.0f) * 0.06f;
    SetSoundVolume(snd, Clamp(volume, 0.0f, 1.0f));
    SetSoundPitch(snd, pitch);
    SetSoundPan(snd, pan);
    PlaySound(snd);
}
