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

    case SfxId::CritHit:
    {
        initDuration(0.24f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 6.0f);
            float punch = sinf(2.0f * PI * (180.0f * expf(-u * 4.0f) + 55.0f) * t) * 0.75f;
            float ring = sinf(2.0f * PI * 1480.0f * t) * 0.35f * expf(-u * 7.5f) +
                         sinf(2.0f * PI * 2220.0f * t) * 0.25f * expf(-u * 9.0f);
            float crunch = NextNoise(rng) * 0.45f * expf(-u * 16.0f);
            out[i] = (punch + ring + crunch) * env * 0.90f;
        }
        break;
    }

    case SfxId::EnemyKill:
    {
        initDuration(0.32f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 4.2f);
            float bass = sinf(2.0f * PI * (120.0f - 62.0f * u) * t) * 0.72f;
            float chime = sinf(2.0f * PI * 523.25f * t) * 0.28f * expf(-u * 5.0f) +
                          sinf(2.0f * PI * 783.99f * t) * 0.22f * expf(-u * 6.5f);
            out[i] = (bass + chime) * env * 0.85f;
        }
        break;
    }

    case SfxId::ChestOpen:
    {
        initDuration(0.52f);
        // Ascending celebratory golden chord arpeggio (C5 -> E5 -> G5 -> C6)
        static constexpr float NOTES[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float sample = 0.0f;
            for (int n = 0; n < 4; ++n)
            {
                float start = static_cast<float>(n) * 0.08f;
                if (t >= start)
                {
                    float lt = t - start;
                    float env = expf(-lt * 5.5f) * Clamp(lt * 70.0f, 0.0f, 1.0f);
                    sample += (sinf(2.0f * PI * NOTES[n] * lt) * 0.35f +
                               sinf(4.0f * PI * NOTES[n] * lt) * 0.10f) *
                              env;
                }
            }
            out[i] = sample * 0.85f;
        }
        break;
    }

    case SfxId::SecretReveal:
    {
        initDuration(0.62f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            lp += (NextNoise(rng) - lp) * 0.08f;
            float rumble = (lp * 1.4f + sinf(2.0f * PI * (68.0f - 22.0f * u) * t) * 0.55f) *
                           expf(-u * 3.8f);
            float chime = 0.0f;
            if (t > 0.14f)
            {
                float ct = t - 0.14f;
                float f = (ct < 0.14f) ? 440.0f : ((ct < 0.28f) ? 554.37f : 659.25f);
                chime = sinf(2.0f * PI * f * ct) * expf(-ct * 4.2f) * 0.36f;
            }
            out[i] = (rumble * 0.72f + chime) * 0.90f;
        }
        break;
    }

    case SfxId::Dodge:
    {
        initDuration(0.18f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = sinf(u * PI) * expf(-u * 2.4f);
            lp += (NextNoise(rng) - lp) * (0.06f + 0.18f * (1.0f - u));
            float rush = sinf(2.0f * PI * (190.0f - 95.0f * u) * t) * 0.22f;
            out[i] = (lp * 1.55f + rush) * env * 0.80f;
        }
        break;
    }

    case SfxId::ShieldClang:
    {
        initDuration(0.26f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 6.2f);
            float plate = sinf(2.0f * PI * 420.0f * t) * 0.45f +
                          sinf(2.0f * PI * 760.0f * t) * 0.35f +
                          sinf(2.0f * PI * 1185.0f * t) * 0.22f;
            float snap = NextNoise(rng) * 0.45f * expf(-u * 22.0f);
            out[i] = (plate + snap) * env * 0.86f;
        }
        break;
    }

    case SfxId::WraithBlink:
    {
        initDuration(0.28f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = sinf(u * PI);
            lp += (NextNoise(rng) - lp) * (0.05f + 0.25f * u);
            float sweep = sinf(2.0f * PI * (180.0f + 540.0f * u * u) * t) * 0.38f +
                          sinf(2.0f * PI * (95.0f + 120.0f * u) * t) * 0.28f;
            out[i] = (sweep + lp * 1.1f) * env * 0.78f;
        }
        break;
    }

    case SfxId::CrateBreak:
    {
        initDuration(0.28f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = expf(-u * 6.5f);
            float crack1 = expf(-fabsf(u - 0.05f) * 55.0f);
            float crack2 = expf(-fabsf(u - 0.24f) * 45.0f);
            float crack3 = expf(-fabsf(u - 0.48f) * 35.0f);
            lp += (NextNoise(rng) - lp) * 0.24f;
            float woodThud = sinf(2.0f * PI * (155.0f - 70.0f * u) * t) * 0.55f * expf(-u * 10.0f);
            float splinters = lp * (0.65f + 1.2f * (crack1 + crack2 + crack3));
            out[i] = Clamp((woodThud + splinters) * env * 0.90f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::SwitchPress:
    {
        initDuration(0.36f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            lp += (NextNoise(rng) - lp) * 0.08f;
            float grind = (lp * 1.4f + sinf(2.0f * PI * (96.0f - 28.0f * u) * t) * 0.50f) * sinf(u * PI);
            float latch = expf(-fabsf(u - 0.62f) * 38.0f) *
                          (sinf(2.0f * PI * 360.0f * t) * 0.45f + sinf(2.0f * PI * 680.0f * t) * 0.30f);
            out[i] = Clamp((grind * 0.72f + latch) * 0.88f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::EnemyAlert:
    {
        initDuration(0.42f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float env = sinf(Clamp(u * 4.5f, 0.0f, 1.0f) * PI * 0.5f) * expf(-u * 2.8f);
            lp += (NextNoise(rng) - lp) * (0.06f + 0.14f * sinf(u * PI));
            float f = 148.0f + 54.0f * sinf(u * PI * 1.2f) + 12.0f * sinf(t * 48.0f);
            float growl = sinf(2.0f * PI * f * t) * 0.45f + sinf(2.0f * PI * f * 1.5f * t) * 0.25f;
            out[i] = Clamp((growl + lp * 1.25f) * env * 0.80f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::BoneHit:
    {
        initDuration(0.26f);
        // Multi-bounce dry hollow bone clatter (3 staggered resonant strikes!)
        static constexpr float STRIKES[3] = {0.0f, 0.055f, 0.125f};
        static constexpr float PITCHES[3] = {1120.0f, 1460.0f, 980.0f};
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float s = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                if (t >= STRIKES[k])
                {
                    float lt = t - STRIKES[k];
                    float amp = (k == 0) ? 1.0f : ((k == 1) ? 0.62f : 0.38f);
                    float e = expf(-lt * 34.0f);
                    s += (sinf(2.0f * PI * PITCHES[k] * lt) * 0.45f +
                          sinf(2.0f * PI * PITCHES[k] * 1.62f * lt) * 0.30f +
                          NextNoise(rng) * 0.25f * expf(-lt * 60.0f)) *
                         e * amp;
                }
            }
            out[i] = Clamp(s * 0.85f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::PotionDrink:
    {
        initDuration(0.46f);
        // Three liquid glugs followed by a gentle restorative crystalline shimmer
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float glug = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                float start = static_cast<float>(k) * 0.105f;
                if (t >= start && t < start + 0.095f)
                {
                    float lt = (t - start) / 0.095f;
                    float f = 220.0f + 260.0f * lt * lt;
                    glug += sinf(2.0f * PI * f * (t - start)) * sinf(lt * PI) * 0.46f;
                }
            }
            float chime = (t > 0.22f)
                              ? (sinf(2.0f * PI * 784.0f * t) * 0.18f + sinf(2.0f * PI * 1175.0f * t) * 0.12f) *
                                    expf(-(t - 0.22f) * 6.5f)
                              : 0.0f;
            out[i] = Clamp((glug + chime) * (1.0f - 0.15f * u), -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::Unlock:
    {
        initDuration(0.38f);
        // Key turn tumbler click + heavy iron bolt slide
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float c1 = expf(-fabsf(u - 0.14f) * 48.0f);
            float c2 = expf(-fabsf(u - 0.48f) * 38.0f);
            float bolt = expf(-fabsf(u - 0.72f) * 26.0f);
            float brass = (sinf(2.0f * PI * 940.0f * t) * 0.45f + sinf(2.0f * PI * 1580.0f * t) * 0.32f) * (c1 + c2);
            float iron = (sinf(2.0f * PI * 280.0f * t) * 0.50f + NextNoise(rng) * 0.35f) * bolt;
            out[i] = Clamp((brass + iron) * 0.88f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::Thunder:
    {
        initDuration(1.85f);
        float lp1 = 0.0f, lp2 = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float crack = NextNoise(rng) * expf(-u * 24.0f) * 0.75f;
            float rollWave = 0.65f + 0.35f * sinf(t * 7.5f + sinf(t * 3.1f) * 2.0f);
            lp1 += (NextNoise(rng) - lp1) * (0.025f + 0.055f * expf(-u * 3.5f));
            lp2 += (lp1 - lp2) * 0.14f;
            float sub = sinf(2.0f * PI * (48.0f - 16.0f * u) * t) * 0.45f * expf(-u * 1.9f);
            out[i] = Clamp((crack + (lp2 * 2.6f * rollWave + sub) * expf(-u * 1.4f)) * 0.92f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::Explosion:
    {
        initDuration(0.75f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float crack = NextNoise(rng) * expf(-u * 28.0f) * 0.90f;
            lp += (NextNoise(rng) - lp) * (0.06f + 0.14f * expf(-u * 4.5f));
            float sub = sinf(2.0f * PI * (92.0f - 58.0f * u) * t) * expf(-u * 4.2f) * 0.72f;
            out[i] = Clamp((crack + lp * 2.4f * expf(-u * 2.8f) + sub) * 0.95f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::LockedDoor:
    {
        initDuration(0.28f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float r1 = expf(-fabsf(u - 0.18f) * 44.0f);
            float r2 = expf(-fabsf(u - 0.54f) * 38.0f);
            float rattle = (sinf(2.0f * PI * 310.0f * t) * 0.45f + sinf(2.0f * PI * 640.0f * t) * 0.28f +
                            NextNoise(rng) * 0.35f) *
                           (r1 + r2);
            out[i] = Clamp(rattle * 0.85f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::PageTurn:
    {
        initDuration(0.22f);
        float hp = 0.0f, prev = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float u = static_cast<float>(i) / static_cast<float>(out.size());
            float n = NextNoise(rng);
            hp = 0.72f * (hp + n - prev);
            prev = n;
            float env = sinf(u * PI) * (0.65f + 0.35f * sinf(u * PI * 3.0f));
            out[i] = Clamp(hp * env * 0.70f, -0.95f, 0.95f);
        }
        break;
    }

    case SfxId::Count:
        break;
    }

    return BuildSoundFromSamples(out);
}

const char *GetCustomSfxPath(SfxId id, bool ogg)
{
    switch (id)
    {
    case SfxId::SwingLight:
        return ogg ? "assets/sfx/swing_light.ogg" : "assets/sfx/swing_light.wav";
    case SfxId::SwingThrust:
        return ogg ? "assets/sfx/swing_thrust.ogg" : "assets/sfx/swing_thrust.wav";
    case SfxId::CrossbowFire:
        return ogg ? "assets/sfx/crossbow_fire.ogg" : "assets/sfx/crossbow_fire.wav";
    case SfxId::FireballCast:
        return ogg ? "assets/sfx/fireball_cast.ogg" : "assets/sfx/fireball_cast.wav";
    case SfxId::HitFlesh:
        return ogg ? "assets/sfx/hit_flesh.ogg" : "assets/sfx/hit_flesh.wav";
    case SfxId::HitWall:
        return ogg ? "assets/sfx/hit_wall.ogg" : "assets/sfx/hit_wall.wav";
    case SfxId::Block:
        return ogg ? "assets/sfx/block.ogg" : "assets/sfx/block.wav";
    case SfxId::Parry:
        return ogg ? "assets/sfx/parry.ogg" : "assets/sfx/parry.wav";
    case SfxId::PlayerHurt:
        return ogg ? "assets/sfx/player_hurt.ogg" : "assets/sfx/player_hurt.wav";
    case SfxId::Pickup:
        return ogg ? "assets/sfx/pickup.ogg" : "assets/sfx/pickup.wav";
    case SfxId::DoorOpen:
        return ogg ? "assets/sfx/door_open.ogg" : "assets/sfx/door_open.wav";
    case SfxId::BrazierLight:
        return ogg ? "assets/sfx/brazier_light.ogg" : "assets/sfx/brazier_light.wav";
    case SfxId::Craft:
        return ogg ? "assets/sfx/craft.ogg" : "assets/sfx/craft.wav";
    case SfxId::BossRoar:
        return ogg ? "assets/sfx/boss_roar.ogg" : "assets/sfx/boss_roar.wav";
    case SfxId::Footstep:
        return ogg ? "assets/sfx/footstep.ogg" : "assets/sfx/footstep.wav";
    case SfxId::CritHit:
        return ogg ? "assets/sfx/crit_hit.ogg" : "assets/sfx/crit_hit.wav";
    case SfxId::EnemyKill:
        return ogg ? "assets/sfx/enemy_kill.ogg" : "assets/sfx/enemy_kill.wav";
    case SfxId::ChestOpen:
        return ogg ? "assets/sfx/chest_open.ogg" : "assets/sfx/chest_open.wav";
    case SfxId::SecretReveal:
        return ogg ? "assets/sfx/secret_reveal.ogg" : "assets/sfx/secret_reveal.wav";
    case SfxId::Dodge:
        return ogg ? "assets/sfx/dodge.ogg" : "assets/sfx/dodge.wav";
    case SfxId::ShieldClang:
        return ogg ? "assets/sfx/shield_clang.ogg" : "assets/sfx/shield_clang.wav";
    case SfxId::WraithBlink:
        return ogg ? "assets/sfx/wraith_blink.ogg" : "assets/sfx/wraith_blink.wav";
    case SfxId::CrateBreak:
        return ogg ? "assets/sfx/crate_break.ogg" : "assets/sfx/crate_break.wav";
    case SfxId::SwitchPress:
        return ogg ? "assets/sfx/switch_press.ogg" : "assets/sfx/switch_press.wav";
    case SfxId::EnemyAlert:
        return ogg ? "assets/sfx/enemy_alert.ogg" : "assets/sfx/enemy_alert.wav";
    case SfxId::BoneHit:
        return ogg ? "assets/sfx/bones.ogg" : "assets/sfx/bones.wav";
    case SfxId::PotionDrink:
        return ogg ? "assets/sfx/potion.ogg" : "assets/sfx/potion.wav";
    case SfxId::Unlock:
        return ogg ? "assets/sfx/unlock.ogg" : "assets/sfx/unlock.wav";
    case SfxId::Thunder:
        return ogg ? "assets/sfx/thunder.ogg" : "assets/sfx/thunder.wav";
    case SfxId::Explosion:
        return ogg ? "assets/sfx/explosion.ogg" : "assets/sfx/explosion.wav";
    case SfxId::LockedDoor:
        return ogg ? "assets/sfx/locked_door.ogg" : "assets/sfx/locked_door.wav";
    case SfxId::PageTurn:
        return ogg ? "assets/sfx/page_turn.ogg" : "assets/sfx/page_turn.wav";
    case SfxId::Count:
        break;
    }
    return "";
}

const char *GetCustomAmbientPath(AmbientTrack track, bool ogg)
{
    switch (track)
    {
    case AmbientTrack::CavernWind:
        return ogg ? "assets/audio/ambient_wind.ogg" : "assets/audio/ambient_wind.wav";
    case AmbientTrack::Rain:
        return ogg ? "assets/audio/ambient_rain.ogg" : "assets/audio/ambient_rain.wav";
    case AmbientTrack::BrazierFire:
        return ogg ? "assets/audio/ambient_fire.ogg" : "assets/audio/ambient_fire.wav";
    case AmbientTrack::BossTheme:
        return ogg ? "assets/audio/music_boss.ogg" : "assets/audio/music_boss.wav";
    case AmbientTrack::ExploreTheme:
        return ogg ? "assets/audio/music_explore.ogg" : "assets/audio/music_explore.wav";
    case AmbientTrack::OceanWaves:
        return ogg ? "assets/audio/ambient_ocean.ogg" : "assets/audio/ambient_ocean.wav";
    case AmbientTrack::PortalHum:
        return ogg ? "assets/audio/ambient_portal.ogg" : "assets/audio/ambient_portal.wav";
    case AmbientTrack::Count:
        break;
    }
    return "";
}

void ApplyLoopCrossfade(std::vector<float> &samples, size_t fadeLen)
{
    if (samples.size() < fadeLen * 2)
        return;
    for (size_t i = 0; i < fadeLen; ++i)
    {
        float u = static_cast<float>(i) / static_cast<float>(fadeLen);
        samples[i] = samples[i] * u + samples[samples.size() - fadeLen + i] * (1.0f - u);
    }
    samples.resize(samples.size() - fadeLen);
}

Sound SynthesizeAmbient(AmbientTrack track)
{
    uint32_t rng = 8821u + static_cast<uint32_t>(track) * 4423u;
    std::vector<float> out;

    switch (track)
    {
    case AmbientTrack::CavernWind:
    {
        // 3.6s seamless dark-fantasy subterranean drone + soft howling wind
        const float dur = 3.6f;
        out.assign(static_cast<size_t>(dur * SAMPLE_RATE), 0.0f);
        float lp1 = 0.0f, lp2 = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float n = NextNoise(rng);
            float gust = 0.55f + 0.45f * sinf(2.0f * PI * t / dur);
            lp1 += (n - lp1) * (0.012f + 0.015f * gust);
            lp2 += (lp1 - lp2) * 0.08f;
            float drone = sinf(2.0f * PI * 55.0f * t) * 0.16f +
                          sinf(2.0f * PI * 82.41f * t) * 0.09f +
                          sinf(2.0f * PI * 110.0f * t) * 0.05f * gust;
            out[i] = (lp2 * 2.1f * gust + drone) * 0.55f;
        }
        ApplyLoopCrossfade(out, SAMPLE_RATE / 4);
        break;
    }

    case AmbientTrack::Rain:
    {
        // 2.6s seamless rainfall patter + soft wind rush
        const float dur = 2.6f;
        out.assign(static_cast<size_t>(dur * SAMPLE_RATE), 0.0f);
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float n = NextNoise(rng);
            lp += (n - lp) * 0.18f;
            float drop = (NextNoise(rng) > 0.992f) ? (NextNoise(rng) * 0.35f) : 0.0f;
            out[i] = (lp * 0.55f + drop) * 0.55f;
        }
        ApplyLoopCrossfade(out, SAMPLE_RATE / 5);
        break;
    }

    case AmbientTrack::BrazierFire:
    {
        // 2.2s seamless warm hearth rumble + organic crackling sparks
        const float dur = 2.2f;
        out.assign(static_cast<size_t>(dur * SAMPLE_RATE), 0.0f);
        float lp = 0.0f;
        float popEnv = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float n = NextNoise(rng);
            lp += (n - lp) * 0.035f;
            if (NextNoise(rng) > 0.9985f)
                popEnv = 0.75f;
            popEnv *= 0.993f;
            float crackle = NextNoise(rng) * popEnv * 0.65f;
            out[i] = (lp * 1.45f + crackle) * 0.65f;
        }
        ApplyLoopCrossfade(out, SAMPLE_RATE / 6);
        break;
    }

    case AmbientTrack::BossTheme:
    {
        // 4.0s (8-beat at 120 BPM) brooding dark-fantasy Boss war-drum & minor bass ostinato
        const float dur = 4.0f;
        out.assign(static_cast<size_t>(dur * SAMPLE_RATE), 0.0f);
        // D2, D2, F2, E2, D2, C2, Bb1, A1
        static constexpr float BASS_NOTES[8] = {73.42f, 73.42f, 87.31f, 82.41f, 73.42f, 65.41f, 58.27f, 55.00f};
        float lp = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float beatPos = fmodf(t * 2.0f, 8.0f); // 2 beats/sec = 120 BPM
            int step = static_cast<int>(beatPos) % 8;
            float localBeat = fmodf(beatPos, 1.0f);

            // Deep taiko war-drum hit on every beat (heavier on beats 0, 2, 4, 6)
            float drumWeight = (step % 2 == 0) ? 1.0f : 0.62f;
            float drumEnv = expf(-localBeat * 7.5f) * drumWeight;
            float drumFreq = 92.0f * expf(-localBeat * 4.5f) + 42.0f;
            float drum = sinf(2.0f * PI * drumFreq * localBeat * 0.5f) * drumEnv * 0.52f;
            lp += (NextNoise(rng) - lp) * 0.14f;
            float drumSkin = lp * expf(-localBeat * 18.0f) * drumWeight * 0.40f;

            // Brooding low brass/cello minor drone
            float f = BASS_NOTES[step];
            float noteEnv = sinf(Clamp(localBeat * 6.0f, 0.0f, 1.0f) * PI * 0.5f) * (0.75f + 0.25f * (1.0f - localBeat));
            float bass = (sinf(2.0f * PI * f * t) * 0.45f +
                          sinf(2.0f * PI * f * 2.0f * t) * 0.22f +
                          sinf(2.0f * PI * f * 3.0f * t) * 0.10f) *
                         noteEnv * 0.42f;

            // Eerie minor-third high string tension shimmer
            float shimmer = sinf(2.0f * PI * (f * 4.0f * 1.1892f) * t) * 0.08f * (0.6f + 0.4f * sinf(t * 3.0f));
            out[i] = Clamp((drum + drumSkin + bass + shimmer) * 0.80f, -0.95f, 0.95f);
        }
        break;
    }

    case AmbientTrack::ExploreTheme:
    {
        // Haunting melancholic dark-fantasy minor cello drone + sparse harp pluck (Dm -> Bb -> Gm -> A, 8.0s loop)
        constexpr float DUR = 8.0f;
        out.assign(static_cast<size_t>(DUR * SAMPLE_RATE), 0.0f);
        static constexpr float ROOTS[4] = {73.42f, 58.27f, 49.00f, 55.00f};       // D2, Bb1, G1, A1
        static constexpr float HARP[8] = {293.66f, 349.23f, 440.00f, 349.23f,     // D4 F4 A4 F4
                                          233.08f, 293.66f, 392.00f, 329.63f};    // Bb3 D4 G4 E4
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            int bar = static_cast<int>(t / 2.0f) % 4;
            float barLocal = fmodf(t, 2.0f) / 2.0f;
            float root = ROOTS[bar];
            float padEnv = sinf(Clamp(barLocal * 4.0f, 0.0f, 1.0f) * PI * 0.5f) *
                           (0.75f + 0.25f * sinf(barLocal * PI));
            float cello = (sinf(2.0f * PI * root * t) * 0.42f +
                           sinf(2.0f * PI * root * 2.0f * t) * 0.22f +
                           sinf(2.0f * PI * root * 3.0f * t) * 0.08f) *
                          padEnv * 0.36f;

            int noteIdx = static_cast<int>(t) % 8;
            float noteLocal = fmodf(t, 1.0f);
            float pluckEnv = expf(-noteLocal * 3.4f) * Clamp(noteLocal * 60.0f, 0.0f, 1.0f);
            float fHarp = HARP[noteIdx];
            float harp = (sinf(2.0f * PI * fHarp * t) * 0.55f +
                          sinf(2.0f * PI * fHarp * 2.0f * t) * 0.16f) *
                         pluckEnv * 0.18f;

            out[i] = Clamp(cello + harp, -0.90f, 0.90f);
        }
        ApplyLoopCrossfade(out, static_cast<size_t>(0.35f * SAMPLE_RATE));
        break;
    }

    case AmbientTrack::OceanWaves:
    {
        // Seamless coastal surf: slow rolling swells + frothy high-frequency shore wash
        const float dur = 5.4f;
        out.assign(static_cast<size_t>(dur * SAMPLE_RATE), 0.0f);
        float lpLow = 0.0f, lpFoam = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float swell = 0.45f + 0.55f * sinf(2.0f * PI * t / dur);
            float n = NextNoise(rng);
            lpLow += (n - lpLow) * (0.018f + 0.035f * swell);
            lpFoam += (n - lpFoam) * (0.08f + 0.18f * swell * swell);
            out[i] = Clamp((lpLow * 1.55f + lpFoam * 0.45f * swell) * 0.60f, -0.90f, 0.90f);
        }
        ApplyLoopCrossfade(out, SAMPLE_RATE / 2);
        break;
    }

    case AmbientTrack::PortalHum:
    {
        // Ethereal dark-fantasy spatial rift resonance (beating minor fifth + crystalline shimmer)
        const float dur = 3.6f;
        out.assign(static_cast<size_t>(dur * SAMPLE_RATE), 0.0f);
        for (size_t i = 0; i < out.size(); ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float pulse = 0.72f + 0.28f * sinf(2.0f * PI * t / dur);
            float detune = sinf(2.0f * PI * 98.0f * t) * 0.32f +
                           sinf(2.0f * PI * 98.6f * t) * 0.22f +
                           sinf(2.0f * PI * 146.83f * t) * 0.24f +
                           sinf(2.0f * PI * 293.66f * t) * 0.10f * (0.5f + 0.5f * sinf(t * 2.4f));
            out[i] = Clamp(detune * pulse * 0.55f, -0.90f, 0.90f);
        }
        ApplyLoopCrossfade(out, SAMPLE_RATE / 3);
        break;
    }

    case AmbientTrack::Count:
        break;
    }

    return BuildSoundFromSamples(out);
}
} // namespace

void InitAudioSystem(AudioSystem &audio)
{
    InitAudioDevice();
    if (!IsAudioDeviceReady())
        return;

    audio.initialized = true;
    audio.masterVolume = 0.85f;
    SetMasterVolume(audio.masterVolume);

    for (size_t i = 0; i < static_cast<size_t>(SfxId::Count); ++i)
    {
        SfxId id = static_cast<SfxId>(i);
        const char *oggPath = GetCustomSfxPath(id, true);
        const char *wavPath = GetCustomSfxPath(id, false);
        if (oggPath[0] != '\0' && FileExists(oggPath))
            audio.sounds[i] = LoadSound(oggPath);
        else if (wavPath[0] != '\0' && FileExists(wavPath))
            audio.sounds[i] = LoadSound(wavPath);
        else
            audio.sounds[i] = SynthesizeSfx(id);
    }

    for (size_t i = 0; i < static_cast<size_t>(AmbientTrack::Count); ++i)
    {
        AmbientTrack tr = static_cast<AmbientTrack>(i);
        const char *oggPath = GetCustomAmbientPath(tr, true);
        const char *wavPath = GetCustomAmbientPath(tr, false);
        if (oggPath[0] != '\0' && FileExists(oggPath))
            audio.ambient[i] = LoadSound(oggPath);
        else if (wavPath[0] != '\0' && FileExists(wavPath))
            audio.ambient[i] = LoadSound(wavPath);
        else
            audio.ambient[i] = SynthesizeAmbient(tr);
        audio.ambientVol[i] = 0.0f;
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
    for (auto &amb : audio.ambient)
    {
        if (amb.frameCount > 0)
        {
            StopSound(amb);
            UnloadSound(amb);
            amb = {};
        }
    }
    CloseAudioDevice();
    audio.initialized = false;
}

void SetAudioMasterVolume(AudioSystem &audio, float volume)
{
    audio.masterVolume = Clamp(volume, 0.0f, 1.0f);
    if (audio.initialized)
        SetMasterVolume(audio.masterVolume);
}

void UpdateAmbientAudio(AudioSystem &audio, bool activeGameplay, bool isOutdoor,
                        float rainIntensity, float nearestLitBrazierDist,
                        bool bossActive, int bossPhase, float dt,
                        float nearestPortalDist)
{
    if (!audio.initialized)
        return;

    std::array<float, static_cast<size_t>(AmbientTrack::Count)> target{};
    if (activeGameplay)
    {
        target[static_cast<size_t>(AmbientTrack::CavernWind)] = bossActive ? 0.14f : (isOutdoor ? 0.22f : 0.34f);
        target[static_cast<size_t>(AmbientTrack::Rain)] = isOutdoor ? (rainIntensity * 0.42f) : (rainIntensity * 0.09f);
        target[static_cast<size_t>(AmbientTrack::OceanWaves)] = isOutdoor ? 0.30f : 0.0f;

        float fireTarget = 0.0f;
        if (nearestLitBrazierDist < 10.5f)
        {
            float atten = 1.0f - Clamp(nearestLitBrazierDist / 10.5f, 0.0f, 1.0f);
            fireTarget = atten * atten * 0.55f;
        }
        target[static_cast<size_t>(AmbientTrack::BrazierFire)] = fireTarget;

        float portalTarget = 0.0f;
        if (nearestPortalDist < 13.0f)
        {
            float atten = 1.0f - Clamp(nearestPortalDist / 13.0f, 0.0f, 1.0f);
            portalTarget = atten * atten * 0.48f;
        }
        target[static_cast<size_t>(AmbientTrack::PortalHum)] = portalTarget;

        target[static_cast<size_t>(AmbientTrack::BossTheme)] = bossActive ? 0.46f : 0.0f;
        target[static_cast<size_t>(AmbientTrack::ExploreTheme)] = bossActive ? 0.0f : 0.22f;
    }

    float blend = Clamp(dt * 2.5f, 0.0f, 1.0f);
    for (size_t i = 0; i < audio.ambient.size(); ++i)
    {
        Sound &snd = audio.ambient[i];
        if (snd.frameCount == 0)
            continue;

        audio.ambientVol[i] = Lerp(audio.ambientVol[i], target[i], blend);
        if (audio.ambientVol[i] > 0.015f)
        {
            SetSoundVolume(snd, audio.ambientVol[i]);
            if (i == static_cast<size_t>(AmbientTrack::BossTheme))
                SetSoundPitch(snd, (bossPhase >= 2) ? 1.12f : 1.0f);
            if (!IsSoundPlaying(snd))
                PlaySound(snd);
        }
        else if (IsSoundPlaying(snd))
        {
            StopSound(snd);
        }
    }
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
