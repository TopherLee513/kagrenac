#include <wraithguard/tes3_transform.hpp>

#include <sunder/world_scale.hpp>

namespace wraithguard {

godot::Vector3 tes3_point_to_godot(const keening::tes3::Vector3& p) {
    return godot::Vector3(p.x, p.z, -p.y) * sunder::tes3_to_godot;
}

// Morrowind turns an object around Z, then Y, then X, and each angle is
// negated. That rotation lives in Z-up space, then moves into Godot with the
// same axis change as the position.
godot::Basis tes3_rotation_to_godot(const keening::tes3::Vector3& rotation) {
    godot::Basis morrowind;
    morrowind = morrowind.rotated(godot::Vector3(0, 0, 1), -rotation.z);
    morrowind = morrowind.rotated(godot::Vector3(0, 1, 0), -rotation.y);
    morrowind = morrowind.rotated(godot::Vector3(1, 0, 0), -rotation.x);
    const godot::Basis to_godot(
        godot::Vector3(1, 0, 0),
        godot::Vector3(0, 0, -1),
        godot::Vector3(0, 1, 0));
    return to_godot * morrowind * to_godot.inverse();
}

} // namespace wraithguard
