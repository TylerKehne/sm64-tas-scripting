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

// movies/bitfs-pyramid-track-jp.m64: the pyramid movie with the track platform started
// (the BitFsStartTrackPlatform script, the trackstart tool). What a stage needs of it is
// checked here against the pyramid movie itself: the platform waits in the one and moves
// in the other, and at the frame the pipeline's stages start from, 3250 of the pyramid
// movie and 29 frames later in the track movie, Mario is in the same run, within a unit,
// with the same speed and facing, and the pyramid he is about to dive onto is untouched.
// Runs on the JP game with the two movies side by side (TASFW_M64 naming the pyramid
// movie); the US game's run of this group has no track movie and skips it.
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
