#include "atmosphere.h"
#include <raymath.h>
#include <cmath>

namespace
{
constexpr int RAIN_DROP_COUNT = 220;
constexpr float RAIN_BOX_RADIUS = 14.0f;
constexpr float RAIN_CEILING_Y = 12.0f;

Color LerpColor(Color a, Color b, float t)
{
    float u = Clamp(t, 0.0f, 1.0f);
    Color out;
    out.r = static_cast<unsigned char>(Lerp(static_cast<float>(a.r), static_cast<float>(b.r), u));
    out.g = static_cast<unsigned char>(Lerp(static_cast<float>(a.g), static_cast<float>(b.g), u));
    out.b = static_cast<unsigned char>(Lerp(static_cast<float>(a.b), static_cast<float>(b.b), u));
    out.a = static_cast<unsigned char>(Lerp(static_cast<float>(a.a), static_cast<float>(b.a), u));
    return out;
}

float RandRange(float minVal, float maxVal)
{
    float u = static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f;
    return minVal + (maxVal - minVal) * u;
}

void ResetRainDrop(RainDrop &drop, bool randomHeight)
{
    drop.offset.x = RandRange(-RAIN_BOX_RADIUS, RAIN_BOX_RADIUS);
    drop.offset.z = RandRange(-RAIN_BOX_RADIUS, RAIN_BOX_RADIUS);
    drop.offset.y = randomHeight ? RandRange(0.5f, RAIN_CEILING_Y) : RandRange(RAIN_CEILING_Y * 0.75f, RAIN_CEILING_Y);
    drop.speed = RandRange(16.0f, 23.0f);
    drop.length = RandRange(0.45f, 0.75f);
}

struct SkyKeyframe
{
    float hour;
    Color sky;
    Color tint;
    float brightness;
};

constexpr SkyKeyframe OUTDOOR_KEYS[] = {
    {0.0f, {10, 14, 28, 255}, {140, 165, 225, 255}, 0.24f},
    {5.0f, {16, 20, 38, 255}, {150, 170, 225, 255}, 0.28f},
    {6.5f, {195, 118, 78, 255}, {255, 208, 170, 255}, 0.68f},
    {8.5f, {118, 166, 198, 255}, {255, 250, 240, 255}, 0.96f},
    {13.0f, {108, 165, 206, 255}, {255, 255, 250, 255}, 1.00f},
    {17.0f, {165, 140, 118, 255}, {255, 228, 190, 255}, 0.84f},
    {19.0f, {168, 78, 62, 255}, {255, 175, 130, 255}, 0.54f},
    {20.5f, {22, 26, 48, 255}, {155, 175, 230, 255}, 0.30f},
    {24.0f, {10, 14, 28, 255}, {140, 165, 225, 255}, 0.24f},
};
} // namespace

void InitAtmosphere(WorldClock &clock, WeatherState &weather)
{
    clock.timeOfDay = 8.5f;
    clock.dayDurationSec = 300.0f;
    clock.dayCount = 1;

    weather.type = WeatherType::Clear;
    weather.intensity = 0.0f;
    weather.changeTimer = 85.0f;
    weather.drops.resize(RAIN_DROP_COUNT);
    for (auto &drop : weather.drops)
        ResetRainDrop(drop, true);
}

void AdvanceWorldClock(WorldClock &clock, float deltaHours)
{
    clock.timeOfDay += deltaHours;
    while (clock.timeOfDay >= 24.0f)
    {
        clock.timeOfDay -= 24.0f;
        clock.dayCount++;
    }
    while (clock.timeOfDay < 0.0f)
        clock.timeOfDay += 24.0f;
}

void ToggleWeather(WeatherState &weather)
{
    weather.type = (weather.type == WeatherType::Clear) ? WeatherType::Rain : WeatherType::Clear;
    weather.changeTimer = (weather.type == WeatherType::Rain) ? 65.0f : 95.0f;
}

void UpdateAtmosphere(WorldClock &clock, WeatherState &weather, Vector3 playerPos, bool isOutdoor, float dt)
{
    (void)playerPos;

    if (clock.dayDurationSec > 0.0f)
        AdvanceWorldClock(clock, (24.0f / clock.dayDurationSec) * dt);

    weather.changeTimer -= dt;
    if (weather.changeTimer <= 0.0f)
        ToggleWeather(weather);

    float targetIntensity = (weather.type == WeatherType::Rain) ? 1.0f : 0.0f;
    weather.intensity = Lerp(weather.intensity, targetIntensity, Clamp(dt * 0.85f, 0.0f, 1.0f));

    if (!isOutdoor || weather.intensity <= 0.02f)
        return;

    const float windX = 1.6f;
    for (auto &drop : weather.drops)
    {
        drop.offset.y -= drop.speed * dt;
        drop.offset.x += windX * dt;

        if (drop.offset.y <= 0.0f || drop.offset.x > RAIN_BOX_RADIUS)
            ResetRainDrop(drop, false);
    }
}

