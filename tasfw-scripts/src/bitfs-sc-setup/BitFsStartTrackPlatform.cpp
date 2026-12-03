#include <BitFsStartTrackPlatform.hpp>

#include <BitFsObjects.hpp>
#include <MarioDeath.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/Trig.hpp>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <tuple>

namespace
{
	// The platform's actions (the decomp's PLATFORM_ON_TRACK_ACT_*): waiting for Mario, moving.
	constexpr int32_t TrackWaiting = 1;
	constexpr int32_t TrackMoving = 2;
	// A walk turns its facing 0x800 a frame toward the stick: 32 frames a full circle.
	constexpr int WalkTurn = 0x800;
	constexpr int TurnsInCircle = 0x10000 / WalkTurn;
	// The frames a circle may walk straight among its turns, to end at the edge.
	constexpr int MaxStraights = 3;
	// The rollout's strains across its facing that are tried: 0 to 67 degrees, 2.8 apart.
	constexpr int RolloutStrains = 25;
	constexpr int RolloutStrainStep = 0x200;
	// The dive's frames in the air that are tried: none (it lands on the frame of its B) to three.
	constexpr int MaxDiveFrames = 3;
	// A slide kick counts as the source's when it starts no further from the source's than
	// the air after it can make up: Mario strains 10 units a frame sideways at once, gains
	// about half a unit a frame on the source along his facing and loses any lead at will.
	constexpr float MaxLead = 24.0f;
	constexpr float MaxLag = 8.0f;
	constexpr float MaxSide = 12.0f;
	constexpr int MaxFacingError = 16; // a facing this far off is under a unit across at the pyramid
	// What a frame behind the source costs a frame that follows it, in units of distance: a
	// wait is taken when Mario is nearer the source's last frame than its next by this much.
	constexpr float WaitCost = 8.0f;
	constexpr float ActionCost = 500.0f; // an action other than the source's
	constexpr float Horizon = 6.0f;      // the frames ahead a followed frame is judged at (Cost)
	// What a stick other than the source's own costs a frame that follows it: within half a
	// unit of the source's Mario the source's stick is played as it is.
	constexpr float OtherStickCost = 1.0f;
	// During the slide kick Mario is held this far ahead of the source's Mario along its
	// path. Ground lost in the air stays lost (the source flies as fast as the air allows),
	// and the source's slide kick lands on the first pyramid's edge with 0.6 units to spare:
	// a Mario behind it by more lands a quarter step later, 8 units on. Up to 7 ahead lands
	// with it.
	constexpr float SlideKickLead = 1.5f;
}

BitFsStartTrackPlatform::BitFsStartTrackPlatform(int64_t levelFrame, int64_t lastFrame, std::filesystem::path out) :
	_levelFrame(levelFrame), _lastFrame(lastFrame), _out(std::move(out))
{
}

bool BitFsStartTrackPlatform::validation()
{
	return _levelFrame >= 0 && _lastFrame > _levelFrame;
}

bool BitFsStartTrackPlatform::execution()
{
	if (!RecordSource())
		return false;

	LongLoad(_landFrame);
	if (!CircleOnPlatform())
	{
		Log("no circle on the platform ends off its edge with the platform started");
		return false;
	}
	if (!ReachSlideKick())
	{
		Log("no dive, rollout and walk from the circle reaches the source's slide kick");
		return false;
	}
	if (!FollowSource())
		return false;

	CustomStatus.frames = int64_t(GetCurrentFrame());
	CustomStatus.exported = ExportM64(_out);
	return CustomStatus.exported;
}

bool BitFsStartTrackPlatform::assertion()
{
	return CustomStatus.exported;
}

