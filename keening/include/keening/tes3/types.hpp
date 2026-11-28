#pragma once

/**
 * @file keening/include/keening/tes3/types.hpp
 * @brief TES3 record, cell, reference, and world value types.
 */


#include <array>
#include <cstdint>
#include <string>

namespace keening::tes3 {

using FormID = std::uint32_t;
using EditorID = std::string;
using ModelPath = std::string;
using TexturePath = std::string;
using SoundPath = std::string;

struct Vec2f { float x = 0.f; float y = 0.f; };
struct Vec3f { float x = 0.f; float y = 0.f; float z = 0.f; };

struct Color3u8 { std::uint8_t r = 0, g = 0, b = 0; };
struct Color4u8 { std::uint8_t r = 0, g = 0, b = 0, a = 255; };
struct Color3f { float r = 1.f, g = 1.f, b = 1.f; };
struct Color4f { float r = 1.f, g = 1.f, b = 1.f, a = 1.f; };

struct Euler3f { float x = 0.f; float y = 0.f; float z = 0.f; };
struct Quaternion { float w = 1.f; float x = 0.f; float y = 0.f; float z = 0.f; };

struct Transform {
    Vec3f position;
    Euler3f rotation;
    float scale = 1.f;
};

// Names used by the original TES3 record model.
using Vector2 = Vec2f;
using Vector3 = Vec3f;
using Color3 = Color3f;
using Color4 = Color4f;

constexpr int LAND_SIZE = 65;
constexpr int LAND_SAMPLES = LAND_SIZE * LAND_SIZE;
constexpr int LAND_VTEX_SIDE = 16;
constexpr int LAND_VTEX_COUNT = LAND_VTEX_SIDE * LAND_VTEX_SIDE;
constexpr float CELL_SIZE = 8192.f;

} // namespace keening::tes3
