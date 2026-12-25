#pragma once

// Where a unit's bones put what is attached by them or to them (scfa-re Entity.cpp,
// UnitMotionTick.cpp, CAiTransportImpl.cpp).

#include "sim/entity.hpp"

namespace osc::sim {

class Unit;

/// Unit::GetBoneLocalTransform (0x006AA440): a bone of `unit` as posed, in the unit's own frame;
/// -1 is half its SizeY up.
BonePose unit_bone_local_transform(const Unit& unit, i32 bone);

/// The heading of TransportGetAttachFacing (0x005E7AD0): the bone's forward flattened in the
/// platform's frame, then turned as the platform stands. The platform's own heading where Moho has
/// no facing.
f32 bone_heading(const Unit& platform, i32 bone);

/// The heading CUnitCarrierLand comes down at: the forward of a storage bone in the world, then
/// flattened. The carrier's own heading for a bone that points straight up or down.
f32 storage_heading(const Unit& carrier, i32 bone);

} // namespace osc::sim