// Plays the source from the level frame to its end, and keeps Mario and the input of every
// frame from the first he is on the platform: what the parts after the circle aim at.
bool BitFsStartTrackPlatform::RecordSource()
{
	LongLoad(_levelFrame);
	_marioState = static_cast<MarioState* const*>(ReadState("gMarioState"));
	_marioObject = static_cast<Object* const*>(ReadState("gMarioObject"));
	_camera = static_cast<Camera* const*>(ReadState("gCamera"));
	_objectPool = static_cast<const Object*>(ReadState("gObjectPool"));
	if (Track()->behavior != static_cast<const BehaviorScript*>(ReadState("bhvPlatformOnTrack")))
	{
		Log("gObjectPool[%d] is not the track platform at frame %lld", BitFsTrackPlatformSlot, (long long)_levelFrame);
		return false;
	}

	for (int64_t frame = _levelFrame; frame <= _lastFrame; frame++)
	{
		if (_landFrame < 0 && MarioObject() != nullptr && OnPlatform())
		{
			_landFrame = frame;
			_source.reserve(size_t(_lastFrame - _landFrame + 1));
		}
		if (_landFrame >= 0)
			_source.push_back(Capture(frame));
		if (frame < _lastFrame)
			AdvanceFrameRead();
	}
	if (_landFrame < 0)
	{
		Log("Mario never stands on the track platform from frame %lld on", (long long)_levelFrame);
		return false;
	}
	if (Track()->oAction != TrackWaiting)
	{
		Log("the source starts the platform itself (its action is %d at the last frame)", int(Track()->oAction));
		return false;
	}

	// The route's frames: off the edge on the frame after the landing, the ground after the
	// rollout, the crouch slide and the slide kick out of it.
	_sourceLeave = _landFrame + 1;
	for (int64_t frame = _sourceLeave; frame < _lastFrame && _sourceCrouch < 0; frame++)
	{
		const Sample& sample = Source(frame);
		if (_sourceGround < 0 && sample.action == ACT_FORWARD_ROLLOUT && !(Source(frame + 1).action & ACT_FLAG_AIR) && !Source(frame + 1).onPlatform)
			_sourceGround = frame + 1;
		if (_sourceGround >= 0 && sample.action == ACT_CROUCH_SLIDE)
			_sourceCrouch = frame;
	}
	if (Source(_landFrame).action != ACT_FREEFALL_LAND_STOP || Source(_sourceLeave).action != ACT_FREEFALL || _sourceGround < 0 || _sourceCrouch < 0
		|| Source(_sourceCrouch + 1).action != ACT_SLIDE_KICK)
	{
		Log("the source does not cross the platform as this script expects: a landing on it at frame %lld, off its edge on the next, a rollout to the ground past it and a slide kick from there",
			(long long)_landFrame);
		return false;
	}
	CustomStatus.landFrame = _landFrame;
	CustomStatus.sourceSlideKickFrame = _sourceCrouch + 1;
	Log("the source lands on the platform at frame %lld at %.1f of speed, leaves it at %lld, is on the slope at %lld and slide kicks at %lld",
		(long long)_landFrame, Source(_landFrame).forwardVel, (long long)_sourceLeave, (long long)_sourceGround, (long long)_sourceCrouch + 1);
	return true;
}

// The circle: 31 frames of the hardest turn a walk makes, away from the edge, and up to
// three frames straight among them, wherever they bring the circle's end to the edge; then
// the frame that turns to the facing the source left with, and walks off. Every state
// before it is on the platform, so the platform has its 21 frames well before the end. The
// earliest end wins, then the one furthest along; an end counts only if a dive from it can
// come back onto the platform.
bool BitFsStartTrackPlatform::CircleOnPlatform()
{
	struct Leave
	{
		int64_t frame = 0;
		float x = 0;
	};
	// Where the straight frames go: each after that many turns, -1 for none; in order, so
	// that no two triples are the same circle.
	std::vector<std::tuple<int, int, int>> patterns;
	for (int first = -1; first < TurnsInCircle; first++)
		for (int second = first; second < TurnsInCircle; second++)
			for (int third = second; third < TurnsInCircle; third++)
				patterns.emplace_back(first, second, third);
	static_assert(MaxStraights == 3, "the patterns are triples");

	const Sample& sourceLeave = Source(_sourceLeave);
	auto circle = ModifyCompareAdhoc<Leave, std::tuple<int, int, int>>(
		[&](auto iteration, auto& params) //paramsGenerator
		{
			if (size_t(iteration) >= patterns.size())
				return false;
			params = patterns[size_t(iteration)];
			return true;
		},
		[&](auto status, int first, int second, int third) //script
		{
			const int straights[MaxStraights] = { first, second, third };
			for (int turns = 0;; turns++)
			{
				for (int after : straights)
					if (after == turns && !WalkOnPlatform(Mario()->faceAngle[1]))
						return false;
				if (turns == TurnsInCircle - 1)
					break;
				if (!WalkOnPlatform(int16_t(Mario()->faceAngle[1] - 4 * WalkTurn))) // a stick well off the facing: the full turn
					return false;
			}
			AdvanceFrameWrite(Stick(sourceLeave.faceYaw));
			if (Mario()->action != ACT_FREEFALL || Mario()->faceAngle[1] != sourceLeave.faceYaw || Track()->oAction != TrackMoving)
				return false;
			status->frame = int64_t(GetCurrentFrame());
			status->x = Mario()->pos[0];
			return ExecuteAdhoc([&]() { return DiveAlongEdge(0); }).executed;
		},
		[&](auto incumbent, auto challenger) //comparator
		{
			if (challenger->frame != incumbent->frame)
				return challenger->frame < incumbent->frame ? challenger : incumbent;
			return challenger->x > incumbent->x ? challenger : incumbent;
		},
		[&](auto) { return false; } //terminator
	);
	if (!circle.executed)
		return false;

	CustomStatus.leaveFrame = circle.frame;
	CustomStatus.startedFrame = _landFrame + 22; // 21 states on it from the landing's, the frame it switches on, and its first step
	Log("the circle: %lld frames on the platform, off its edge at frame %lld (the source: %lld) at (%.1f, %.1f, %.1f), %.1f of speed, facing %d; the platform is at x %.0f",
		(long long)(circle.frame - _landFrame), (long long)circle.frame, (long long)_sourceLeave, Mario()->pos[0], Mario()->pos[1], Mario()->pos[2],
		Mario()->forwardVel, int(Mario()->faceAngle[1]), Track()->oPosX);
	return true;
}

