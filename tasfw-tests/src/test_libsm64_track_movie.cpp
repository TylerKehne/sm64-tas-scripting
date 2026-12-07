#include <doctest/doctest.h>
#include <BitFsObjects.hpp>
#include <BitFsStartTrackPlatform.hpp>
#include <LibSm64.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/Types.hpp>
#include <tasfw/M64.hpp>
#include <tasfw/Script.hpp>

#include "libsm64_env.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// movies/bitfs-pyramid-track-jp.m64: the pyramid movie with the track platform started
// (the BitFsStartTrackPlatform script, the trackstart tool). What a stage needs of it is
// checked here against the pyramid movie itself: the platform waits in the one and moves
// in the other, and at the frame the pipeline's stages start from, 3250 of the pyramid
// movie and 29 frames later in the track movie, Mario is in the same run, within a unit,
// with the same speed and facing, and the pyramid he is about to dive onto is untouched.
// Runs on the JP game with the two movies side by side (TASFW_M64 naming the pyramid
// movie); the US game's run of this group has no track movie and skips it.
//
// The track platform's index (BitFsObjects.hpp, BitFsTrackPlatformIndex) is checked here
// too: against hand-made values with no game, and on the game against a count of the
// platform's own moves, frame by frame, with a pause written in to show that a frame the
// level stands still on is not counted.
//
// With TASFW_TRACK_MOVIE_REBUILD set, the script is also run on the pyramid movie and its
// output compared with the committed track movie, input for input: about fifteen seconds,
// for whoever changes the script.

using namespace tasfw::tests;

namespace
{
	constexpr int64_t PyramidMovieFrame = 3250; // the stages' start frame on the pyramid movie
	constexpr int64_t TrackMovieShift = 29;     // the track movie is this far behind it from the slide kick on
	constexpr int32_t TrackWaiting = 1;         // the decomp's PLATFORM_ON_TRACK_ACT_WAIT_FOR_MARIO
	constexpr int32_t TrackMoving = 2;          // PLATFORM_ON_TRACK_ACT_MOVE_ALONG_TRACK

	std::filesystem::path PyramidMoviePath()
	{
		return Env("TASFW_M64");
	}

	std::filesystem::path TrackMoviePath()
	{
		return PyramidMoviePath().parent_path() / "bitfs-pyramid-track-jp.m64";
	}

	bool HaveMovies()
	{
		return HaveDll() && PyramidMoviePath().filename() == "bitfs-pyramid-jp.m64" && std::filesystem::exists(TrackMoviePath());
	}

	struct Handover
	{
		float pos[3] = {};
		float forwardVel = 0;
		int16_t faceYaw = 0;
		uint32_t action = 0;
		int32_t trackAction = 0;
		float trackPos[3] = {};
		float trackHome[3] = {};
		float pyramidNormal[3] = {};
	};

