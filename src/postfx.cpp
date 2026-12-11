#include "postfx.h"
#include <raymath.h>

namespace
{
void EnsureRenderTarget(PostFxSystem &fx, int w, int h)
{
    if (w <= 0 || h <= 0)
        return;
    if (fx.sceneTarget.id != 0 && fx.width == w && fx.height == h)
        return;

    if (fx.sceneTarget.id != 0)
        UnloadRenderTexture(fx.sceneTarget);

    fx.sceneTarget = LoadRenderTexture(w, h);
    if (fx.sceneTarget.id != 0)
    {
        SetTextureFilter(fx.sceneTarget.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(fx.sceneTarget.texture, TEXTURE_WRAP_CLAMP);
        fx.width = w;
        fx.height = h;
    }
}
} // namespace

void InitPostFx(PostFxSystem &fx, int width, int height)
{
    fx = {};
    if (FileExists("assets/shaders/post.fs"))
    {
        fx.postShader = LoadShader(nullptr, "assets/shaders/post.fs");
        if (fx.postShader.id != 0)
        {
            fx.locResolution = GetShaderLocation(fx.postShader, "u_resolution");
            fx.locTime = GetShaderLocation(fx.postShader, "u_time");
            fx.locVisualMode = GetShaderLocation(fx.postShader, "u_visualMode");
            fx.locAberration = GetShaderLocation(fx.postShader, "u_aberration");
            fx.locPortalWarp = GetShaderLocation(fx.postShader, "u_portalWarp");
            fx.locLowHealth = GetShaderLocation(fx.postShader, "u_lowHealth");
            fx.locLightning = GetShaderLocation(fx.postShader, "u_lightning");
            fx.locFadeBlack = GetShaderLocation(fx.postShader, "u_fadeBlack");
            fx.locLetterbox = GetShaderLocation(fx.postShader, "u_letterbox");
            fx.locDesat = GetShaderLocation(fx.postShader, "u_desat");
        }
    }

    EnsureRenderTarget(fx, width, height);
    fx.ready = (fx.sceneTarget.id != 0 && fx.postShader.id != 0);
}

void UnloadPostFx(PostFxSystem &fx)
{
    if (fx.sceneTarget.id != 0)
        UnloadRenderTexture(fx.sceneTarget);
    if (fx.postShader.id != 0)
        UnloadShader(fx.postShader);
    fx = {};
}

bool BeginPostFxScene(PostFxSystem &fx, Color clearColor)
{
    if (!fx.ready)
        return false;

    EnsureRenderTarget(fx, GetScreenWidth(), GetScreenHeight());
    if (fx.sceneTarget.id == 0)
        return false;

    BeginTextureMode(fx.sceneTarget);
    ClearBackground(clearColor);
    return true;
}

void EndPostFxScene(PostFxSystem &fx)
{
    if (!fx.ready || fx.sceneTarget.id == 0)
        return;
    EndTextureMode();
}

void DrawPostFxComposite(const PostFxSystem &fx, float timeSec, int visualMode,
                         float aberration, float portalWarp, float lowHealth, float lightning,
                         float fadeBlack, float letterbox, float desaturate)
{
    if (!fx.ready || fx.sceneTarget.id == 0)
        return;

    float res[2] = {static_cast<float>(fx.width), static_cast<float>(fx.height)};
    int clampedMode = (visualMode < 0) ? 0 : ((visualMode > 2) ? 2 : visualMode);
    float ab = Clamp(aberration, 0.0f, 1.5f);
    float pw = Clamp(portalWarp, 0.0f, 1.0f);
    float lh = Clamp(lowHealth, 0.0f, 1.0f);
    float lt = Clamp(lightning, 0.0f, 1.0f);
    float fb = Clamp(fadeBlack, 0.0f, 1.0f);
    float lb = Clamp(letterbox, 0.0f, 0.16f);
    float ds = Clamp(desaturate, 0.0f, 1.0f);

    if (fx.locResolution >= 0)
        SetShaderValue(fx.postShader, fx.locResolution, res, SHADER_UNIFORM_VEC2);
    if (fx.locTime >= 0)
        SetShaderValue(fx.postShader, fx.locTime, &timeSec, SHADER_UNIFORM_FLOAT);
    if (fx.locVisualMode >= 0)
        SetShaderValue(fx.postShader, fx.locVisualMode, &clampedMode, SHADER_UNIFORM_INT);
    if (fx.locAberration >= 0)
        SetShaderValue(fx.postShader, fx.locAberration, &ab, SHADER_UNIFORM_FLOAT);
    if (fx.locPortalWarp >= 0)
        SetShaderValue(fx.postShader, fx.locPortalWarp, &pw, SHADER_UNIFORM_FLOAT);
    if (fx.locLowHealth >= 0)
        SetShaderValue(fx.postShader, fx.locLowHealth, &lh, SHADER_UNIFORM_FLOAT);
    if (fx.locLightning >= 0)
        SetShaderValue(fx.postShader, fx.locLightning, &lt, SHADER_UNIFORM_FLOAT);
    if (fx.locFadeBlack >= 0)
        SetShaderValue(fx.postShader, fx.locFadeBlack, &fb, SHADER_UNIFORM_FLOAT);
    if (fx.locLetterbox >= 0)
        SetShaderValue(fx.postShader, fx.locLetterbox, &lb, SHADER_UNIFORM_FLOAT);
    if (fx.locDesat >= 0)
        SetShaderValue(fx.postShader, fx.locDesat, &ds, SHADER_UNIFORM_FLOAT);

    Rectangle src = {0.0f, 0.0f, static_cast<float>(fx.sceneTarget.texture.width),
                     -static_cast<float>(fx.sceneTarget.texture.height)};
    Rectangle dst = {0.0f, 0.0f, static_cast<float>(GetScreenWidth()),
                     static_cast<float>(GetScreenHeight())};

    BeginShaderMode(fx.postShader);
    DrawTexturePro(fx.sceneTarget.texture, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
    EndShaderMode();
}

const char *GetVisualModeName(int mode)
{
    switch (mode)
    {
    case 1:
        return "Modern Dark-Fantasy Glow";
    case 2:
        return "Heavy PS1 Retro Dither";
    default:
        return "Hybrid (Glow + PS1 Dither)";
    }
}