// The dive, the rollout and the walk, searched together: for each number of frames the
// dive stays in the air beside the edge and each strain of the rollout, the walk that
// reaches the source's slide kick soonest; of them all the earliest slide kick, then the
// one that starts nearest the source's.
bool BitFsStartTrackPlatform::ReachSlideKick()
{
	struct Approach
	{
		int diveFrames = 0;
		int strain = 0;
		SlideKick kick;
		float groundY = 0;
	};
	auto approach = ModifyCompareAdhoc<Approach, std::tuple<int, int>>(
		[&](auto iteration, auto& params) //paramsGenerator
		{
			if (iteration >= (MaxDiveFrames + 1) * RolloutStrains)
				return false;
			params = std::tuple(int(iteration / RolloutStrains), int(iteration % RolloutStrains));
			return true;
		},
		[&](auto status, int diveFrames, int strain) //script
		{
			if (!DiveAlongEdge(diveFrames) || !Rollout(int16_t(strain * RolloutStrainStep)))
				return false;
			status->groundY = Mario()->pos[1];
			auto walk = WalkToSlideKick();
			if (!walk.executed)
				return false;
			status->diveFrames = diveFrames;
			status->strain = strain;
			status->kick = walk;
			return true;
		},
		[&](auto incumbent, auto challenger) //comparator
		{
			if (challenger->kick.frame != incumbent->kick.frame)
				return challenger->kick.frame < incumbent->kick.frame ? challenger : incumbent;
			return std::fabs(challenger->kick.lead) + std::fabs(challenger->kick.side) < std::fabs(incumbent->kick.lead) + std::fabs(incumbent->kick.side) ? challenger : incumbent;
		},
		[&](auto) { return false; } //terminator
	);
	if (!approach.executed)
		return false;

	CustomStatus.slideKickFrame = approach.kick.frame;
	Log("the dive: %d frame(s) in the air beside the edge; the rollout: strained %.0f degrees across, on the slope at height %.0f (the source: %.0f)",
		approach.diveFrames, approach.strain * RolloutStrainStep * 360.0 / 65536.0, approach.groundY, Source(_sourceGround).pos[1]);
	Log("the slide kick: frame %lld (the source: %lld), %lld frames behind; it starts %.1f along the source's facing from the source's and %.1f across",
		(long long)approach.kick.frame, (long long)_sourceCrouch + 1, (long long)(approach.kick.frame - _sourceCrouch - 1), approach.kick.lead, approach.kick.side);
	return true;
}

