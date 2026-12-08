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
    Texture2D whiteTex{};
};

void InitLightingSystem(LightingSystem &sys);
void UnloadLightingSystem(LightingSystem &sys);
void ApplyLightingShaderToModel(const LightingSystem &sys, Model &model);
void SetLightingModelIdentity(const LightingSystem &sys);
void SetLightingSurfaceDetail(const LightingSystem &sys, float detail);
void SetPortalShaderUniforms(const LightingSystem &sys, float timeSec, bool isReturn);
void UpdateLightingUniforms(const LightingSystem &sys, const WorldClock &clock,
                            const WeatherState &weather, const AtmosphereLighting &atmo,
                            const Camera3D &camera, const World &world, float timeSec,
                            const std::vector<FireLight> *extraLights = nullptr);
