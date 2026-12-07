#include "camera.h"
#include <raymath.h>
#include <cmath>

void InitGameCamera(GameCamera &cam, Vector3 startPosition)
{
    cam.playerCamera = {};
    cam.playerCamera.position = startPosition;
    cam.playerCamera.target = Vector3Add(startPosition, (Vector3){0.0f, 0.0f, -1.0f});
    cam.playerCamera.up = (Vector3){0.0f, 1.0f, 0.0f};
    cam.playerCamera.fovy = 60.0f;
    cam.playerCamera.projection = CAMERA_PERSPECTIVE;

    cam.mouseSensitivity = 0.0025f;
    cam.pitch = 0.0f;
    cam.yaw = 0.0f;
    cam.kickPitchDeg = 0.0f;
    cam.kickRollDeg = 0.0f;
}

void AddCameraKick(GameCamera &cam, float pitchDeg, float rollDeg)
{
    cam.kickPitchDeg = Clamp(cam.kickPitchDeg + pitchDeg, -8.0f, 8.0f);
    cam.kickRollDeg = Clamp(cam.kickRollDeg + rollDeg, -8.0f, 8.0f);
}

void UpdateGameCamera(GameCamera &cam, Vector3 targetEyePos, float dt)
{
    Vector2 mouseDelta = GetMouseDelta();

    cam.yaw += mouseDelta.x * cam.mouseSensitivity;
    cam.pitch -= mouseDelta.y * cam.mouseSensitivity;

    const float maxPitch = 89.0f * DEG2RAD;
    if (cam.pitch > maxPitch)
        cam.pitch = maxPitch;
    if (cam.pitch < -maxPitch)
        cam.pitch = -maxPitch;

    float decay = Clamp(dt * 13.0f, 0.0f, 1.0f);
    cam.kickPitchDeg = Lerp(cam.kickPitchDeg, 0.0f, decay);
    cam.kickRollDeg = Lerp(cam.kickRollDeg, 0.0f, decay);

    float finalPitch = Clamp(cam.pitch + cam.kickPitchDeg * DEG2RAD, -maxPitch, maxPitch);
    Vector3 forward = {
        sinf(cam.yaw) * cosf(finalPitch),
        sinf(finalPitch),
        -cosf(cam.yaw) * cosf(finalPitch)};

    Vector3 worldUp = {0.0f, 1.0f, 0.0f};
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, worldUp));
    Vector3 up = Vector3CrossProduct(right, forward);

    float rollRad = cam.kickRollDeg * DEG2RAD;
    Vector3 tiltedUp = Vector3Add(Vector3Scale(up, cosf(rollRad)), Vector3Scale(right, sinf(rollRad)));

    cam.playerCamera.position = targetEyePos;
    cam.playerCamera.target = Vector3Add(targetEyePos, forward);
    cam.playerCamera.up = tiltedUp;
}

Vector3 GetCameraForward(const GameCamera &cam)
{
    Vector3 fwd = {sinf(cam.yaw), 0.0f, -cosf(cam.yaw)};
    return Vector3Normalize(fwd);
}

Vector3 GetCameraRight(const GameCamera &cam)
{
    Vector3 right = {cosf(cam.yaw), 0.0f, sinf(cam.yaw)};
    return Vector3Normalize(right);
}
