#include "lighting.h"
#include "world.h"
#include <raymath.h>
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
            sys.portalReady = true;
        }
    }

    Image whiteImg = GenImageColor(2, 2, WHITE);
    sys.whiteTex = LoadTextureFromImage(whiteImg);
    UnloadImage(whiteImg);
}

void UnloadLightingSystem(LightingSystem &sys)
{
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

void SetPortalShaderUniforms(const LightingSystem &sys, float timeSec, bool isReturn)
{
    if (!sys.portalReady)
        return;

    float portalTime = timeSec * 0.72f;
    if (sys.locPortalTime >= 0)
        SetShaderValue(sys.portalShader, sys.locPortalTime, &portalTime, SHADER_UNIFORM_FLOAT);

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
                            const std::vector<FireLight> *extraLights)
{
    if (!sys.ready)
        return;

    float viewPos[3] = {camera.position.x, camera.position.y, camera.position.z};
    SetShaderValue(sys.shader, sys.locViewPos, viewPos, SHADER_UNIFORM_VEC3);

    float ambientCol[3] = {
        static_cast<float>(atmo.ambientTint.r) / 255.0f,
        static_cast<float>(atmo.ambientTint.g) / 255.0f,
        static_cast<float>(atmo.ambientTint.b) / 255.0f};
    SetShaderValue(sys.shader, sys.locAmbientColor, ambientCol, SHADER_UNIFORM_VEC3);

    // Rich ambient contrast: bright readable day, dark oppressive night where firelight shines
    float ambientStrength = world.theme.isOutdoor
                                ? Lerp(0.16f, 0.56f, Clamp(atmo.ambientBrightness, 0.0f, 1.0f))
                                : Lerp(0.11f, 0.28f, Clamp(atmo.ambientBrightness, 0.0f, 1.0f));
    SetShaderValue(sys.shader, sys.locAmbientStrength, &ambientStrength, SHADER_UNIFORM_FLOAT);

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
        sunIntensity = world.theme.isOutdoor ? (golden ? 0.62f : 0.78f) : 0.16f;
        if (world.theme.isOutdoor)
            sunIntensity *= (1.0f - weather.intensity * 0.55f);
    }
    else
    {
        sunDir = Vector3Normalize({0.35f, -0.78f, -0.45f});
        sunCol[0] = 0.52f;
        sunCol[1] = 0.66f;
        sunCol[2] = 0.95f;
        sunIntensity = world.theme.isOutdoor ? 0.24f : 0.08f;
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
                           ? (atmo.isNight ? 0.052f : 0.018f)
                           : (atmo.isNight ? 0.062f : 0.040f);
    if (world.theme.isOutdoor)
        fogDensity += weather.intensity * 0.032f;
    SetShaderValue(sys.shader, sys.locFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);

    // Collect dynamic point lights: lit Braziers, glowing Portals, and subtle close-range night eye rim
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
        Vector3 lpos = {brazier.position.x, 1.55f, brazier.position.z};
        lights.push_back({lpos,
                          {1.0f * flick, 0.56f * flick, 0.20f * flick},
                          brazier.lightRadius * 1.45f * (0.45f + 0.55f * strength) * (0.92f + 0.08f * sinf(timeSec * 11.2f + brazier.flickerPhase)),
                          Vector3DistanceSqr(lpos, camera.position)});
    }

    for (const auto &portal : world.portals)
    {
        float pulse = 0.85f + 0.15f * sinf(timeSec * 3.5f);
        Vector3 lpos = {portal.position.x, 1.4f, portal.position.z};
        Vector3 pCol = portal.isReturn
                           ? Vector3{0.68f * pulse, 0.30f * pulse, 1.0f * pulse}
                           : Vector3{0.26f * pulse, 0.78f * pulse, 1.0f * pulse};
        lights.push_back({lpos, pCol, 6.2f, Vector3DistanceSqr(lpos, camera.position)});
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

    // Subtle close-range visibility aura around player so unlit corridors remain navigable
    lights.push_back({camera.position,
                      atmo.isNight ? Vector3{0.22f, 0.25f, 0.34f} : Vector3{0.14f, 0.14f, 0.14f},
                      3.6f,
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
