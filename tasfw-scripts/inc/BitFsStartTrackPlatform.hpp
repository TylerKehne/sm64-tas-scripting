#pragma once

#include <Sm64Resource.hpp>
#include <sm64/Camera.hpp>
#include <sm64/Types.hpp>
#include <tasfw/Inputs.hpp>
#include <tasfw/Script.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <tuple>
#include <vector>

// A movie in which Mario starts the BitFS track platform, out of one in which he only
// touches it on his way to the pyramids (movies/bitfs-pyramid-jp.m64, which became
// movies/bitfs-pyramid-track-jp.m64).
//
// The platform starts once Mario has stood on it for 21 frames in a row; from then on it
// moves along its track for good (its parameters say never to stop or disappear). The
// source movie lands on its edge with 44 of speed and walks off it on the next frame. This
// script keeps him on it instead, without stopping him: one full circle at the walking
// turn rate (32 frames, the platform is wide enough for it), which ends on the same edge
// with the same facing, at the walking speed. From there the route is the source's again,
// in its own moves:
//
//   the circle        from the landing, turning as hard as a walk turns, a few frames
//                     straight among the turns so that it ends at the edge; the platform
//                     starts under him on the way
//   the edge dive     off the edge, a dive in the air, and back onto the edge as a dive
//                     slide (the dive's 15 of speed); the platform is moving by now, so
//                     the slide can come further along than the source's
//   the rollout       from the slide to the slope ahead, strained across as the source's
//   the walk          up the slope and across the plateau to where the source presses Z,
//                     with the source's facing: its crouch slide and slide kick follow
//   the rest          from the slide kick on, the source's own buttons a fixed number of
//                     frames later. On a slide the source's stick is played as it is; in
//                     the air and in a walk the stick is the one that keeps Mario on the
//                     source's Mario, the source's own wherever he is within half a unit.
//                     Where he falls a frame behind (a landing that comes a frame late)
//                     the source's frame is waited for
//
// The dive, the rollout and the walk are searched together, for the earliest slide kick
// that starts where the source's does. A slide kick turns nothing in the air, so its
// facing is the source's exactly; what is left of its place is strained out in the air.
//
// The script is written for this route. It refuses a source that does not land on the
// platform, leave it on the next frame, roll out to the ground past it and slide kick from
// there, or one that starts the platform itself.
//
// Every frame of the result was advanced by the game (AGENTS.md, hard rule 1), and the
// result is exported with ExportM64. CustomStatus says where each part begins, how many
// frames the result is behind the source from the slide kick on, and how far its Mario is
// from the source's at the worst frame after it. `trackstart` is the tool that runs it.
// Not a hot path.
class BitFsStartTrackPlatform : public TopLevelScript<Sm64Resource>
{
public:
	class CustomScriptStatus
	{
	public:
		int64_t landFrame = -1;            // the source's first frame on the platform: the circle begins here
		int64_t startedFrame = -1;         // the first frame at which the platform has moved: 21 frames on it, one on which it switches, and this one
		int64_t leaveFrame = -1;           // Mario off the edge again, as at the source's landFrame + 1
		int64_t slideKickFrame = -1;       // the slide kick toward the pyramids
		int64_t sourceSlideKickFrame = -1; // the source's frame of it
		int64_t shift = 0;                 // frames the result is behind the source at its end
		int64_t frames = 0;                // inputs in the result
		float worstDistance = 0;           // the largest distance between Mario and the source's Mario after the slide kick
		int64_t worstFrame = -1;           // the result's frame of it
		bool exported = false;
		std::vector<std::string> log;      // one line per part, for the tool to print
	};
	CustomScriptStatus CustomStatus = CustomScriptStatus();

	// levelFrame: a frame of the source inside BitFS before Mario reaches the platform (the
	// frame it enters the level will do). lastFrame: the source's number of inputs.
	BitFsStartTrackPlatform(int64_t levelFrame, int64_t lastFrame, std::filesystem::path out);

	bool validation() override;
	bool execution() override;
	bool assertion() override;

private:
	// Mario at one frame of the source, and the input the source plays on it.
	struct Sample
	{
		float pos[3] = {};
		float forwardVel = 0;
		float velX = 0; // his velocity along x and z: on a slide not along his facing
		float velZ = 0;
		int16_t faceYaw = 0;
		uint32_t action = 0;
		bool onPlatform = false;
		Inputs inputs;
	};
	// The slide kick a walk ended in: its frame, and how far its place is from the source's.
	struct SlideKick
	{
		int64_t frame = 0;
		float lead = 0; // along the source's facing: positive, further on than the source
		float side = 0; // across it
	};

	// The parts, in order.
	bool RecordSource();
	bool CircleOnPlatform();
	bool ReachSlideKick();
	bool FollowSource();

	// Their moves.
	bool WalkOnPlatform(int16_t yaw);
	bool DiveAlongEdge(int airFrames);
	bool Strain(uint16_t buttons, float targetZ, uint32_t action);
	bool Rollout(int16_t strain);
	bool Walk(int16_t yaw);
	AdhocScriptStatus<SlideKick> WalkToSlideKick();
	std::vector<std::tuple<int8_t, int8_t>> FollowSticks(const Sample& source) const;

	// The game, read again at every use (a pointer the level sets is read through its symbol).
	MarioState* Mario() const { return *_marioState; }
	Object* MarioObject() const { return *_marioObject; }
	Camera* GameCamera() const { return *_camera; }
	const Object* Track() const;
	bool OnPlatform() const;
	float EdgeZ() const;
	Inputs Stick(int16_t yaw, uint16_t buttons = 0) const;
	Sample Capture(int64_t frame);
	const Sample& Source(int64_t frame) const { return _source[size_t(frame - _landFrame)]; }
	void Log(const char* format, ...);

	static float Distance(const float a[3], const float b[3]);
	static float Cost(const MarioState& mario, const Sample& sample);

	int64_t _levelFrame;
	int64_t _lastFrame;
	std::filesystem::path _out;

	MarioState* const* _marioState = nullptr;
	Object* const* _marioObject = nullptr;
	Camera* const* _camera = nullptr;
	const Object* _objectPool = nullptr;

	std::vector<Sample> _source; // from _landFrame to _lastFrame
	int64_t _landFrame = -1;     // the source's frames: its first on the platform,
	int64_t _sourceLeave = -1;   // off the edge,
	int64_t _sourceGround = -1;  // on the slope after the rollout,
	int64_t _sourceCrouch = -1;  // the crouch slide before the slide kick
};
