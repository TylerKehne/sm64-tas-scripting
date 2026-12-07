#pragma once

#include <VerifyLayout.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Types.hpp>

#include <cstdint>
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

// The track platform's index: how many times the platform has updated since its last
// frame at rest. The term is the maintainer's (2026-12-06). It is taken to be the frame
// number of STROOP's track platform table, which counts the same thing. It is 0 while the
// platform waits for Mario, 1 on the frame it starts, when only its action changes, and
// one more for every frame after that, on each of which it moves 10 units along its
// track. It never goes back: the track is a loop, and the index keeps counting round it.
// So it says where the platform is.
//
// The game keeps no such number, but it counts the same moves for the track balls: the
// distance moved since the last ball, which starts again at 300 units, and a count of the
// balls, kept even though this platform shows none. The index is read off those two, so
// it needs no frame counted by a script, and a paused frame, on which the platform does
// not update, does not count. test_libsm64_track_movie.cpp checks it against the game
// frame by frame. The game keeps the count of the balls in 16 bits, so the index read
// this way starts again from 1 after 1,966,080 moves, about 18 hours of play.
inline constexpr int32_t BitFsTrackPlatformMoving = 2; // the decomp's PLATFORM_ON_TRACK_ACT_MOVE_ALONG_TRACK
inline int BitFsTrackPlatformIndex(const Object& platform)
{
	if (platform.oAction != BitFsTrackPlatformMoving)
		return 0;
	return 1 + 30 * platform.oPlatformOnTrackBaseBallIndex + int(platform.oPlatformOnTrackDistMovedSinceLastBall / 10.0f);
}

// The least index at which Mario touching the platform counts as a contact. The
// maintainer asked for such a threshold (2026-12-06) and named no number. 100 was chosen
// from the numbers that follow. Mario starts the platform by standing on it, and is still
// on it for its first frames: that is the activation, and no contact. In the track movie
// his last touch of it there is at index 18 (test_bitfs_corner.cpp plays the movie on the
// corner and reads the record). At index 100 the platform has moved 1,000 units of the
// 2,300 to where it comes alongside the first pyramid, at about index 230. It is alongside
// the setup's pyramid from about index 335 to 470, and again on its way back, from about
// 608 to 760. The pipeline's corners are imported at index 148 on the committed config,
// 16 frames before the stages' start, so every contact a stage records is past the
// threshold there.
inline constexpr int BitFsTrackPlatformContactFrom = 100;
