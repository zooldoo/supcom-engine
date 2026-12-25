#pragma once

// Where a unit's bones put what is attached by them or to them (scfa-re Entity.cpp,
// UnitMotionTick.cpp, CAiTransportImpl.cpp).

#include "sim/entity.hpp"

namespace osc::sim {

class Unit;

/// Unit::GetBoneLocalTransform (0x006AA440): a bone of `unit` as posed, in the unit's own frame;
/// -1 is half its SizeY up.
BonePose unit_bone_local_transform(const Unit& unit, i32 bone);

} // namespace osc::sim
