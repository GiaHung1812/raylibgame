#pragma once

#include <raylib.h>
#include "atmosphere.h"

struct World;

constexpr int MAX_SHADER_LIGHTS = 12;

struct LightingSystem
{
    Shader shader{};
    bool ready = false;

    int locViewPos = -1;
    int locAmbientColor = -1;
    int locAmbientStrength = -1;
    int locSunDir = -1;
    int locSunColor = -1;
    int locSunIntensity = -1;
    int locFogColor = -1;
    int locFogDensity = -1;
    int locSurfaceDetail = -1;
    int locWetness = -1;
    int locTime = -1;
    int locLightCount = -1;
    int locLightPos = -1;
    int locLightColor = -1;
    int locLightRadius = -1;

    Shader cutoutShader{};
    bool cutoutReady = false;

    Shader portalShader{};
    bool portalReady = false;
    int locPortalTime = -1;
    int locPortalColorA = -1;
    int locPortalColorB = -1;
    int locPortalOpen = -1;
    Texture2D whiteTex{};
    Texture2D glowTex{};
    Texture2D shadowTex{};

    Shader skyboxShader{};
    Model skyboxModel{};
    bool skyboxReady = false;
    int locSkyTime = -1;
    int locSkyColor = -1;
    int locSkySunDir = -1;
    int locSkyIsNight = -1;
    int locSkyRain = -1;
    int locSkyLightning = -1;

    Shader waterShader{};
    Model waterModel{};
    bool waterReady = false;
    int locWaterTime = -1;
    int locWaterViewPos = -1;
    int locWaterSunDir = -1;
    int locWaterSunColor = -1;
    int locWaterSunIntensity = -1;
    int locWaterFogColor = -1;
    int locWaterFogDensity = -1;
    int locWaterIsNight = -1;
};

void InitLightingSystem(LightingSystem &sys);
void UnloadLightingSystem(LightingSystem &sys);
void ApplyLightingShaderToModel(const LightingSystem &sys, Model &model);
void SetLightingModelIdentity(const LightingSystem &sys);
void SetLightingSurfaceDetail(const LightingSystem &sys, float detail);
void SetPortalShaderUniforms(const LightingSystem &sys, float timeSec, bool isReturn, float openAmount = 1.0f);
void DrawSoftGlowHalo3D(const LightingSystem &sys, const Camera3D &camera, Vector3 pos, float size, Color color);
void DrawSoftShadowDecal3D(const LightingSystem &sys, Vector3 pos, float radius, float alpha);
void UpdateLightingUniforms(const LightingSystem &sys, const WorldClock &clock,
                            const WeatherState &weather, const AtmosphereLighting &atmo,
                            const Camera3D &camera, const World &world, float timeSec,
                            const std::vector<FireLight> *extraLights = nullptr,
                            float lightningFlash = 0.0f);
void DrawSkyDome3D(const LightingSystem &sys, const WorldClock &clock,
                   const WeatherState &weather, const AtmosphereLighting &atmo,
                   const Camera3D &camera, float timeSec, float lightningFlash = 0.0f);
void DrawOceanWater3D(const LightingSystem &sys, const WorldClock &clock,
                      const WeatherState &weather, const AtmosphereLighting &atmo,
                      const Camera3D &camera, float timeSec, float waterLevel = -0.35f);
