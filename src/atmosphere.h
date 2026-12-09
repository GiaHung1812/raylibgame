#pragma once

#include <raylib.h>
#include <vector>

enum class TimePhase
{
    Dawn,
    Day,
    Dusk,
    Night
};

enum class WeatherType
{
    Clear,
    Rain
};

struct WorldClock
{
    float timeOfDay = 8.5f;        // 0.0 .. 24.0 hours
    float dayDurationSec = 180.0f; // Real seconds per full 24h cycle
    int dayCount = 1;
};

struct RainDrop
{
    Vector3 offset{}; // Relative to player XZ, absolute Y above ground
    float speed = 18.0f;
    float length = 0.55f;
};

struct WeatherState
{
    WeatherType type = WeatherType::Clear;
    float intensity = 0.0f;     // 0.0 (clear) .. 1.0 (full rain)
    float changeTimer = 55.0f;  // Seconds until next automatic weather shift
    std::vector<RainDrop> drops;
};

struct FireLight
{
    Vector3 position{};
    float radius = 6.5f;
};

struct AtmosphereLighting
{
    Color skyColor = {20, 24, 34, 255};
    Color ambientTint = WHITE;
    float ambientBrightness = 1.0f;
    float fogDensity = 0.0f;
    TimePhase phase = TimePhase::Day;
    bool isNight = false;
};

void InitAtmosphere(WorldClock &clock, WeatherState &weather);
void AdvanceWorldClock(WorldClock &clock, float deltaHours);
void ToggleWeather(WeatherState &weather);
void UpdateAtmosphere(WorldClock &clock, WeatherState &weather, Vector3 playerPos, bool isOutdoor, float dt);
TimePhase GetTimePhase(float timeOfDay);
const char *GetTimePhaseName(TimePhase phase);
AtmosphereLighting ComputeAtmosphereLighting(const WorldClock &clock, const WeatherState &weather,
                                             Color baseSkyColor, bool isOutdoor);
Color ApplyAmbientLighting(Color baseColor, const AtmosphereLighting &lighting, float fireBoost = 0.0f);
void DrawWeather3D(const WeatherState &weather, Vector3 playerPos, bool isOutdoor);
void DrawAtmosphericMotes(Vector3 playerPos, int zoneStyle, float timeSec, bool isNight);