	// Mario, the track platform and the setup's pyramid at a frame of the movie.
	class ReadHandover : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			Handover handover;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		explicit ReadHandover(int64_t frame) : _frame(frame) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_frame);
			const MarioState* mario = *static_cast<MarioState* const*>(ReadState("gMarioState"));
			const Object* pool = static_cast<const Object*>(ReadState("gObjectPool"));
			const Object& track = pool[BitFsTrackPlatformSlot];
			Handover& h = CustomStatus.handover;
			for (int i = 0; i < 3; i++)
				h.pos[i] = mario->pos[i];
			h.forwardVel = mario->forwardVel;
			h.faceYaw = mario->faceAngle[1];
			h.action = mario->action;
			h.trackAction = track.oAction;
			h.trackPos[0] = track.oPosX;
			h.trackPos[1] = track.oPosY;
			h.trackPos[2] = track.oPosZ;
			h.trackHome[0] = track.oHomeX;
			h.trackHome[1] = track.oHomeY;
			h.trackHome[2] = track.oHomeZ;
			h.pyramidNormal[0] = pool[84].oTiltingPyramidNormalX;
			h.pyramidNormal[1] = pool[84].oTiltingPyramidNormalY;
			h.pyramidNormal[2] = pool[84].oTiltingPyramidNormalZ;
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _frame;
	};

	int64_t LastFrame(const M64& movie)
	{
		return movie.frames.empty() ? 0 : int64_t(movie.frames.rbegin()->first) + 1;
	}

	// The track platform at a frame: what the game has, the index the scripts read off it
	// (BitFsTrackPlatformIndex), and whether Mario is on it.
	struct TrackFrame
	{
		int64_t frame = 0;
		int32_t action = 0;
		float pos[3] = {};
		int index = 0;
		bool underMario = false; // it is his platform, or his floor is one of its triangles
	};

	// The track platform on every frame from one frame of the movie to another. With
	// `pauseAt` a frame in between, the movie's inputs are replaced there by the pause
	// buffer's four: START, nothing, START, nothing, which freeze the level for three frames.
	class ReadTrack : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<TrackFrame> frames;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		ReadTrack(int64_t from, int64_t to, int64_t pauseAt) : _from(from), _to(to), _pauseAt(pauseAt) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_from);
			Record();
			while (int64_t(GetCurrentFrame()) < _to)
			{
				if (int64_t(GetCurrentFrame()) != _pauseAt)
				{
					AdvanceFrameRead();
					Record();
					continue;
				}
				for (uint16_t buttons : { uint16_t(Buttons::START), uint16_t(0), uint16_t(Buttons::START), uint16_t(0) })
				{
					AdvanceFrameWrite(Inputs(buttons, 0, 0));
					Record();
				}
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		void Record()
		{
			const MarioState* mario = *static_cast<MarioState* const*>(ReadState("gMarioState"));
			const Object* pool = static_cast<const Object*>(ReadState("gObjectPool"));
			const Object& track = pool[BitFsTrackPlatformSlot];
			TrackFrame f;
			f.frame = int64_t(GetCurrentFrame());
			f.action = track.oAction;
			f.pos[0] = track.oPosX;
			f.pos[1] = track.oPosY;
			f.pos[2] = track.oPosZ;
			f.index = BitFsTrackPlatformIndex(track);
			f.underMario = mario->marioObj->platform == &track || (mario->floor != nullptr && mario->floor->object == &track);
			CustomStatus.frames.push_back(f);
		}

		int64_t _from;
		int64_t _to;
		int64_t _pauseAt;
	};
}

// The index needs no game: it is read off the two fields in which the game counts the
// platform's moves for its track balls, the distance since the last ball and the count of
// the balls (BitFsObjects.hpp).
TEST_CASE("the track platform's index is read off the distance since its last ball and the count of its balls")
{
	Object platform = {};
	platform.oAction = TrackWaiting;
	CHECK(BitFsTrackPlatformIndex(platform) == 0);
	// A waiting platform is at 0 whatever the two fields hold.
	platform.oPlatformOnTrackBaseBallIndex = 3;
	platform.oPlatformOnTrackDistMovedSinceLastBall = 120.0f;
	CHECK(BitFsTrackPlatformIndex(platform) == 0);

	// The frame it starts: the action changes and nothing has moved.
	platform.oAction = TrackMoving;
	platform.oPlatformOnTrackBaseBallIndex = 0;
	platform.oPlatformOnTrackDistMovedSinceLastBall = 0.0f;
	CHECK(BitFsTrackPlatformIndex(platform) == 1);
	// Then 10 units a frame, the distance starting again at 300 with the count one higher.
	platform.oPlatformOnTrackDistMovedSinceLastBall = 10.0f;
	CHECK(BitFsTrackPlatformIndex(platform) == 2);
	platform.oPlatformOnTrackDistMovedSinceLastBall = 290.0f;
	CHECK(BitFsTrackPlatformIndex(platform) == 30);
	platform.oPlatformOnTrackBaseBallIndex = 1;
	platform.oPlatformOnTrackDistMovedSinceLastBall = 0.0f;
	CHECK(BitFsTrackPlatformIndex(platform) == 31);
	platform.oPlatformOnTrackBaseBallIndex = 36;
	platform.oPlatformOnTrackDistMovedSinceLastBall = 10.0f;
	CHECK(BitFsTrackPlatformIndex(platform) == 1082); // a lap of the BitFS track, back at its start

	// The threshold for a contact is past the activation and before the platform comes
	// alongside a pyramid (BitFsObjects.hpp).
	CHECK(BitFsTrackPlatformContactFrom == 100);
}

