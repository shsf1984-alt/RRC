// language: C++, file: sdk.hpp
#pragma once
#include <cstdint>
#include <string>

namespace SDK {
    struct Vector3 {
        float x, y, z;
        Vector3 operator-(const Vector3& o) const { return { x - o.x, y - o.y, z - o.z }; }
        Vector3 operator+(const Vector3& o) const { return { x + o.x, y + o.y, z + o.z }; }
        float Dot(const Vector3& o) const { return x * o.x + y * o.y + z * o.z; }
    };
    struct Vector2 { float x, y; };

    // Камера
    struct BattleCameraModel {
        Vector3 Position; // 0x10
        char pad_0x1C[0x3C - 0x1C];
        Vector3 Forward;  // 0x3C
        Vector3 Right;    // 0x48
        Vector3 Up;       // 0x54
    };

    // Трансформ персонажа
    struct CharacterTransformModel {
        float X; // 0x10
        float Y; // 0x14
        float Z; // 0x18
    };
}