TimePhase GetTimePhase(float timeOfDay)
{
    if (timeOfDay >= 5.5f && timeOfDay < 8.0f)
        return TimePhase::Dawn;
    if (timeOfDay >= 8.0f && timeOfDay < 17.5f)
        return TimePhase::Day;
    if (timeOfDay >= 17.5f && timeOfDay < 20.0f)
        return TimePhase::Dusk;
    return TimePhase::Night;
}

const char *GetTimePhaseName(TimePhase phase)
{
    switch (phase)
    {
    case TimePhase::Dawn:
        return "DAWN";
    case TimePhase::Day:
        return "DAY";
    case TimePhase::Dusk:
        return "DUSK";
    case TimePhase::Night:
        return "NIGHT";
    }
    return "DAY";
}

AtmosphereLighting ComputeAtmosphereLighting(const WorldClock &clock, const WeatherState &weather,
                                             Color baseSkyColor, bool isOutdoor)
{
    AtmosphereLighting out{};
    out.phase = GetTimePhase(clock.timeOfDay);
    out.isNight = (out.phase == TimePhase::Night);

    // Sample outdoor keyframe curve
    const size_t keyCount = sizeof(OUTDOOR_KEYS) / sizeof(OUTDOOR_KEYS[0]);
    SkyKeyframe k0 = OUTDOOR_KEYS[0];
    SkyKeyframe k1 = OUTDOOR_KEYS[keyCount - 1];
    float localT = 0.0f;

    for (size_t i = 0; i + 1 < keyCount; ++i)
    {
        if (clock.timeOfDay >= OUTDOOR_KEYS[i].hour && clock.timeOfDay <= OUTDOOR_KEYS[i + 1].hour)
        {
            k0 = OUTDOOR_KEYS[i];
            k1 = OUTDOOR_KEYS[i + 1];
            float span = k1.hour - k0.hour;
            localT = (span > 0.0001f) ? (clock.timeOfDay - k0.hour) / span : 0.0f;
            break;
        }
    }

    Color cycleSky = LerpColor(k0.sky, k1.sky, localT);
    Color cycleTint = LerpColor(k0.tint, k1.tint, localT);
    float cycleBright = Lerp(k0.brightness, k1.brightness, localT);

    if (isOutdoor)
    {
        // Blend zone base hue gently with time-of-day sky
        out.skyColor = LerpColor(cycleSky, baseSkyColor, 0.18f);
        out.ambientTint = cycleTint;
        out.ambientBrightness = cycleBright;
        out.fogDensity = out.isNight ? 0.35f : 0.10f;

        if (weather.intensity > 0.01f)
        {
            Color stormSky = {48, 58, 68, 255};
            if (out.isNight)
                stormSky = {14, 18, 28, 255};
            out.skyColor = LerpColor(out.skyColor, stormSky, weather.intensity * 0.65f);
            out.ambientTint = LerpColor(out.ambientTint, {185, 200, 215, 255}, weather.intensity * 0.45f);
            out.ambientBrightness *= (1.0f - weather.intensity * 0.25f);
            out.fogDensity += weather.intensity * 0.35f;
        }
    }
    else
    {
        // Indoor crypt: dim by default, noticeably darker and colder at night
        float indoorBright = Lerp(0.28f, 0.56f, cycleBright);
        out.skyColor = LerpColor({8, 10, 16, 255}, baseSkyColor, indoorBright);
        out.ambientTint = LerpColor({155, 175, 215, 255}, {230, 232, 238, 255}, cycleBright);
        out.ambientBrightness = indoorBright;
        out.fogDensity = out.isNight ? 0.42f : 0.24f;
    }

    return out;
}

Color ApplyAmbientLighting(Color baseColor, const AtmosphereLighting &lighting, float fireBoost)
{
    float b = lighting.ambientBrightness;
    float r = static_cast<float>(baseColor.r) * (static_cast<float>(lighting.ambientTint.r) / 255.0f) * b;
    float g = static_cast<float>(baseColor.g) * (static_cast<float>(lighting.ambientTint.g) / 255.0f) * b;
    float bl = static_cast<float>(baseColor.b) * (static_cast<float>(lighting.ambientTint.b) / 255.0f) * b;

    if (fireBoost > 0.001f)
    {
        // Warm amber/orange brazier firelight illuminating nearby surfaces
        float fb = Clamp(fireBoost, 0.0f, 1.2f);
        r += static_cast<float>(baseColor.r) * 0.95f * fb + 34.0f * fb;
        g += static_cast<float>(baseColor.g) * 0.62f * fb + 14.0f * fb;
        bl += static_cast<float>(baseColor.b) * 0.28f * fb;
    }

    Color out;
    out.r = static_cast<unsigned char>(Clamp(r, 0.0f, 255.0f));
    out.g = static_cast<unsigned char>(Clamp(g, 0.0f, 255.0f));
    out.b = static_cast<unsigned char>(Clamp(bl, 0.0f, 255.0f));
    out.a = baseColor.a;
    return out;
}

