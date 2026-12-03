#pragma once

#include <VerifyLayout.hpp>

#include <vector>

// The BitFS objects the scripts read by gObjectPool slot, with what the level script spawns
// there (the decomp's levels/bitfs/script.c; `dllcheck <dll> <m64> <frame> --objects` lists
// the live pool). Two objects run the tilting-pyramid behavior: the one the squish-cancel
// setup happens on is spawned at x = -1945 and sits in slot 84, the other at x = -2866 in
// slot 83; the track platform is slot 85; the lowest of the level's four small bullies, the
// one the ending's squish probe moves (Scattershot_BitfsScEnding.hpp), is slot 27. Scripts
// keep using the slots (ROADMAP 2.4); the
// pipeline hands this list to VerifyLayout before its first stage, so a run fails at start-up
// with a readable message if a slot ever holds something else.
//
// The track platform's home is not checked: it is where the level script spawns it only
// while it waits. Once Mario has started it (movies/bitfs-pyramid-track-jp.m64), the game
// moves its home along the track with it, every 300 units.
inline const std::vector<ExpectedObject> BitFsExpectedObjects = {
	{84, "bhvBitfsTiltingInvertedPyramid", -1945.0f, -3225.0f, -715.0f},
	{83, "bhvBitfsTiltingInvertedPyramid", -2866.0f, -3225.0f, -715.0f},
	{85, "bhvPlatformOnTrack", -5744.0f, -3072.0f, 0.0f, false},
	{27, "bhvSmallBully", 2340.0f, -2764.0f, 580.0f},
};

// The track platform, for the scripts that read it. Its track runs along x at z = 0 past
// both pyramids, which are at z = -715, so the side of it that faces them is its -z side.
// Its collision box reaches 306 units from its position on that side (and 307 on the
// others): the wall a Mario coming from the pyramids would meet is at z = -306, wherever
// along the track the platform is. test_bitfs_corner.cpp checks both numbers against the
// game's own path and collision data.
inline constexpr int BitFsTrackPlatformSlot = 85;
inline constexpr float BitFsTrackZ = 0.0f;
inline constexpr float BitFsTrackPlatformNearEdge = 306.0f;

// The rule that keeps the stages before the ending clear of the track platform (the
// maintainer, 2026-11-24): Mario may not come within `clearance` units in z of the
// platform's wall on the pyramids' side. A wall pushes Mario from 50 units off, so at the
// default of 50 he can neither touch the wall nor be over the platform's top, whenever the
// platform passes. Only his z is asked, not where the platform is at that moment: a state
// is then clear of it at whatever frame a later change to the movie puts it there. 0 asks
// nothing. A pyramid tilted toward +z by 0.2 or more has its top's +z edge inside the 50
// units, so there the rule also refuses the part of the top beside that edge.
inline bool BitFsNearTrackPlatform(float marioZ, float clearance)
{
	return clearance > 0.0f && marioZ > BitFsTrackZ - BitFsTrackPlatformNearEdge - clearance;
}
