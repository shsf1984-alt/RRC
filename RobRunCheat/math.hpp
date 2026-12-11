// language: C++, file: math.hpp
#pragma once
#include "sdk.hpp"
#include <cmath>

struct Math {
    static bool WorldToScreen(const SDK::Vector3& world, const SDK::BattleCameraModel& cam, int screen_w, int screen_h, SDK::Vector2& out) {
        SDK::Vector3 delta = world - cam.Position;

        // Проекция на оси камеры
        float x = delta.Dot(cam.Right);
        float y = delta.Dot(cam.Up);
        float z = delta.Dot(cam.Forward);

        if (z < 0.1f) return false; // Сзади камеры

        // Перспектива (FOV нужно подогнать под игру, обычно 60-90)
        float fov = 75.0f * (3.14159265f / 180.0f);
        float tanHalfFov = tan(fov / 2.0f);

        float screen_x = (screen_w / 2.0f) * (1.0f + (x / z) / (tanHalfFov * (screen_w / screen_h)));
        float screen_y = (screen_h / 2.0f) * (1.0f - (y / z) / tanHalfFov);

        out.x = screen_x;
        out.y = screen_y;
        return true;
    }
};