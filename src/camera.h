#pragma once
#include <raylib.h>

struct GameCamera
{
    Camera3D playerCamera;
    float mouseSensitivity;
    float pitch;
    float yaw;
    float kickPitchDeg;
    float kickRollDeg;
};

void InitGameCamera(GameCamera &cam, Vector3 startPosition);
void AddCameraKick(GameCamera &cam, float pitchDeg, float rollDeg);
void UpdateGameCamera(GameCamera &cam, Vector3 targetEyePos, float dt);
Vector3 GetCameraForward(const GameCamera &cam);
Vector3 GetCameraRight(const GameCamera &cam);