TEST_CASE("the track movie starts the track platform and hands over as the pyramid movie does"
	* doctest::skip(!HaveMovies()))
{
	LibSm64 game(DllConfig(LibSm64SaveMode::Dirty));
	M64 pyramidMovie(PyramidMoviePath());
	M64 trackMovie(TrackMoviePath());
	REQUIRE(pyramidMovie.load());
	REQUIRE(trackMovie.load());
	CHECK(LastFrame(trackMovie) == LastFrame(pyramidMovie) + TrackMovieShift);

	const Handover before = TopLevelScriptBuilder<ReadHandover>::Build(pyramidMovie).ImportResource(&game).Run(PyramidMovieFrame).handover;
	const Handover after = TopLevelScriptBuilder<ReadHandover>::Build(trackMovie).ImportResource(&game).Run(PyramidMovieFrame + TrackMovieShift).handover;

	// The platform: waiting where the level spawns it, against moving along its track, at the
	// track's z, its home moved along with it (why BitFsObjects.hpp does not check that home).
	CHECK(before.trackAction == TrackWaiting);
	CHECK(before.trackPos[0] == -5744.0f);
	CHECK(after.trackAction == TrackMoving);
	CHECK(after.trackPos[0] > -5744.0f + 1000.0f);
	CHECK(after.trackPos[2] == BitFsTrackZ);
	CHECK(after.trackHome[0] != before.trackHome[0]);
	CHECK(after.trackHome[2] == BitFsTrackZ);

	// Mario: the same run toward the setup's pyramid.
	const float dx = after.pos[0] - before.pos[0];
	const float dy = after.pos[1] - before.pos[1];
	const float dz = after.pos[2] - before.pos[2];
	const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
	MESSAGE("Mario at the stages' start: the track movie's is " << distance << " units from the pyramid movie's");
	CHECK(distance < 1.0f);
	CHECK(after.action == ACT_WALKING);
	CHECK(after.action == before.action);
	CHECK(after.faceYaw == before.faceYaw);
	CHECK(after.forwardVel == doctest::Approx(before.forwardVel).epsilon(0.001));

	// The setup's pyramid: flat and untouched in both.
	for (const Handover* h : { &before, &after })
	{
		CHECK(h->pyramidNormal[0] == 0.0f);
		CHECK(h->pyramidNormal[1] == 1.0f);
		CHECK(h->pyramidNormal[2] == 0.0f);
	}
}