// From the slide kick to the source's end: the source's buttons, the same number of
// frames later, and on each frame the stick that leaves Mario nearest the source's Mario
// on the frame it answers (Cost: where each is and where each will be a few frames on,
// and the action). The source's own stick is played wherever another is not clearly
// better (OtherStickCost), and always where a stick has effects that last: on a slide
// it sets how much speed is kept, and the source's slide onto the first pyramid stops on
// a speed threshold a frame's worth from where a slower one stops. Only a walk and the
// air are steered (FollowSticks). Where Mario is nearer the source's last frame than its
// next by WaitCost, that frame is waited for instead: the buttons held, the sticks tried
// the same, and the result one frame further behind from there.
bool BitFsStartTrackPlatform::FollowSource()
{
	struct Step
	{
		float cost = 0;
		float distance = 0;
		bool waits = false;
	};
	int64_t shift = int64_t(GetCurrentFrame()) - (_sourceCrouch + 1);
	uint16_t held = Source(_sourceCrouch).inputs.buttons;
	int waits = 0;
	while (int64_t(GetCurrentFrame()) - shift < _lastFrame)
	{
		const int64_t sourceFrame = int64_t(GetCurrentFrame()) - shift;
		const Sample& source = Source(sourceFrame);
		const std::vector<std::tuple<int8_t, int8_t>> sticks = FollowSticks(source);

		auto step = ModifyCompareAdhoc<Step, std::tuple<bool, int8_t, int8_t>>(
			[&](auto iteration, auto& params) //paramsGenerator: every stick, answering the source's next frame and then waiting for its last
			{
				if (size_t(iteration) >= 2 * sticks.size())
					return false;
				const auto& stick = sticks[size_t(iteration) % sticks.size()];
				params = std::tuple(size_t(iteration) >= sticks.size(), std::get<0>(stick), std::get<1>(stick));
				return true;
			},
			[&](auto status, bool waiting, int8_t stickX, int8_t stickY) //script
			{
				AdvanceFrameWrite(Inputs(waiting ? held : source.inputs.buttons, stickX, stickY));
				const Sample& answer = Source(waiting ? sourceFrame : sourceFrame + 1);
				const bool sourceStick = stickX == source.inputs.stick_x && stickY == source.inputs.stick_y;
				status->waits = waiting;
				status->distance = Distance(Mario()->pos, answer.pos);
				status->cost = Cost(*Mario(), answer) + (sourceStick ? 0.0f : OtherStickCost) + (waiting ? WaitCost : 0.0f);
				return true;
			},
			[&](auto incumbent, auto challenger) //comparator
			{
				return challenger->cost < incumbent->cost ? challenger : incumbent;
			},
			[&](auto) { return false; } //terminator
		);
		if (!step.executed)
			return false;
		if (MarioDeath::IsDying(*Mario()))
		{
			Log("Mario dies at frame %lld following the source's frame %lld", (long long)GetCurrentFrame(), (long long)sourceFrame);
			return false;
		}
		if (step.waits)
		{
			shift++;
			waits++;
			Log("waited a frame for the source's frame %lld at frame %lld", (long long)sourceFrame, (long long)GetCurrentFrame() - 1);
		}
		else
			held = source.inputs.buttons;
		if (step.distance > CustomStatus.worstDistance)
		{
			CustomStatus.worstDistance = step.distance;
			CustomStatus.worstFrame = int64_t(GetCurrentFrame());
		}
	}
	CustomStatus.shift = shift;
	Log("followed the source to its end: %lld frames behind it, %d frame(s) waited; the furthest Mario is from the source's Mario is %.2f, at frame %lld",
		(long long)shift, waits, CustomStatus.worstDistance, (long long)CustomStatus.worstFrame);
	if (Track()->oAction != TrackMoving)
	{
		Log("the platform is not moving at the end (its action is %d)", int(Track()->oAction));
		return false;
	}
	return true;
}

