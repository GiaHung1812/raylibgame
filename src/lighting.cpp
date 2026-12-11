#include "lighting.h"
#include "world.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
struct LightEntry
{
    Vector3 pos;
    Vector3 color;
    float radius;
    float distSq;
};

Texture2D GenRadialSoftTexture(bool isShadow)
{
    constexpr int S = 64;
    Image img = GenImageColor(S, S, BLANK);
    for (int y = 0; y < S; ++y)
    {
        for (int x = 0; x < S; ++x)
        {
            float nx = ((static_cast<float>(x) + 0.5f) / static_cast<float>(S)) * 2.0f - 1.0f;
            float ny = ((static_cast<float>(y) + 0.5f) / static_cast<float>(S)) * 2.0f - 1.0f;
            float r = sqrtf(nx * nx + ny * ny);
            float alpha = 0.0f;
            if (r < 1.0f)
            {
                if (isShadow)
                {
                    float t = Clamp(1.0f - r, 0.0f, 1.0f);
                    alpha = t * t * (3.0f - 2.0f * t);
                    alpha = powf(alpha, 1.45f);
                }
                else
                {
                    float gauss = expf(-r * r * 4.4f);
                    float edgeFade = Clamp((1.0f - r) * 2.8f, 0.0f, 1.0f);
                    alpha = Clamp(gauss * edgeFade, 0.0f, 1.0f);
                }
            }
            unsigned char aByte = static_cast<unsigned char>(Clamp(alpha * 255.0f, 0.0f, 255.0f));
            unsigned char rgb = isShadow ? 0 : 255;
            ImageDrawPixel(&img, x, y, Color{rgb, rgb, rgb, aByte});
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}
} // namespace

void InitLightingSystem(LightingSystem &sys)
{
    sys = {};

    if (FileExists("assets/shaders/world.vs") && FileExists("assets/shaders/world.fs"))
    {
        sys.shader = LoadShader("assets/shaders/world.vs", "assets/shaders/world.fs");
        if (sys.shader.id != 0)
        {
            sys.shader.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(sys.shader, "matModel");
            sys.shader.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(sys.shader, "viewPos");

            sys.locViewPos = sys.shader.locs[SHADER_LOC_VECTOR_VIEW];
            sys.locAmbientColor = GetShaderLocation(sys.shader, "ambientColor");
            sys.locAmbientStrength = GetShaderLocation(sys.shader, "ambientStrength");
            sys.locSunDir = GetShaderLocation(sys.shader, "sunDir");
            sys.locSunColor = GetShaderLocation(sys.shader, "sunColor");
            sys.locSunIntensity = GetShaderLocation(sys.shader, "sunIntensity");
            sys.locFogColor = GetShaderLocation(sys.shader, "fogColor");
            sys.locFogDensity = GetShaderLocation(sys.shader, "fogDensity");
            sys.locSurfaceDetail = GetShaderLocation(sys.shader, "surfaceDetail");
            sys.locWetness = GetShaderLocation(sys.shader, "wetness");
            sys.locTime = GetShaderLocation(sys.shader, "u_time");
            sys.locLightCount = GetShaderLocation(sys.shader, "lightCount");
            sys.locLightPos = GetShaderLocation(sys.shader, "lightPos");
            sys.locLightColor = GetShaderLocation(sys.shader, "lightColor");
            sys.locLightRadius = GetShaderLocation(sys.shader, "lightRadius");

            sys.ready = true;
            SetLightingSurfaceDetail(sys, 1.0f);
        }
    }

    if (FileExists("assets/shaders/cutout.fs"))
    {
        sys.cutoutShader = LoadShader(nullptr, "assets/shaders/cutout.fs");
        sys.cutoutReady = (sys.cutoutShader.id != 0);
    }

    if (FileExists("assets/shaders/portal.fs"))
    {
        sys.portalShader = LoadShader(nullptr, "assets/shaders/portal.fs");
        if (sys.portalShader.id != 0)
        {
            sys.locPortalTime = GetShaderLocation(sys.portalShader, "u_time");
            sys.locPortalColorA = GetShaderLocation(sys.portalShader, "u_colorA");
            sys.locPortalColorB = GetShaderLocation(sys.portalShader, "u_colorB");
            sys.locPortalOpen = GetShaderLocation(sys.portalShader, "u_openAmount");
            sys.portalReady = true;
        }
    }

    if (FileExists("assets/shaders/skybox.vs") && FileExists("assets/shaders/skybox.fs"))
    {
        sys.skyboxShader = LoadShader("assets/shaders/skybox.vs", "assets/shaders/skybox.fs");
        if (sys.skyboxShader.id != 0)
        {
            sys.skyboxModel = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
            sys.skyboxModel.materials[0].shader = sys.skyboxShader;
            sys.locSkyTime = GetShaderLocation(sys.skyboxShader, "u_time");
            sys.locSkyColor = GetShaderLocation(sys.skyboxShader, "u_skyColor");
            sys.locSkySunDir = GetShaderLocation(sys.skyboxShader, "u_sunDir");
            sys.locSkyIsNight = GetShaderLocation(sys.skyboxShader, "u_isNight");
            sys.locSkyRain = GetShaderLocation(sys.skyboxShader, "u_rain");
            sys.locSkyLightning = GetShaderLocation(sys.skyboxShader, "u_lightning");
            sys.skyboxReady = true;
        }
    }

    if (FileExists("assets/shaders/world.vs") && FileExists("assets/shaders/water.fs"))
    {
        sys.waterShader = LoadShader("assets/shaders/world.vs", "assets/shaders/water.fs");
        if (sys.waterShader.id != 0)
        {
            sys.waterShader.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(sys.waterShader, "matModel");
            sys.waterModel = LoadModelFromMesh(GenMeshPlane(240.0f, 240.0f, 1, 1));
            sys.waterModel.materials[0].shader = sys.waterShader;
            sys.locWaterTime = GetShaderLocation(sys.waterShader, "u_time");
            sys.locWaterViewPos = GetShaderLocation(sys.waterShader, "viewPos");
            sys.locWaterSunDir = GetShaderLocation(sys.waterShader, "sunDir");
            sys.locWaterSunColor = GetShaderLocation(sys.waterShader, "sunColor");
            sys.locWaterSunIntensity = GetShaderLocation(sys.waterShader, "sunIntensity");
            sys.locWaterFogColor = GetShaderLocation(sys.waterShader, "fogColor");
            sys.locWaterFogDensity = GetShaderLocation(sys.waterShader, "fogDensity");
            sys.locWaterIsNight = GetShaderLocation(sys.waterShader, "u_isNight");
            sys.waterReady = true;
        }
    }

    Image whiteImg = GenImageColor(2, 2, WHITE);
    sys.whiteTex = LoadTextureFromImage(whiteImg);
    UnloadImage(whiteImg);

    if (FileExists("assets/textures/gradientCircle.png"))
    {
        sys.glowTex = LoadTexture("assets/textures/gradientCircle.png");
        if (sys.glowTex.id != 0)
            SetTextureFilter(sys.glowTex, TEXTURE_FILTER_BILINEAR);
    }
    else
    {
        sys.glowTex = GenRadialSoftTexture(false);
    }

    if (FileExists("assets/textures/shadow_decal.png"))
    {
        sys.shadowTex = LoadTexture("assets/textures/shadow_decal.png");
        if (sys.shadowTex.id != 0)
            SetTextureFilter(sys.shadowTex, TEXTURE_FILTER_BILINEAR);
    }
    else
    {
        sys.shadowTex = GenRadialSoftTexture(true);
    }
}

void UnloadLightingSystem(LightingSystem &sys)
{
    if (sys.glowTex.id != 0)
        UnloadTexture(sys.glowTex);
    if (sys.shadowTex.id != 0)
        UnloadTexture(sys.shadowTex);
    if (sys.waterReady)
    {
        UnloadModel(sys.waterModel);
        UnloadShader(sys.waterShader);
    }
    if (sys.skyboxReady)
    {
        UnloadModel(sys.skyboxModel);
        UnloadShader(sys.skyboxShader);
    }
    if (sys.ready && sys.shader.id != 0)
        UnloadShader(sys.shader);
    if (sys.cutoutReady && sys.cutoutShader.id != 0)
        UnloadShader(sys.cutoutShader);
    if (sys.portalReady && sys.portalShader.id != 0)
        UnloadShader(sys.portalShader);
    if (sys.whiteTex.id != 0)
        UnloadTexture(sys.whiteTex);
    sys = {};
}

void ApplyLightingShaderToModel(const LightingSystem &sys, Model &model)
{
    if (!sys.ready || model.materialCount <= 0)
        return;

    for (int i = 0; i < model.materialCount; ++i)
        model.materials[i].shader = sys.shader;
}

void SetLightingModelIdentity(const LightingSystem &sys)
{
    if (!sys.ready || sys.shader.locs[SHADER_LOC_MATRIX_MODEL] < 0)
        return;
    SetShaderValueMatrix(sys.shader, sys.shader.locs[SHADER_LOC_MATRIX_MODEL], MatrixIdentity());
}

void SetLightingSurfaceDetail(const LightingSystem &sys, float detail)
{
    if (!sys.ready || sys.locSurfaceDetail < 0)
        return;
    SetShaderValue(sys.shader, sys.locSurfaceDetail, &detail, SHADER_UNIFORM_FLOAT);
}

void SetPortalShaderUniforms(const LightingSystem &sys, float timeSec, bool isReturn, float openAmount)
{
    if (!sys.portalReady)
        return;

    float portalTime = timeSec * 0.72f;
    if (sys.locPortalTime >= 0)
        SetShaderValue(sys.portalShader, sys.locPortalTime, &portalTime, SHADER_UNIFORM_FLOAT);
    float openClamped = Clamp(openAmount, 0.12f, 1.0f);
    if (sys.locPortalOpen >= 0)
        SetShaderValue(sys.portalShader, sys.locPortalOpen, &openClamped, SHADER_UNIFORM_FLOAT);

    // Forward portals glow deep ocean-blue -> arcane cyan; Return portals glow indigo -> violet
    float colA[3] = {0.04f, 0.24f, 0.58f};
    float colB[3] = {0.32f, 0.92f, 1.00f};
    if (isReturn)
    {
        colA[0] = 0.24f;
        colA[1] = 0.06f;
        colA[2] = 0.48f;
        colB[0] = 0.78f;
        colB[1] = 0.42f;
        colB[2] = 1.00f;
    }

    if (sys.locPortalColorA >= 0)
        SetShaderValue(sys.portalShader, sys.locPortalColorA, colA, SHADER_UNIFORM_VEC3);
    if (sys.locPortalColorB >= 0)
        SetShaderValue(sys.portalShader, sys.locPortalColorB, colB, SHADER_UNIFORM_VEC3);
}

void UpdateLightingUniforms(const LightingSystem &sys, const WorldClock &clock,
                            const WeatherState &weather, const AtmosphereLighting &atmo,
                            const Camera3D &camera, const World &world, float timeSec,
                            const std::vector<FireLight> *extraLights, float lightningFlash)
{
    if (!sys.ready)
        return;

    float viewPos[3] = {camera.position.x, camera.position.y, camera.position.z};
    SetShaderValue(sys.shader, sys.locViewPos, viewPos, SHADER_UNIFORM_VEC3);

    float ambientCol[3] = {
        static_cast<float>(atmo.ambientTint.r) / 255.0f,
        static_cast<float>(atmo.ambientTint.g) / 255.0f,
        static_cast<float>(atmo.ambientTint.b) / 255.0f};
    float flash = world.theme.isOutdoor ? Clamp(lightningFlash, 0.0f, 1.0f) : 0.0f;
    ambientCol[0] = Clamp(ambientCol[0] + flash * 0.45f, 0.0f, 1.35f);
    ambientCol[1] = Clamp(ambientCol[1] + flash * 0.55f, 0.0f, 1.35f);
    ambientCol[2] = Clamp(ambientCol[2] + flash * 0.75f, 0.0f, 1.45f);
    SetShaderValue(sys.shader, sys.locAmbientColor, ambientCol, SHADER_UNIFORM_VEC3);

    // Moody dark-fantasy contrast: atmospheric darkness where firelight shines, yet masonry stays legible
    float ambientStrength = world.theme.isOutdoor
                                ? Lerp(0.25f, 0.66f, Clamp(atmo.ambientBrightness, 0.0f, 1.0f))
                                : Lerp(0.20f, 0.39f, Clamp(atmo.ambientBrightness, 0.0f, 1.0f));
    ambientStrength += flash * 0.42f;
    SetShaderValue(sys.shader, sys.locAmbientStrength, &ambientStrength, SHADER_UNIFORM_FLOAT);

    // Wetness & time uniforms for procedural rain-slick floor reflections & damp dungeon sheen
    float wetness = world.theme.isOutdoor ? (0.32f + weather.intensity * 0.68f) : 0.22f;
    if (sys.locWetness >= 0)
        SetShaderValue(sys.shader, sys.locWetness, &wetness, SHADER_UNIFORM_FLOAT);
    if (sys.locTime >= 0)
        SetShaderValue(sys.shader, sys.locTime, &timeSec, SHADER_UNIFORM_FLOAT);

    // Sun arcs across sky from 6:00 -> 18:00; cool moonlight takes over at night
    Vector3 sunDir{};
    float sunCol[3] = {1.0f, 0.96f, 0.88f};
    float sunIntensity = 0.0f;

    if (!atmo.isNight)
    {
        float dayU = Clamp((clock.timeOfDay - 5.5f) / 14.5f, 0.0f, 1.0f);
        float elev = sinf(dayU * PI) * 0.82f + 0.18f;
        float horiz = cosf(dayU * PI);
        sunDir = Vector3Normalize({-horiz, -elev, -0.35f});

        bool golden = (atmo.phase == TimePhase::Dawn || atmo.phase == TimePhase::Dusk);
        if (golden)
        {
            sunCol[0] = 1.0f;
            sunCol[1] = 0.64f;
            sunCol[2] = 0.36f;
        }
        sunIntensity = world.theme.isOutdoor ? (golden ? 0.66f : 0.82f) : 0.22f;
        if (world.theme.isOutdoor)
            sunIntensity *= (1.0f - weather.intensity * 0.48f);
    }
    else
    {
        sunDir = Vector3Normalize({0.35f, -0.78f, -0.45f});
        sunCol[0] = 0.54f;
        sunCol[1] = 0.68f;
        sunCol[2] = 0.96f;
        sunIntensity = world.theme.isOutdoor ? 0.32f : 0.14f;
    }

    float sunDirArr[3] = {sunDir.x, sunDir.y, sunDir.z};
    SetShaderValue(sys.shader, sys.locSunDir, sunDirArr, SHADER_UNIFORM_VEC3);
    SetShaderValue(sys.shader, sys.locSunColor, sunCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(sys.shader, sys.locSunIntensity, &sunIntensity, SHADER_UNIFORM_FLOAT);

    // Depth fog color & density
    float fogCol[3] = {
        static_cast<float>(atmo.skyColor.r) / 255.0f,
        static_cast<float>(atmo.skyColor.g) / 255.0f,
        static_cast<float>(atmo.skyColor.b) / 255.0f};
    SetShaderValue(sys.shader, sys.locFogColor, fogCol, SHADER_UNIFORM_VEC3);

    float fogDensity = world.theme.isOutdoor
                           ? (atmo.isNight ? 0.044f : 0.016f)
                           : (atmo.isNight ? 0.050f : 0.032f);
    if (world.theme.isOutdoor)
        fogDensity += weather.intensity * 0.026f;
    SetShaderValue(sys.shader, sys.locFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);

    // Collect dynamic point lights: lit Braziers, glowing Portals, and player close-range sight lantern
    std::vector<LightEntry> lights;
    lights.reserve(world.braziers.size() + world.portals.size() + 1);

    for (const auto &brazier : world.braziers)
    {
        if (!brazier.isLit)
            continue;
        float strength = Clamp(brazier.flameStrength, 0.2f, 1.0f);
        float flick = (0.92f + 0.08f * sinf(timeSec * 11.2f + brazier.flickerPhase) *
                                   cosf(timeSec * 6.7f + brazier.flickerPhase * 0.5f)) *
                      strength;
        Vector3 lpos = {brazier.position.x, brazier.position.y + 1.55f, brazier.position.z};
        lights.push_back({lpos,
                          {1.15f * flick, 0.68f * flick, 0.26f * flick},
                          brazier.lightRadius * 1.65f * (0.45f + 0.55f * strength) * (0.92f + 0.08f * sinf(timeSec * 11.2f + brazier.flickerPhase)),
                          Vector3DistanceSqr(lpos, camera.position)});
    }

    for (const auto &portal : world.portals)
    {
        float pulse = 0.85f + 0.15f * sinf(timeSec * 3.5f);
        Vector3 lpos = {portal.position.x, portal.position.y + 1.4f, portal.position.z};
        Vector3 pCol = portal.isReturn
                           ? Vector3{0.78f * pulse, 0.36f * pulse, 1.0f * pulse}
                           : Vector3{0.32f * pulse, 0.86f * pulse, 1.0f * pulse};
        lights.push_back({lpos, pCol, 7.2f, Vector3DistanceSqr(lpos, camera.position)});
    }

    if (extraLights != nullptr)
    {
        for (const auto &fl : *extraLights)
        {
            lights.push_back({fl.position,
                              {1.0f, 0.58f, 0.18f},
                              fl.radius,
                              Vector3DistanceSqr(fl.position, camera.position)});
        }
    }

    // Atmospheric close-range visibility aura around player (dark moody corners, legible nearby masonry)
    lights.push_back({camera.position,
                      atmo.isNight ? Vector3{0.28f, 0.32f, 0.42f} : Vector3{0.30f, 0.29f, 0.28f},
                      6.2f,
                      0.0f});

    std::sort(lights.begin(), lights.end(),
              [](const LightEntry &a, const LightEntry &b)
              { return a.distSq < b.distSq; });

    int lightCount = std::min(static_cast<int>(lights.size()), MAX_SHADER_LIGHTS);
    float posArr[MAX_SHADER_LIGHTS * 3] = {};
    float colArr[MAX_SHADER_LIGHTS * 3] = {};
    float radArr[MAX_SHADER_LIGHTS] = {};

    for (int i = 0; i < lightCount; ++i)
    {
        posArr[i * 3 + 0] = lights[static_cast<size_t>(i)].pos.x;
        posArr[i * 3 + 1] = lights[static_cast<size_t>(i)].pos.y;
        posArr[i * 3 + 2] = lights[static_cast<size_t>(i)].pos.z;

        colArr[i * 3 + 0] = lights[static_cast<size_t>(i)].color.x;
        colArr[i * 3 + 1] = lights[static_cast<size_t>(i)].color.y;
        colArr[i * 3 + 2] = lights[static_cast<size_t>(i)].color.z;

        radArr[i] = lights[static_cast<size_t>(i)].radius;
    }

    SetShaderValue(sys.shader, sys.locLightCount, &lightCount, SHADER_UNIFORM_INT);
    if (lightCount > 0)
    {
        SetShaderValueV(sys.shader, sys.locLightPos, posArr, SHADER_UNIFORM_VEC3, lightCount);
        SetShaderValueV(sys.shader, sys.locLightColor, colArr, SHADER_UNIFORM_VEC3, lightCount);
        SetShaderValueV(sys.shader, sys.locLightRadius, radArr, SHADER_UNIFORM_FLOAT, lightCount);
    }
}

void DrawSkyDome3D(const LightingSystem &sys, const WorldClock &clock,
                   const WeatherState &weather, const AtmosphereLighting &atmo,
                   const Camera3D &camera, float timeSec, float lightningFlash)
{
    if (!sys.skyboxReady)
        return;

    Vector3 sunDir{};
    if (!atmo.isNight)
    {
        float dayU = Clamp((clock.timeOfDay - 5.5f) / 14.5f, 0.0f, 1.0f);
        float elev = sinf(dayU * PI) * 0.82f + 0.18f;
        float horiz = cosf(dayU * PI);
        sunDir = Vector3Normalize({-horiz, -elev, -0.35f});
    }
    else
    {
        sunDir = Vector3Normalize({0.35f, -0.78f, -0.45f});
    }

    float skyCol[3] = {
        static_cast<float>(atmo.skyColor.r) / 255.0f,
        static_cast<float>(atmo.skyColor.g) / 255.0f,
        static_cast<float>(atmo.skyColor.b) / 255.0f};
    float sunDirArr[3] = {sunDir.x, sunDir.y, sunDir.z};
    float isNightF = atmo.isNight ? 1.0f : (atmo.phase == TimePhase::Dusk || atmo.phase == TimePhase::Dawn ? 0.35f : 0.0f);
    float rainF = Clamp(weather.intensity, 0.0f, 1.0f);
    float ltF = Clamp(lightningFlash, 0.0f, 1.0f);

    if (sys.locSkyTime >= 0)
        SetShaderValue(sys.skyboxShader, sys.locSkyTime, &timeSec, SHADER_UNIFORM_FLOAT);
    if (sys.locSkyColor >= 0)
        SetShaderValue(sys.skyboxShader, sys.locSkyColor, skyCol, SHADER_UNIFORM_VEC3);
    if (sys.locSkySunDir >= 0)
        SetShaderValue(sys.skyboxShader, sys.locSkySunDir, sunDirArr, SHADER_UNIFORM_VEC3);
    if (sys.locSkyIsNight >= 0)
        SetShaderValue(sys.skyboxShader, sys.locSkyIsNight, &isNightF, SHADER_UNIFORM_FLOAT);
    if (sys.locSkyRain >= 0)
        SetShaderValue(sys.skyboxShader, sys.locSkyRain, &rainF, SHADER_UNIFORM_FLOAT);
    if (sys.locSkyLightning >= 0)
        SetShaderValue(sys.skyboxShader, sys.locSkyLightning, &ltF, SHADER_UNIFORM_FLOAT);

    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    DrawModelEx(sys.skyboxModel, camera.position, {0.0f, 1.0f, 0.0f}, 0.0f, {90.0f, 90.0f, 90.0f}, WHITE);
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}

void DrawOceanWater3D(const LightingSystem &sys, const WorldClock &clock,
                      const WeatherState &weather, const AtmosphereLighting &atmo,
                      const Camera3D &camera, float timeSec, float waterLevel)
{
    if (!sys.waterReady)
        return;

    Vector3 sunDir{};
    float sunCol[3] = {1.0f, 0.96f, 0.88f};
    float sunIntensity = 0.0f;
    if (!atmo.isNight)
    {
        float dayU = Clamp((clock.timeOfDay - 5.5f) / 14.5f, 0.0f, 1.0f);
        float elev = sinf(dayU * PI) * 0.82f + 0.18f;
        float horiz = cosf(dayU * PI);
        sunDir = Vector3Normalize({-horiz, -elev, -0.35f});
        sunIntensity = 0.72f * (1.0f - weather.intensity * 0.50f);
    }
    else
    {
        sunDir = Vector3Normalize({0.35f, -0.78f, -0.45f});
        sunCol[0] = 0.56f;
        sunCol[1] = 0.72f;
        sunCol[2] = 1.0f;
        sunIntensity = 0.42f;
    }

    float viewPos[3] = {camera.position.x, camera.position.y, camera.position.z};
    float sunDirArr[3] = {sunDir.x, sunDir.y, sunDir.z};
    float fogCol[3] = {
        static_cast<float>(atmo.skyColor.r) / 255.0f,
        static_cast<float>(atmo.skyColor.g) / 255.0f,
        static_cast<float>(atmo.skyColor.b) / 255.0f};
    float fogDensity = (atmo.isNight ? 0.052f : 0.018f) + weather.intensity * 0.032f;
    float isNightF = atmo.isNight ? 1.0f : 0.0f;

    if (sys.locWaterTime >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterTime, &timeSec, SHADER_UNIFORM_FLOAT);
    if (sys.locWaterViewPos >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterViewPos, viewPos, SHADER_UNIFORM_VEC3);
    if (sys.locWaterSunDir >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterSunDir, sunDirArr, SHADER_UNIFORM_VEC3);
    if (sys.locWaterSunColor >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterSunColor, sunCol, SHADER_UNIFORM_VEC3);
    if (sys.locWaterSunIntensity >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterSunIntensity, &sunIntensity, SHADER_UNIFORM_FLOAT);
    if (sys.locWaterFogColor >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterFogColor, fogCol, SHADER_UNIFORM_VEC3);
    if (sys.locWaterFogDensity >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
    if (sys.locWaterIsNight >= 0)
        SetShaderValue(sys.waterShader, sys.locWaterIsNight, &isNightF, SHADER_UNIFORM_FLOAT);

    DrawModelEx(sys.waterModel, {0.0f, waterLevel, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {1.0f, 1.0f, 1.0f}, WHITE);
}

void DrawSoftGlowHalo3D(const LightingSystem &sys, const Camera3D &camera, Vector3 pos, float size, Color color)
{
    if (sys.glowTex.id == 0)
        return;
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    DrawBillboard(camera, sys.glowTex, pos, size, color);
    EndBlendMode();
    rlEnableDepthMask();
}

void DrawSoftShadowDecal3D(const LightingSystem &sys, Vector3 pos, float radius, float alpha)
{
    if (sys.shadowTex.id == 0)
    {
        DrawCylinder({pos.x, pos.y + 0.005f, pos.z}, radius, radius, 0.002f, 14, Fade(BLACK, alpha * 0.48f));
        return;
    }

    float y = pos.y + 0.012f;
    Color c = Fade(BLACK, Clamp(alpha, 0.0f, 0.90f));
    rlDisableBackfaceCulling();
    rlSetTexture(sys.shadowTex.id);
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlTexCoord2f(0.0f, 0.0f);
    rlVertex3f(pos.x - radius, y, pos.z - radius);
    rlTexCoord2f(0.0f, 1.0f);
    rlVertex3f(pos.x - radius, y, pos.z + radius);
    rlTexCoord2f(1.0f, 1.0f);
    rlVertex3f(pos.x + radius, y, pos.z + radius);
    rlTexCoord2f(1.0f, 0.0f);
    rlVertex3f(pos.x + radius, y, pos.z - radius);
    rlEnd();
    rlSetTexture(0);
    rlEnableBackfaceCulling();
}