void DrawWeather3D(const WeatherState &weather, Vector3 playerPos, bool isOutdoor)
{
    if (!isOutdoor || weather.intensity <= 0.02f)
        return;

    int activeDrops = static_cast<int>(weather.drops.size() * weather.intensity);
    Color rainColor = Fade({180, 205, 235, 255}, 0.45f * weather.intensity);

    for (int i = 0; i < activeDrops; ++i)
    {
        const RainDrop &drop = weather.drops[static_cast<size_t>(i)];
        Vector3 top = {playerPos.x + drop.offset.x, drop.offset.y, playerPos.z + drop.offset.z};
        Vector3 bottom = {top.x - 0.05f, top.y - drop.length, top.z};
        DrawLine3D(top, bottom, rainColor);
    }
}

void DrawAtmosphericMotes(Vector3 playerPos, int zoneStyle, float timeSec, bool isNight)
{
    constexpr int MOTE_COUNT = 56;
    constexpr float SPAN = 18.0f;

    for (int i = 0; i < MOTE_COUNT; ++i)
    {
        float fi = static_cast<float>(i);
        float hx = fmodf(sinf(fi * 12.9898f) * 43758.5453f, 1.0f);
        float hz = fmodf(sinf(fi * 78.233f) * 24634.6345f, 1.0f);
        float hy = fmodf(sinf(fi * 39.425f) * 18421.1234f, 1.0f);
        if (hx < 0.0f)
            hx += 1.0f;
        if (hz < 0.0f)
            hz += 1.0f;
        if (hy < 0.0f)
            hy += 1.0f;

        // World-anchored repeating cell around player so motes drift naturally as you walk
        float cellX = floorf(playerPos.x / SPAN) * SPAN + (hx - 0.5f) * SPAN;
        float cellZ = floorf(playerPos.z / SPAN) * SPAN + (hz - 0.5f) * SPAN;
        if (cellX - playerPos.x > SPAN * 0.5f)
            cellX -= SPAN;
        else if (cellX - playerPos.x < -SPAN * 0.5f)
            cellX += SPAN;
        if (cellZ - playerPos.z > SPAN * 0.5f)
            cellZ -= SPAN;
        else if (cellZ - playerPos.z < -SPAN * 0.5f)
            cellZ += SPAN;

        float driftX = sinf(timeSec * (0.45f + hy * 0.4f) + fi * 1.7f) * 0.55f;
        float driftZ = cosf(timeSec * (0.40f + hx * 0.4f) + fi * 2.1f) * 0.55f;
        float y = 0.35f + hy * 3.65f;
        float sz = 0.032f;
        Color col = Fade(Color{195, 200, 215, 255}, 0.40f);

        if (zoneStyle == 1)
        {
            // Drowned Catacombs: damp emerald-teal mist spores & drifting water sheen
            y = 0.45f + hy * 2.8f + sinf(timeSec * 1.6f + fi) * 0.32f;
            float glow = 0.50f + 0.50f * sinf(timeSec * 3.0f + fi * 2.1f);
            col = Fade(Color{115, 225, 195, 255}, (isNight ? 0.72f : 0.48f) * glow);
            sz = 0.042f;
        }
        else if (zoneStyle == 2)
        {
            // Ossuary Vaults: swirling violet-silver spectral bone-ash wisps
            y = fmodf(hy * 4.0f + timeSec * (0.24f + hx * 0.18f), 4.0f) + 0.20f;
            float fade = sinf(Clamp(y / 4.0f, 0.0f, 1.0f) * PI);
            col = Fade((i % 2 == 0) ? Color{195, 130, 255, 255} : Color{215, 205, 225, 255}, 0.58f * fade);
            sz = 0.038f;
        }
        else if (zoneStyle == 3)
        {
            // Molten Sanctum: rising blazing orange-gold lava cinders filling the halls!
            y = fmodf(hy * 4.2f + timeSec * (0.65f + hx * 0.45f), 4.2f) + 0.12f;
            float fade = sinf(Clamp(y / 4.2f, 0.0f, 1.0f) * PI);
            col = Fade((i % 3 == 0) ? Color{255, 225, 95, 255} : Color{255, 110, 35, 255}, 0.82f * fade);
            sz = 0.044f;
        }
        else
        {
            // Sunken Crypt: drifting cold slate-blue subterranean dust
            y = 0.35f + fmodf(hy * 3.8f + sinf(timeSec * 0.5f + fi) * 0.25f + 3.8f, 3.8f);
            col = Fade(Color{178, 198, 228, 255}, 0.36f);
            sz = 0.032f;
        }

        DrawCube({cellX + driftX, y, cellZ + driftZ}, sz, sz, sz, col);
    }
}