// The sticks a followed frame tries. The source's own, always first. In a walk and in the
// air, where a stick steers and what it costs is made up again, also: its neighbours; full
// sticks up to 17 degrees either side of where the source's points (of Mario's facing,
// where it points nowhere), 0.7 apart, for the small turns that bring a walk back onto the
// source's line; a ring of full sticks, for the air's strain; a ring at half the
// magnitude; and none.
std::vector<std::tuple<int8_t, int8_t>> BitFsStartTrackPlatform::FollowSticks(const Sample& source) const
{
	std::vector<std::tuple<int8_t, int8_t>> sticks;
	sticks.emplace_back(source.inputs.stick_x, source.inputs.stick_y);
	if (Mario()->action != ACT_WALKING && !(Mario()->action & ACT_FLAG_AIR))
		return sticks;

	const int16_t cameraYaw = GameCamera()->yaw;
	const auto sourceStick = Inputs::GetIntendedYawMagFromInput(source.inputs.stick_x, source.inputs.stick_y, cameraYaw);
	const int16_t baseYaw = sourceStick.second > 0.0f ? sourceStick.first : Mario()->faceAngle[1];
	for (int dx = -2; dx <= 2; dx++)
		for (int dy = -2; dy <= 2; dy++)
		{
			const int x = source.inputs.stick_x + dx;
			const int y = source.inputs.stick_y + dy;
			if ((dx != 0 || dy != 0) && x >= -128 && x <= 127 && y >= -128 && y <= 127)
				sticks.emplace_back(int8_t(x), int8_t(y));
		}
	for (int turn = -24; turn <= 24; turn++)
		sticks.emplace_back(Inputs::GetClosestInputByYawExact(int16_t(baseYaw + turn * 0x80), 32.0f, cameraYaw));
	for (int direction = 0; direction < 32; direction++)
	{
		sticks.emplace_back(Inputs::GetClosestInputByYawExact(int16_t(direction * 0x800), 32.0f, cameraYaw));
		if (direction % 2 == 0)
			sticks.emplace_back(Inputs::GetClosestInputByYawExact(int16_t(direction * 0x800), 16.0f, cameraYaw));
	}
	sticks.emplace_back(int8_t(0), int8_t(0));
	return sticks;
}

// A frame of the circle: a full stick at the facing asked for; Mario still walking, and on
// the platform.
bool BitFsStartTrackPlatform::WalkOnPlatform(int16_t yaw)
{
	AdvanceFrameWrite(Stick(yaw));
	return Mario()->action == ACT_WALKING && OnPlatform();
}

// The dive beside the edge, as the source's: B in the air on its first frame, then
// `airFrames` frames in the air just outside the edge (half a unit past the last position
// the floor test still takes for the platform), and the frame that comes back in over it
// by half a unit and lands as a dive slide. Each frame's strain is the one that leaves
// Mario nearest that line.
bool BitFsStartTrackPlatform::DiveAlongEdge(int airFrames)
{
	for (int frame = 0; frame <= airFrames; frame++)
	{
		const bool lands = frame == airFrames;
		if (!Strain(frame == 0 ? uint16_t(Buttons::B) : uint16_t(0), EdgeZ() + (lands ? 0.5f : -0.5f), lands ? ACT_DIVE_SLIDE : ACT_DIVE))
			return false;
	}
	return true;
}

// One frame in the air: of the full sticks from 67 degrees one side of the facing to 67 the
// other, the one after which Mario is in the action asked for (a dive slide: on the
// platform) with his z nearest the target.
bool BitFsStartTrackPlatform::Strain(uint16_t buttons, float targetZ, uint32_t action)
{
	struct Offset
	{
		float error = 0;
	};
	auto step = ModifyCompareAdhoc<Offset, std::tuple<int8_t, int8_t>>(
		[&](auto iteration, auto& params) //paramsGenerator
		{
			if (iteration > 96)
				return false;
			params = std::tuple(Inputs::GetClosestInputByYawExact(int16_t(Mario()->faceAngle[1] + (int(iteration) - 48) * 0x100), 32.0f, GameCamera()->yaw));
			return true;
		},
		[&](auto status, int8_t stickX, int8_t stickY) //script
		{
			AdvanceFrameWrite(Inputs(buttons, stickX, stickY));
			if (Mario()->action != action || (action == ACT_DIVE_SLIDE && !OnPlatform()))
				return false;
			status->error = std::fabs(Mario()->pos[2] - targetZ);
			return true;
		},
		[&](auto incumbent, auto challenger) //comparator
		{
			return challenger->error < incumbent->error ? challenger : incumbent;
		},
		[&](auto) { return false; } //terminator
	);
	return step.executed;
}