// The index the scripts read off the platform (BitFsTrackPlatformIndex) against a count kept
// here from what the game does: 0 while the platform waits, 1 on the frame its action
// changes to moving, when it has not moved yet, and one more on every frame its position
// changes. A pause is written into the track movie at frame 3300, as the dive recover's
// pause buffer writes it: the level stands still for three frames, the platform with it,
// and the index does not count them. So an index is not a frame number less a constant.
//
// It also finds where the activation ends: the last frame on which the platform is under
// Mario, by what the game has when a frame ends. The threshold for a contact
// (BitFsTrackPlatformContactFrom) has to be past that index, and at or under the index at
// the frame the pipeline's corners are imported at, 16 frames before the stages' start.
// test_bitfs_corner.cpp finds the movie's last contact within a frame as well.
TEST_CASE("the track platform's index counts its updates since its last frame at rest, on the game"
	* doctest::skip(!HaveMovies()))
{
	LibSm64 game(DllConfig(LibSm64SaveMode::Dirty));
	M64 pyramidMovie(PyramidMoviePath());
	M64 trackMovie(TrackMoviePath());
	REQUIRE(pyramidMovie.load());
	REQUIRE(trackMovie.load());

	// The pyramid movie never starts the platform: index 0 on every frame.
	const std::vector<TrackFrame> waiting = TopLevelScriptBuilder<ReadTrack>::Build(pyramidMovie).ImportResource(&game).Run(int64_t(3050), int64_t(3400), int64_t(-1)).frames;
	REQUIRE(waiting.size() == 351);
	size_t notAtRest = 0;
	for (const TrackFrame& f : waiting)
		notAtRest += f.action != TrackWaiting || f.index != 0;
	CHECK(notAtRest == 0);

	// The track movie, with the pause at 3300.
	constexpr int64_t From = 3050;
	constexpr int64_t To = 3500;
	constexpr int64_t PauseAt = 3300;
	const std::vector<TrackFrame> frames = TopLevelScriptBuilder<ReadTrack>::Build(trackMovie).ImportResource(&game).Run(From, To, PauseAt).frames;
	REQUIRE(frames.size() == size_t(To - From + 1));
	REQUIRE(frames.front().action == TrackWaiting);

	int counted = 0;
	int64_t startFrame = -1;     // the frame the index is 1 at
	int64_t lastUnderMario = -1; // the last frame the platform is under Mario
	int indexLeft = -1;          // its index there
	int frozen = 0;              // frames on which the moving platform did not move
	int64_t firstFrozen = -1;
	size_t wrong = 0;
	std::string firstWrong;
	for (size_t i = 0; i < frames.size(); i++)
	{
		const TrackFrame& now = frames[i];
		if (i > 0)
		{
			const TrackFrame& before = frames[i - 1];
			const bool moved = now.pos[0] != before.pos[0] || now.pos[1] != before.pos[1] || now.pos[2] != before.pos[2];
			if (before.action != TrackMoving && now.action == TrackMoving)
			{
				CHECK_FALSE(moved); // the frame it starts, only the action changes
				counted = 1;
				startFrame = now.frame;
			}
			else if (moved)
			{
				CHECK(now.action == TrackMoving);
				counted++;
			}
			else if (now.action == TrackMoving)
			{
				frozen++;
				if (firstFrozen < 0)
					firstFrozen = now.frame;
			}
		}
		if (now.index != counted && wrong++ == 0)
			firstWrong = "frame " + std::to_string(now.frame) + ": the index reads " + std::to_string(now.index) + ", the count is " + std::to_string(counted);
		if (now.underMario)
		{
			lastUnderMario = now.frame;
			indexLeft = now.index;
		}
	}
	if (wrong > 0)
		MESSAGE(firstWrong);
	CHECK(wrong == 0);

	// The pause: the frame START is pressed on plays, then three frames stand still.
	CHECK(frozen == 3);
	CHECK(firstFrozen == PauseAt + 2);
	CHECK(frames.back().index == int(To - startFrame) + 1 - 3);

	// The activation: Mario is on the platform as it starts and for its first frames.
	const TrackFrame& import = frames[size_t(PyramidMovieFrame + TrackMovieShift - 16 - From)];
	MESSAGE("the platform starts at frame " << startFrame << " (index 1); it is under Mario for the last time at frame " << lastUnderMario << ", index " << indexLeft
		<< "; at frame " << import.frame << ", where the pipeline's corners are imported, its index is " << import.index);
	CHECK(startFrame == 3116);
	CHECK(lastUnderMario == 3132);
	CHECK(indexLeft == 17);
	CHECK(indexLeft < BitFsTrackPlatformContactFrom);
	CHECK(import.index == 148);
	CHECK(import.index >= BitFsTrackPlatformContactFrom);
}

TEST_CASE("the track movie is what the script makes of the pyramid movie"
	* doctest::skip(!HaveMovies() || Env("TASFW_TRACK_MOVIE_REBUILD").empty()))
{
	LibSm64 game(DllConfig(LibSm64SaveMode::Dirty));
	M64 pyramidMovie(PyramidMoviePath());
	M64 trackMovie(TrackMoviePath());
	REQUIRE(pyramidMovie.load());
	REQUIRE(trackMovie.load());

	const std::filesystem::path rebuilt = std::filesystem::temp_directory_path() / "tasfw-track-movie-rebuild.m64";
	// 3001: the frame the pyramid movie enters BitFS (dllcheck --levels).
	auto status = TopLevelScriptBuilder<BitFsStartTrackPlatform>::Build(pyramidMovie).ImportResource(&game).Run(int64_t(3001), LastFrame(pyramidMovie), rebuilt);
	for (const std::string& line : status.log)
		MESSAGE(line);
	REQUIRE(status.asserted);
	CHECK(status.shift == TrackMovieShift);

	M64 again(rebuilt);
	REQUIRE(again.load());
	CHECK(again.frames.size() == trackMovie.frames.size());
	size_t different = 0;
	for (const auto& [frame, inputs] : trackMovie.frames)
	{
		auto it = again.frames.find(frame);
		different += it == again.frames.end() || !(it->second == inputs);
	}
	CHECK(different == 0);
	std::filesystem::remove(rebuilt);
}
