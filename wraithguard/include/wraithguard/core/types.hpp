#pragma once

/**
 * @file wraithguard/core/types.hpp
 * @brief Small engine-neutral value types shared by Wraithguard APIs.
 *
 * These types deliberately do not encode a graphics engine's coordinate
 * system, units, container ABI, or object lifetime rules. Source-specific
 * interpretation stays in the game layer; target adapters perform the final
 * coordinate and representation conversion.
 */

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace wraithguard::types {

/** Two-component value using the source representation's units. */
struct Vector2 {
    float x = 0.0f;
    float y = 0.0f;
    friend bool operator==(const Vector2&, const Vector2&) = default;
};

/** Three-component value using the source representation's axes and units. */
struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    friend bool operator==(const Vector3&, const Vector3&) = default;
};

/** Four-component value, useful for portable vertex attributes and colors. */
struct Vector4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
    friend bool operator==(const Vector4&, const Vector4&) = default;
};

/** Quaternion components are stored in x, y, z, w order; identity by default. */
struct Quaternion {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
    friend bool operator==(const Quaternion&, const Quaternion&) = default;
};

/** Euler angles in radians; axis order and handedness belong to the source format. */
struct EulerAngles {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    friend bool operator==(const EulerAngles&, const EulerAngles&) = default;
};

/** RGBA color with linear component values unless the source says otherwise. */
struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
    friend bool operator==(const Color&, const Color&) = default;
};

/** Transform data before conversion to a target engine's matrix/basis type. */
struct Transform {
    Vector3 translation;
    Quaternion rotation;
    Vector3 scale{1.0f, 1.0f, 1.0f};
    friend bool operator==(const Transform&, const Transform&) = default;
};

/** Explicit dimensional spelling retained for APIs that prefer it. */
using Transform3 = Transform;

/** Two-dimensional transform with angles measured in radians. */
struct Transform2 {
    Vector2 translation;
    float rotation_radians = 0.0f;
    Vector2 scale{1.0f, 1.0f};
    friend bool operator==(const Transform2&, const Transform2&) = default;
};

/** Axis-aligned bounds expressed in the same space as their owning content. */
struct Bounds3 {
    Vector3 minimum;
    Vector3 maximum;
    friend bool operator==(const Bounds3&, const Bounds3&) = default;
};

/** Typed, deterministic collection vocabulary for portable content APIs. */
template <typename T>
using Array = std::vector<T>;

/**
 * String-keyed ordered map for portable metadata and properties.
 * Ordered keys make serialization and content preparation deterministic.
 */
template <typename T>
using Dictionary = std::map<std::string, T, std::less<>>;

} // namespace wraithguard::types