// The rollout from the dive slide's first frame: B, and a full stick `strain` across the
// facing toward the side the source's slope landing is on, held until Mario is on the
// level's own ground.
bool BitFsStartTrackPlatform::Rollout(int16_t strain)
{
	const Sample& ground = Source(_sourceGround);
	const int16_t facing = Mario()->faceAngle[1];
	const float across = (ground.pos[0] - Mario()->pos[0]) * sins(uint16_t(facing + 0x4000)) + (ground.pos[2] - Mario()->pos[2]) * coss(uint16_t(facing + 0x4000));
	const Inputs stick = Stick(int16_t(facing + (across >= 0.0f ? strain : -strain)));

	AdvanceFrameWrite(Inputs(Buttons::B, stick.stick_x, stick.stick_y));
	if (Mario()->action != ACT_FORWARD_ROLLOUT)
		return false;
	for (int frame = 0; (Mario()->action & ACT_FLAG_AIR) != 0; frame++)
	{
		if (frame >= 40 || MarioDeath::IsDying(*Mario()))
			return false;
		AdvanceFrameWrite(stick);
	}
	return !MarioDeath::IsDying(*Mario()) && MarioObject()->platform == nullptr;
}

// A frame of the walk: a full stick at the facing asked for; Mario walking after it.
bool BitFsStartTrackPlatform::Walk(int16_t yaw)
{
	AdvanceFrameWrite(Stick(yaw));
	return Mario()->action == ACT_WALKING && !MarioDeath::IsDying(*Mario());
}

// The walk from the rollout's landing to the slide kick. The source walks up the slope
// with one facing, shifts across on the plateau by turning away and back as hard as a walk
// turns, and presses Z back on that facing. The same here, with the numbers searched:
// frames straight on, frames turning toward the source's line, frames straight at that
// angle; then the source's facing again until Mario is where the source presses Z (within
// MaxLag short of it), the source's Z frame and its slide kick frame. A slide kick counts
// when it has the source's facing and starts near enough the source's (MaxLead, MaxLag,
// MaxSide); the earliest wins, then the nearest.
AdhocScriptStatus<BitFsStartTrackPlatform::SlideKick> BitFsStartTrackPlatform::WalkToSlideKick()
{
	const Sample& last = Source(_sourceCrouch - 1); // the source's last walking frame: the one it presses Z on
	const Sample& kick = Source(_sourceCrouch + 1);
	const float alongX = sins(uint16_t(last.faceYaw));
	const float alongZ = coss(uint16_t(last.faceYaw));
	const float acrossX = sins(uint16_t(last.faceYaw + 0x4000));
	const float acrossZ = coss(uint16_t(last.faceYaw + 0x4000));
	const float toLine = (last.pos[0] - Mario()->pos[0]) * acrossX + (last.pos[2] - Mario()->pos[2]) * acrossZ;
	const int16_t turnYaw = int16_t(last.faceYaw + (toLine >= 0.0f ? 0x4000 : -0x4000));

	return ModifyCompareAdhoc<SlideKick, std::tuple<int, int, int>>(
		[&](auto iteration, auto& params) //paramsGenerator
		{
			if (iteration >= 14 * 7 * 3)
				return false;
			params = std::tuple(int(iteration / 21), int(iteration / 3 % 7), int(iteration % 3));
			return true;
		},
		[&](auto status, int ahead, int turns, int across) //script
		{
			for (int i = 0; i < ahead; i++)
				if (!Walk(last.faceYaw))
					return false;
			for (int i = 0; i < turns; i++)
				if (!Walk(turnYaw))
					return false;
			for (int i = 0; i < across; i++)
				if (!Walk(Mario()->faceAngle[1]))
					return false;
			for (int i = 0;; i++)
			{
				const float toGo = (last.pos[0] - Mario()->pos[0]) * alongX + (last.pos[2] - Mario()->pos[2]) * alongZ;
				if (Mario()->faceAngle[1] == last.faceYaw && toGo < MaxLag)
					break;
				if (i >= 30 || toGo < -2.0f * MaxLead || !Walk(last.faceYaw))
					return false;
			}
			AdvanceFrameWrite(last.inputs);
			if (Mario()->action != ACT_CROUCH_SLIDE)
				return false;
			AdvanceFrameWrite(Source(_sourceCrouch).inputs);
			if (Mario()->action != ACT_SLIDE_KICK || std::abs(int16_t(Mario()->faceAngle[1] - kick.faceYaw)) > MaxFacingError)
				return false;

			const float kickAlongX = sins(uint16_t(kick.faceYaw));
			const float kickAlongZ = coss(uint16_t(kick.faceYaw));
			status->frame = int64_t(GetCurrentFrame());
			status->lead = (Mario()->pos[0] - kick.pos[0]) * kickAlongX + (Mario()->pos[2] - kick.pos[2]) * kickAlongZ;
			status->side = (Mario()->pos[0] - kick.pos[0]) * kickAlongZ - (Mario()->pos[2] - kick.pos[2]) * kickAlongX;
			return status->lead <= MaxLead && status->lead >= -MaxLag && std::fabs(status->side) <= MaxSide && std::fabs(Mario()->pos[1] - kick.pos[1]) < 1.0f;
		},
		[&](auto incumbent, auto challenger) //comparator
		{
			if (challenger->frame != incumbent->frame)
				return challenger->frame < incumbent->frame ? challenger : incumbent;
			return std::fabs(challenger->lead) + std::fabs(challenger->side) < std::fabs(incumbent->lead) + std::fabs(incumbent->side) ? challenger : incumbent;
		},
		[&](auto) { return false; } //terminator
	);
}

