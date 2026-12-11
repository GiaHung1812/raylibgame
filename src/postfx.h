#pragma once

#include <raylib.h>

struct PostFxSystem
{
    RenderTexture2D sceneTarget{};
    Shader postShader{};
    bool ready = false;
    int width = 0;
    int height = 0;

    int locResolution = -1;
    int locTime = -1;
    int locVisualMode = -1;
    int locAberration = -1;
    int locPortalWarp = -1;
    int locLowHealth = -1;
    int locLightning = -1;
    int locFadeBlack = -1;
    int locLetterbox = -1;
    int locDesat = -1;
};

void InitPostFx(PostFxSystem &fx, int width, int height);
void UnloadPostFx(PostFxSystem &fx);
bool BeginPostFxScene(PostFxSystem &fx, Color clearColor);
void EndPostFxScene(PostFxSystem &fx);
void DrawPostFxComposite(const PostFxSystem &fx, float timeSec, int visualMode,
                         float aberration, float portalWarp, float lowHealth, float lightning,
                         float fadeBlack = 0.0f, float letterbox = 0.0f, float desaturate = 0.0f);
const char *GetVisualModeName(int mode);
