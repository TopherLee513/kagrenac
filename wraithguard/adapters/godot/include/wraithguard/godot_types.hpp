#pragma once

/**
 * @file wraithguard/godot_types.hpp
 * @brief Conversion boundary between Wraithguard values and Godot Variant types.
 *
 * This header belongs to the Godot adapter. Portable Wraithguard headers must
 * not include it. Conversions preserve component values; game coordinate
 * systems, units, and source-specific conventions are handled separately.
 */

#include <wraithguard/core/types.hpp>

#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/transform2d.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>
#include <godot_cpp/variant/array.hpp>

namespace wraithguard::godot_types {

inline godot::Vector2 to_godot(const types::Vector2& value) {
    return {value.x, value.y};
}

inline types::Vector2 from_godot(const godot::Vector2& value) {
    return {static_cast<float>(value.x), static_cast<float>(value.y)};
}

inline godot::Vector3 to_godot(const types::Vector3& value) {
    return {value.x, value.y, value.z};
}

inline types::Vector3 from_godot(const godot::Vector3& value) {
    return {static_cast<float>(value.x), static_cast<float>(value.y), static_cast<float>(value.z)};
}

inline godot::Vector4 to_godot(const types::Vector4& value) {
    return {value.x, value.y, value.z, value.w};
}

inline types::Vector4 from_godot(const godot::Vector4& value) {
    return {static_cast<float>(value.x), static_cast<float>(value.y),
            static_cast<float>(value.z), static_cast<float>(value.w)};
}

inline godot::Quaternion to_godot(const types::Quaternion& value) {
    return {value.x, value.y, value.z, value.w};
}

inline types::Quaternion from_godot(const godot::Quaternion& value) {
    return {static_cast<float>(value.x), static_cast<float>(value.y),
            static_cast<float>(value.z), static_cast<float>(value.w)};
}

/** Preserve the portable radian components; source axis rules remain separate. */
inline godot::Vector3 to_godot(const types::EulerAngles& value) {
    return {value.x, value.y, value.z};
}

inline types::EulerAngles euler_angles_from_godot(const godot::Vector3& value) {
    return {static_cast<float>(value.x), static_cast<float>(value.y),
            static_cast<float>(value.z)};
}

inline godot::Color to_godot(const types::Color& value) {
    return {value.r, value.g, value.b, value.a};
}

inline types::Color from_godot(const godot::Color& value) {
    return {static_cast<float>(value.r), static_cast<float>(value.g),
            static_cast<float>(value.b), static_cast<float>(value.a)};
}

inline godot::Transform2D to_godot(const types::Transform2& value) {
    godot::Transform2D result(value.rotation_radians, to_godot(value.translation));
    result.scale_basis(to_godot(value.scale));
    return result;
}

inline godot::Transform3D to_godot(const types::Transform3& value) {
    const godot::Vector3 scale = to_godot(value.scale);
    return {godot::Basis(to_godot(value.rotation)).scaled(scale), to_godot(value.translation)};
}

inline godot::AABB to_godot(const types::Bounds3& value) {
    const auto minimum = to_godot(value.minimum);
    return {minimum, to_godot(value.maximum) - minimum};
}

/** Convert portable sequences to Godot arrays using an explicit value mapper. */
template <typename Range, typename Mapper>
godot::Array to_godot_array(const Range& values, Mapper&& mapper) {
    godot::Array result;
    for (const auto& value : values) {
        result.append(mapper(value));
    }
    return result;
}

/** Convert portable ordered maps to Godot dictionaries using explicit mappers. */
template <typename Map, typename KeyMapper, typename ValueMapper>
godot::Dictionary to_godot_dictionary(const Map& values, KeyMapper&& key_mapper,
                                      ValueMapper&& value_mapper) {
    godot::Dictionary result;
    for (const auto& [key, value] : values) {
        result[key_mapper(key)] = value_mapper(value);
    }
    return result;
}

} // namespace wraithguard::godot_types