const Object* BitFsStartTrackPlatform::Track() const
{
	return &_objectPool[BitFsTrackPlatformSlot];
}

bool BitFsStartTrackPlatform::OnPlatform() const
{
	return MarioObject()->platform == Track();
}

// The platform's edge on the pyramids' side: the last z at which the game's floor test,
// which truncates Mario's position, still finds the platform.
float BitFsStartTrackPlatform::EdgeZ() const
{
	return Track()->oPosZ - BitFsTrackPlatformNearEdge - 1.0f;
}

Inputs BitFsStartTrackPlatform::Stick(int16_t yaw, uint16_t buttons) const
{
	auto stick = Inputs::GetClosestInputByYawExact(yaw, 32.0f, GameCamera()->yaw);
	return Inputs(buttons, stick.first, stick.second);
}

BitFsStartTrackPlatform::Sample BitFsStartTrackPlatform::Capture(int64_t frame)
{
	const MarioState* mario = Mario();
	Sample sample;
	for (int i = 0; i < 3; i++)
		sample.pos[i] = mario->pos[i];
	sample.forwardVel = mario->forwardVel;
	sample.velX = mario->vel[0];
	sample.velZ = mario->vel[2];
	sample.faceYaw = mario->faceAngle[1];
	sample.action = mario->action;
	sample.onPlatform = OnPlatform();
	sample.inputs = GetInputs(frame);
	return sample;
}

void BitFsStartTrackPlatform::Log(const char* format, ...)
{
	char line[512];
	va_list args;
	va_start(args, format);
	std::vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	CustomStatus.log.emplace_back(line);
}

float BitFsStartTrackPlatform::Distance(const float a[3], const float b[3])
{
	const float dx = a[0] - b[0];
	const float dy = a[1] - b[1];
	const float dz = a[2] - b[2];
	return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// How far Mario is from a frame of the source, as a frame that follows it has to judge it:
// the distance between the two now, plus the distance between where they will be Horizon
// frames on if each keeps its velocity, and ActionCost for another action. The look ahead
// is what makes one frame's choice right for the frames after it. A stick that closes a
// gap now by slowing Mario leaves him behind for good, and one that turns him a little
// toward the source's line closes the gap over a few frames without that. The distance now
// is there too so that a gap and a difference in speed that happen to cancel at the
// horizon do not count as none. The velocity is the game's own (MarioState::vel), not the
// facing and the speed: on a slide Mario faces one way and moves another. During the
// source's slide kick its place counts as SlideKickLead further along its path.
float BitFsStartTrackPlatform::Cost(const MarioState& mario, const Sample& sample)
{
	float place[3] = { sample.pos[0], sample.pos[1], sample.pos[2] };
	const float speed = std::sqrt(sample.velX * sample.velX + sample.velZ * sample.velZ);
	if (sample.action == ACT_SLIDE_KICK && speed > 0.0f)
	{
		place[0] += SlideKickLead * sample.velX / speed;
		place[2] += SlideKickLead * sample.velZ / speed;
	}
	const float ahead[3] = { mario.pos[0] + Horizon * mario.vel[0], mario.pos[1], mario.pos[2] + Horizon * mario.vel[2] };
	const float sourceAhead[3] = { place[0] + Horizon * sample.velX, place[1], place[2] + Horizon * sample.velZ };
	return Distance(mario.pos, place) + Distance(ahead, sourceAhead) + (mario.action != sample.action ? ActionCost : 0.0f);
}
