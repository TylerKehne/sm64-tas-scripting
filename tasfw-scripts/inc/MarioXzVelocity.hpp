#pragma once
#include <sm64/Trig.hpp>
#include <sm64/Types.hpp>

#include <cmath>
#include <cstdint>

#ifndef MARIOXZVELOCITY_H
#define MARIOXZVELOCITY_H

// Mario's velocity over the ground as one speed and one direction (the maintainer,
// 2026-12-07). The game keeps it as two numbers, `vel[0]` along x and `vel[2]` along z, and
// moves him by them. It is not always his forward speed along his facing: in the air a stick
// held across his facing moves him 10 units a frame sideways, and a slide has a direction of
// its own. So where he goes next is read from these, not from `forwardVel` and his facing.
//
// The stages write both forms into their CSVs, the viewer draws its arrows from the speed and
// the direction, and an ending's solution carries all four numbers.
namespace MarioXzVelocity
{
	// The speed over the ground: the length of (vel[0], vel[2]).
	inline float Speed(const MarioState& mario)
	{
		return std::sqrt(mario.vel[0] * mario.vel[0] + mario.vel[2] * mario.vel[2]);
	}

	// The direction he moves in, as an angle of the game's: 0 toward +z and 0x4000 toward +x,
	// as his facing is counted. It is the game's own atan2s of the two numbers, so it is the
	// same on every platform; with no velocity it is 0.
	inline int16_t Yaw(const MarioState& mario)
	{
		return atan2s(mario.vel[2], mario.vel[0]);
	}
}

#endif
