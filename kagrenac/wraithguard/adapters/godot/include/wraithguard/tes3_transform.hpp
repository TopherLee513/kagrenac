#pragma once

#include <keening/tes3/types.hpp>
#include <wraithguard/core/types.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace wraithguard {

/** Map TES3 source units and axes into Godot world coordinates. */
godot::Vector3 tes3_point_to_godot(const keening::tes3::Vector3& position);
godot::Vector3 tes3_point_to_godot(const types::Vector3& position);

/** Convert TES3's negated Z, Y, X rotation sequence into a Godot basis. */
godot::Basis tes3_rotation_to_godot(const keening::tes3::Vector3& rotation);
godot::Basis tes3_rotation_to_godot(const types::EulerAngles& rotation);

} // namespace wraithguard
