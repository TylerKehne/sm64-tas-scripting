#include <doctest/doctest.h>

#include <Scattershot_BitfsScEnding.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

// The pyramid's top face as the ending's metric script computes it (BitfsScEndingMetrics::Face),
// against the game itself: the maintainer's movies replayed through the DLL with its own
// find_floor and find_ceil called along Mario's fall (ROADMAP 4.11, 2026-10-10). The
// pyramid's home is (-1945, -3225, -715), the lava at -3071; the positions are relative to
// the home and the heights above the lava. The game's edges are where find_floor, scanned a
// unit at a time, stops finding the top, so they are good to a unit; its normals and its
// sides' heights come from the face's vertices truncated to shorts, toward zero, which puts
// an edge on a negative side up to a unit nearer the apex than this geometry's and a
// side's height within 2.5 of it.
namespace
{
	using Face = BitfsScEndingMetrics::Face;
	using Placement = BitfsScEndingMetrics::Placement;

	constexpr float HomeX = -1945.0f;
	constexpr float HomeY = -3225.0f;
	constexpr float HomeZ = -715.0f;
	constexpr float Lava = BitfsScEndingMetrics::LavaHeight;

	Face FaceOf(float nx, float ny, float nz) { return Face::Of(nx, ny, nz, HomeX, HomeY, HomeZ); }

	// A frame of a movie: the stored normal, Mario's position and the game's +x or -z edge
	// at his position, with the top's height at that edge.
	struct Frame
	{
		float nx, ny, nz, marioX, marioZ, edge, edgeHeight;
	};
}

TEST_CASE("sc-ending: the face's edges and heights are the game's")
{
	// The uscz movie (2026-10-10, frames 3474 to 3482): the +x edge at Mario's z, and the +z edge
	// at his x (418, 416, 413, 411).
	const Frame uscz[] = {
		{ -0.233f, 0.789f, 0.454f, 244.1f, 309.2f, 244.0f, 106.1f },
		{ -0.203f, 0.799f, 0.444f, 253.7f, 318.2f, 254.0f, 93.7f },
		{ -0.163f, 0.819f, 0.424f, 264.0f, 291.1f, 263.0f, 99.3f },
		{ -0.153f, 0.829f, 0.414f, 273.3f, 287.5f, 266.0f, 99.5f },
	};
	const float usczPlusZ[] = { 418.0f, 416.0f, 413.0f, 411.0f };
	for (size_t i = 0; i < 4; i++)
	{
		const Frame& f = uscz[i];
		const Face face = FaceOf(f.nx, f.ny, f.nz);
		const float x = HomeX + f.marioX;
		const float z = HomeZ + f.marioZ;
		CHECK(std::fabs(face.EdgeOut(1, 0, x, z) - f.edge) <= 1.5f);
		CHECK(std::fabs(face.TopHeight(HomeX + face.EdgeOut(1, 0, x, z), z) - Lava - f.edgeHeight) <= 1.5f);
		CHECK(std::fabs(face.EdgeOut(0, 1, x, z) - usczPlusZ[i]) <= 1.5f);
	}

	// The uscx movie (pyramid_-1945_northeast, frames 4442 to 4449): the -z edge, at a constant z.
	const Frame uscx[] = {
		{ 0.428f, 0.815f, 0.277f, 294.8f, -205.1f, 204.0f, 123.4f },
		{ 0.398f, 0.845f, 0.247f, 278.0f, -221.6f, 217.0f, 130.2f },
		{ 0.368f, 0.875f, 0.217f, 243.8f, -233.7f, 229.0f, 142.7f },
		{ 0.358f, 0.885f, 0.207f, 241.5f, -243.4f, 233.0f, 142.4f },
	};
	for (const Frame& f : uscx)
	{
		const Face face = FaceOf(f.nx, f.ny, f.nz);
		const float x = HomeX + f.marioX;
		const float z = HomeZ + f.marioZ;
		CHECK(std::fabs(face.EdgeOut(0, -1, x, z) - f.edge) <= 1.5f);
		CHECK(std::fabs(face.TopHeight(x, HomeZ - face.EdgeOut(0, -1, x, z)) - Lava - f.edgeHeight) <= 1.5f);
	}

	// The sides: the ceiling the game finds under the face, and its normal, on the squish
	// frames. uscz 3482 at (264, 291): 94.3 above the lava, normal (0.810, -0.496, -0.312);
	// uscx 4449 at (230, -230): 142.2, normal (-0.201, -0.499, -0.843). And the top at the uscx
	// cancel's pushed spot, (322, -233): 110.2.
	{
		const Face face = FaceOf(-0.153f, 0.829f, 0.414f);
		CHECK(std::fabs(face.SideHeight(1, 0, HomeX + 264.0f, HomeZ + 291.0f) - Lava - 94.3f) <= 1.5f);
		CHECK(std::fabs(face.SideNormalY(1, 0) - (-0.4959f)) <= 0.004f);
		float dirX, dirZ;
		face.SideNormalDirection(1, 0, dirX, dirZ);
		CHECK(std::fabs(dirX - 0.934f) <= 0.01f);
		CHECK(std::fabs(dirZ - (-0.359f)) <= 0.01f);
	}
	{
		const Face face = FaceOf(0.358f, 0.885f, 0.207f);
		CHECK(std::fabs(face.SideHeight(0, -1, HomeX + 230.0f, HomeZ - 230.0f) - Lava - 142.2f) <= 3.0f); // the game's vertices truncate toward zero: its -z edge sits at -233, this geometry's at -234
		CHECK(std::fabs(face.SideNormalY(0, -1) - (-0.4988f)) <= 0.004f);
		CHECK(std::fabs(face.TopHeight(HomeX + 322.0f, HomeZ - 233.0f) - Lava - 110.2f) <= 1.5f);
		float dirX, dirZ;
		face.SideNormalDirection(0, -1, dirX, dirZ);
		CHECK(std::fabs(dirX - (-0.235f)) <= 0.01f);
		CHECK(std::fabs(dirZ - (-0.972f)) <= 0.01f);
	}

	// The ends of the +x edge: the +z corner where the +z edge is (411 at 3482), the -z end a
	// unit nearer the apex.
	{
		const Face face = FaceOf(-0.153f, 0.829f, 0.414f);
		CHECK(std::fabs(face.CornerAlong(1, 0, 0.0f, 1.0f) - 411.0f) <= 1.5f);
		CHECK(std::fabs(face.CornerAlong(1, 0, 0.0f, -1.0f) - 139.4f) <= 1.5f); // the -z end, as a coordinate along -z
		CHECK(face.Rise(0.0f, 1.0f) < 0.0f); // downhill toward +z: the +z side is the low one
	}
}

// The catch and its cancel, on the frames the game was asked about (ROADMAP 4.11, 2026-10-10,
// and 4.30, 2026-11-28). The pushes are the small bully's: the knockback happens within its
// hurtbox's 63 units and sets Mario 115 from it (the bully's 73, Mario's 37, the padding 5),
// so a push is over 52 and at most 115. The next frame's face is the one the squish is judged
// against, the normal stepped 0.01 toward flat from the frame before.
TEST_CASE("sc-ending: the catch's pushes are the ones the game cancels with")
{
	std::array<Placement, BitfsScEndingMetrics::MaxPlacements> placements;
	const BitfsScEndingMetrics::PushRange pushes; // over 52, at most 115
	const float shortest = pushes.shortest + BitfsScEndingMetrics::ReachMargin;
	const float step = (pushes.longest - pushes.shortest - 2.0f * BitfsScEndingMetrics::ReachMargin) / float(BitfsScEndingMetrics::PushCount - 1);
	// Whether a push within a step of the one given is among those offered.
	auto offers = [&](int count, float push)
	{
		for (int i = 0; i < count; i++)
			if (std::fabs(placements[i].push - push) <= step)
				return true;
		return false;
	};

	// The uscz movie's own squish: caught at 3482 from (264.0, 291.1) 13.7 above the lava, the
	// +x edge standing 99 there: every push in the game was a pancake.
	{
		const Face next = FaceOf(-0.153f, 0.829f, 0.414f);
		CHECK(BitfsScEndingMetrics::CatchPlacements(next, 1, 0, HomeX + 264.0f, Lava + 13.7f, HomeZ + 291.1f, pushes, placements) == 0);
	}

	// The same movie with Mario set at (254, 202) at the start of 3481, 37.7 above the lava,
	// where the edge stands 146: the pushes of 80.5, 69 and 57.5 straight down the edge gave
	// idle at -413, 105 to 116 above the lava.
	{
		const Face next = FaceOf(-0.163f, 0.819f, 0.424f);
		const int count = BitfsScEndingMetrics::CatchPlacements(next, 1, 0, HomeX + 254.0f, Lava + 37.7f, HomeZ + 202.0f, pushes, placements);
		CHECK(count >= 3);
		for (int i = 0; i < count; i++)
		{
			CHECK(placements[i].dirZ > 0.95f); // down the edge, +z
			CHECK(placements[i].spotHeight > 100.0f - BitfsScEndingMetrics::CatchSlack);
			CHECK(placements[i].spotHeight <= 37.7f + 78.0f + BitfsScEndingMetrics::CatchSlack);
			CHECK(placements[i].push > pushes.shortest);
			CHECK(placements[i].push < pushes.longest);
			if (i > 0)
				CHECK(placements[i].push >= placements[i - 1].push); // the shortest first
		}
		CHECK(offers(count, 57.5f));
		CHECK(offers(count, 69.0f));
		CHECK(offers(count, 80.5f));
	}

	// The uscx movie's cancel: caught at 4449 from (243.8, -233.7) 62.5 above the lava. The
	// game cancels the squish with the pushed spot from 52.5 to 102.5 units along the -z edge
	// toward +x and 2.5 to 8.5 units in over the top (the sweep of 2026-11-28): the shortest
	// push is offered first, in its five directions, and none past where the top stands 100.
	{
		const Face next = FaceOf(0.358f, 0.885f, 0.207f);
		const int count = BitfsScEndingMetrics::CatchPlacements(next, 0, -1, HomeX + 243.8f, Lava + 62.5f, HomeZ - 233.7f, pushes, placements);
		REQUIRE(count >= BitfsScEndingMetrics::PushDirections);
		for (int i = 0; i < count; i++)
		{
			CHECK(placements[i].dirX > 0.95f); // along the edge toward +x, the low end
			CHECK(placements[i].dirZ > 0.0f);  // and in over the top
			CHECK(placements[i].spotHeight > 100.0f - BitfsScEndingMetrics::CatchSlack);
			CHECK(placements[i].spotHeight <= 62.5f + 78.0f + BitfsScEndingMetrics::CatchSlack);
		}
		for (int i = 0; i < BitfsScEndingMetrics::PushDirections; i++)
			CHECK(placements[i].push == doctest::Approx(shortest));
		// The five directions of a push: the middle of the strip, then just inside its
		// shallow and its deep end, the least angle in over the top and the greatest, then
		// just outside either end.
		CHECK(placements[1].dirZ < placements[0].dirZ);
		CHECK(placements[2].dirZ > placements[0].dirZ);
		CHECK(placements[3].dirZ < placements[1].dirZ);
		CHECK(placements[4].dirZ > placements[2].dirZ);
		CHECK(placements[count - 1].push < 112.0f);
		CHECK(offers(count, 102.5f));
	}

	// Near the top's end (the sweep of 2026-11-28, a slide to the edge's fall at frame 3616 of
	// a run on the committed setup, the squish off the +z edge): Mario 53 units from the end
	// along the edge, 54.9 above the lava, the top 140 above it. The game cancelled the squish
	// with a push of 52.5 and with none longer. Ten units nearer the end no push reaches the
	// top.
	{
		const Face next = BitfsScEndingMetrics::NextFace(FaceOf(-0.2472643f, 0.8749903f, -0.2378104f));
		const float x = -2283.5920f;
		const float z = -492.2546f;
		const int count = BitfsScEndingMetrics::CatchPlacements(next, 0, 1, x, Lava + 54.8809f, z, pushes, placements);
		REQUIRE(count >= 1);
		CHECK(placements[0].push == doctest::Approx(shortest));
		CHECK(placements[0].dirX < -0.95f); // along the edge toward -x, the low end
		CHECK(placements[count - 1].push < 57.5f);
		CHECK(BitfsScEndingMetrics::CatchPlacements(next, 0, 1, x - 10.0f, Lava + 54.8809f, z, pushes, placements) == 0);
	}

	// No catch: Mario far outside the edge (the uscz leave, 3474, against the face of 3475,
	// Mario 4 outside it), and Mario on the top's own level (its floor, not the lava).
	{
		const Face next = FaceOf(-0.223f, 0.799f, 0.444f);
		CHECK(BitfsScEndingMetrics::CatchPlacements(next, 1, 0, HomeX + 244.1f + 10.0f, Lava + 105.8f, HomeZ + 309.2f, pushes, placements) == -1);
		CHECK(BitfsScEndingMetrics::CatchPlacements(next, 1, 0, HomeX + 240.0f, Lava + 100.0f, HomeZ + 309.2f, pushes, placements) == -1);
	}
}

// The air model (BitfsScEndingMetrics::AirStep) against frames the game played (ROADMAP 4.11,
// 2026-10-21): the uscz movie's rollout at 3470 and the northeast movie's landing at 4440,
// the states read from the game before the frame and the results after it, exact to the
// float. The floor triangle is the one the game found under Mario, its vertices as it
// truncated them. A frame on the game itself, 321 sticks at every dive recover frame of both
// movies, is bitfs-turn --test's.
TEST_CASE("sc-ending: the side's steepness a number of frames on")
{
	// Two stored normals of the committed setup's squish cancels, a few frames before the
	// squish: the +z edge of the uscx ending and the +x edge of the uscz one.
	struct Edge
	{
		float nx, ny, nz;
		int outX, outZ;
	};
	const Edge edges[2] = { { -0.277264161f, 0.905f, -0.268810417f, 0, 1 }, { -0.257264161f, 0.915f, -0.297810417f, 1, 0 } };
	for (const Edge& edge : edges)
	{
		const Face face = FaceOf(edge.nx, edge.ny, edge.nz);
		const float limit = BitfsScEndingMetrics::SteepCeiling - BitfsScEndingMetrics::SteepSlack;
		CHECK(face.SideNormalY(edge.outX, edge.outZ) > limit);
		CHECK(BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, 0, 0));

		// Off the platform on every frame it is the face stepped toward flat, frame by frame.
		Face later = face;
		int steepFrames = 0;
		for (int steps = 1; steps <= 12; steps++)
		{
			later = BitfsScEndingMetrics::NextFace(later);
			const bool steep = later.SideNormalY(edge.outX, edge.outZ) > limit;
			CHECK(BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, steps, 0) == steep);
			if (steep)
				steepFrames = steps;
		}
		// It is steep for a while and then not: the tilt across the edge runs out.
		CHECK(steepFrames >= 2);
		CHECK(steepFrames <= 10);
		CHECK(!BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, 12, 0));

		// A platform frame never makes the side less steep than a frame off the platform, and
		// enough of them keep it steep a frame longer.
		for (int steps = 1; steps <= 12; steps++)
		{
			for (int platformSteps = 0; platformSteps < steps; platformSteps++)
			{
				if (BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, steps, platformSteps))
					CHECK(BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, steps, platformSteps + 1));
			}
		}
		CHECK(BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, steepFrames + 1, steepFrames + 1));
		// The three hover frames a fall can have do not keep it steep nine frames on.
		CHECK(!BitfsScEndingMetrics::SideSteepAfter(face, edge.outX, edge.outZ, 9, 3));
	}
}

TEST_CASE("sc-ending: the air model's top and frames are the game's")
{
	using AirStep = BitfsScEndingMetrics::AirStep;

	// uscz 3470: the rollout's second air frame, Mario within the band.
	{
		auto pyramid = AirStep::Pyramid::Of(-0.282596439f, 0.788267434f, 0.403786302f, HomeX, HomeY, HomeZ);
		const AirStep::Pyramid::Triangle& t = pyramid.top[0];
		CHECK(t.v[0][0] == -1794); CHECK(t.v[0][1] == -2735); CHECK(t.v[0][2] == -857);
		CHECK(t.v[1][0] == -2281); CHECK(t.v[1][1] == -3193); CHECK(t.v[1][2] == -305);
		CHECK(t.v[2][0] == -1704); CHECK(t.v[2][1] == -2986); CHECK(t.v[2][2] == -305);
		CHECK(t.nx == -0.304062217f);
		CHECK(t.ny == 0.847555101f);
		CHECK(t.nz == 0.43496725f);
		CHECK(t.originOffset == 2145.34253f);
		bool isTop = false;
		CHECK(pyramid.FindFloor(-1839.73254f, -3006.49585f, -353.76535f, isTop) == -3009.79785f);
		CHECK(isTop);
		// 78 under the top the floor is the lava's.
		CHECK(pyramid.FindFloor(-1839.73254f, -3100.0f, -353.76535f, isTop) == BitfsScEndingMetrics::LavaHeight);
		CHECK(!isTop);

		AirStep::Mario mario;
		mario.x = -1839.73254f; mario.y = -3006.49585f; mario.z = -353.76535f;
		mario.vx = 39.2854691f; mario.vy = 26.0f; mario.vz = -23.883255f;
		mario.forwardVel = 44.9774094f;
		mario.yaw = 19910;
		mario.action = ACT_FORWARD_ROLLOUT;
		mario.onPlatform = true;
		// The stick (52, -52) with the camera at -8192: intended yaw 0, magnitude 32.
		REQUIRE(AirStep::Frame(mario, pyramid, 0, 32.0f, false));
		CHECK(mario.x == -1793.89856f);
		CHECK(mario.y == -2984.48804f);
		CHECK(mario.z == -358.886658f);
		CHECK(mario.vx == 43.8184586f);
		CHECK(mario.vy == 22.0f);
		CHECK(mario.vz == -5.38126278f);
		CHECK(mario.forwardVel == 43.128582f);
		CHECK(mario.action == ACT_FORWARD_ROLLOUT);
		CHECK(!mario.landed);
		CHECK(mario.floorHeight == -2996.25073f);
		CHECK(mario.floorIsTop);
		CHECK(!mario.onPlatform);
		CHECK(pyramid.nx == -0.272596449f);
		CHECK(pyramid.ny == 0.798267424f);
		CHECK(pyramid.nz == 0.413786292f);
	}

	// northeast 4440: the rollout's last frame, landing on the top with a neutral stick.
	{
		auto pyramid = AirStep::Pyramid::Of(0.397753477f, 0.824108064f, 0.307154357f, HomeX, HomeY, HomeZ);
		AirStep::Mario mario;
		mario.x = -1647.33081f; mario.y = -2940.73901f; mario.z = -894.193176f;
		mario.vx = -19.6207047f; mario.vy = 18.0f; mario.vz = -41.75243f;
		mario.forwardVel = 46.1080132f;
		mario.yaw = -28518;
		mario.action = ACT_FORWARD_ROLLOUT;
		mario.onPlatform = true;
		REQUIRE(AirStep::Frame(mario, pyramid, -28518, 0.0f, false));
		CHECK(mario.landed);
		CHECK(mario.action == ACT_FREEFALL_LAND_STOP);
		CHECK(mario.x == -1650.3125f);
		CHECK(mario.y == -2940.86816f);
		CHECK(mario.z == -907.870483f);
		CHECK(mario.forwardVel == 44.7580147f);
		CHECK(mario.vy == 14.0f);
		CHECK(mario.floorHeight == -2940.86816f);
		CHECK(mario.onPlatform);
		CHECK(pyramid.nx == 0.407753468f);
		CHECK(pyramid.ny == 0.821199536f);
		CHECK(pyramid.nz == 0.297154367f);
	}

	// The frame after a hover (the ending on the corner resource, from a dive recover's slow
	// leave, 2026-11-30): Mario in the air within the band, the pyramid his platform since
	// the frame before only, a neutral stick. The game carries a Mario with the tilt only
	// when he was its platform at the tilt before as well, so the pyramid tilts toward him
	// and he is not moved: he falls 4 and drifts his speed along his facing, as the game has
	// him. A Mario who had been on it is carried, and is somewhere else.
	{
		auto pyramid = AirStep::Pyramid::Of(-0.247264311f, 0.810125589f, -0.287810385f, HomeX, HomeY, HomeZ);
		pyramid.marioOnPlatform = false;
		AirStep::Mario mario;
		mario.x = -2275.98096f; mario.y = -2918.92505f; mario.z = -527.316895f;
		mario.vy = -4.0f;
		mario.forwardVel = 0.452557445f;
		mario.yaw = 0;
		mario.action = ACT_FREEFALL;
		mario.onPlatform = true;
		const AirStep::Mario before = mario;
		REQUIRE(AirStep::Frame(mario, pyramid, 0, 0.0f, false));
		CHECK(mario.x == -2275.98096f);
		CHECK(mario.y == -2922.92505f);
		CHECK(mario.z == -527.214355f);
		CHECK(mario.vy == -8.0f);
		CHECK(mario.forwardVel == 0.102557451f);
		CHECK(mario.action == ACT_FREEFALL);
		CHECK(!mario.landed);
		CHECK(mario.onPlatform);
		// The pyramid tilted toward him all the same, and he is its platform's from here on.
		CHECK(pyramid.nx < -0.247264311f);
		CHECK(pyramid.marioOnPlatform);

		auto carrying = AirStep::Pyramid::Of(-0.247264311f, 0.810125589f, -0.287810385f, HomeX, HomeY, HomeZ);
		CHECK(carrying.marioOnPlatform);
		AirStep::Mario carried = before;
		REQUIRE(AirStep::Frame(carried, carrying, 0, 0.0f, false));
		CHECK(carried.x != mario.x);
		CHECK(carrying.nx == pyramid.nx);

		// A frame off the platform clears it: the next frame on it is not carried either.
		float x = 0.0f, y = 0.0f, z = 0.0f;
		carrying.Tilt(x, y, z, false);
		CHECK(!carrying.marioOnPlatform);
	}

	// A frame stopped under the face (the ending on the corner resource, a dive recover's
	// fall, 2026-11-30). The stick would take Mario in under the squish edge, where the
	// side face is a ceiling within 160 over him. The game does not take such a quarter
	// step: his height alone changes, and the fall loses its speed (AIR_STEP_HIT_WALL).
	// Here the first quarter steps are still beside the edge and are taken, so he moves
	// part of the way, then falls straight down with no speed left.
	{
		auto pyramid = AirStep::Pyramid::Of(-0.207264289f, 0.849281609f, -0.247810408f, HomeX, HomeY, HomeZ);
		pyramid.marioOnPlatform = false;
		AirStep::Mario mario;
		mario.x = -2303.06494f; mario.y = -2978.67725f; mario.z = -497.133179f;
		mario.vy = -24.0f;
		mario.forwardVel = 5.06851578f;
		mario.yaw = -5401;
		mario.action = ACT_FREEFALL;
		mario.onPlatform = false;
		REQUIRE(AirStep::Frame(mario, pyramid, -25882, 32.0f, false));
		CHECK(mario.x == -2310.61914f);
		CHECK(mario.y == -3002.67725f);
		CHECK(mario.z == -497.866333f);
		CHECK(mario.vy == -28.0f);
		CHECK(mario.forwardVel == 0.0f);
		CHECK(mario.hitWall);
		CHECK(!mario.landed);
		CHECK(mario.action == ACT_FREEFALL);
		CHECK(!mario.onPlatform);

		// The pyramid a frame on squishes him there, as the game did: he is under the top
		// and the side over him is within 150 of the lava.
		float x = 0.0f, y = 0.0f, z = 0.0f;
		pyramid.Tilt(x, y, z, false);
		CHECK(pyramid.nx == -0.187264279f);
		CHECK(pyramid.ny == 0.86928159f);
		CHECK(pyramid.nz == -0.227810398f);
		CHECK(pyramid.Squishes(mario.x, mario.y, mario.z));
		bool isTop = false, underTop = false;
		CHECK(pyramid.FindFloor(mario.x, mario.y, mario.z, isTop, underTop) == BitfsScEndingMetrics::LavaHeight);
		CHECK(!isTop);
		CHECK(underTop);
		const float ceiling = pyramid.FindCeil(mario.x, BitfsScEndingMetrics::LavaHeight + 80.0f, mario.z);
		CHECK(ceiling > BitfsScEndingMetrics::LavaHeight);
		CHECK(ceiling <= BitfsScEndingMetrics::LavaHeight + BitfsScEndingMetrics::SquishSpace);
		// Beside the pyramid there is no ceiling, and no squish.
		CHECK(pyramid.FindCeil(mario.x, BitfsScEndingMetrics::LavaHeight + 80.0f, mario.z + 100.0f) == AirStep::Pyramid::NoCeiling);
		CHECK(!pyramid.Squishes(mario.x, mario.y, mario.z + 100.0f));
	}

	// The squish by the game's own test, on four more states of those falls: two the game
	// squished on the next frame, two beside the edge that it did not.
	{
		CHECK(AirStep::Pyramid::Of(-0.177264273f, 0.882218659f, -0.217810392f, HomeX, HomeY, HomeZ).Squishes(-2277.13062f, -3025.41333f, -493.751709f));
		CHECK(AirStep::Pyramid::Of(-0.197264284f, 0.8592816f, -0.217810392f, HomeX, HomeY, HomeZ).Squishes(-2312.78027f, -3007.10986f, -494.862305f));
		CHECK(!AirStep::Pyramid::Of(-0.207264289f, 0.849281609f, -0.287810385f, HomeX, HomeY, HomeZ).Squishes(-2294.53027f, -2911.74634f, -523.402466f));
		CHECK(!AirStep::Pyramid::Of(-0.217264295f, 0.842218697f, -0.277810395f, HomeX, HomeY, HomeZ).Squishes(-2280.43994f, -2910.71582f, -526.828125f));
	}

	// What the model refuses: a walk without the dive's B, a slide without B.
	{
		auto pyramid = AirStep::Pyramid::Of(-0.3f, 0.8f, 0.4f, HomeX, HomeY, HomeZ);
		AirStep::Mario mario;
		mario.action = ACT_WALKING;
		mario.forwardVel = 30.0f;
		CHECK(!AirStep::Frame(mario, pyramid, 0, 32.0f, false));
		CHECK(!AirStep::Frame(mario, pyramid, 0, 16.0f, true)); // a stick at or under 48 raw is a punch
		mario.action = ACT_DIVE_SLIDE;
		CHECK(!AirStep::Frame(mario, pyramid, 0, 32.0f, false));
	}
}

namespace
{
	using AirStep = BitfsScEndingMetrics::AirStep;
	using FallSearch = BitfsScEndingMetrics::FallSearch;

	// The sticks the stage's fall plays, with no turn: neutral, and 16 directions from
	// Mario's facing at a full and at a half stick.
	std::vector<FallSearch::Stick> FallSticks(int16_t facing)
	{
		std::vector<FallSearch::Stick> sticks;
		sticks.push_back(FallSearch::Stick{ facing, 0.0f });
		for (int direction = 0; direction < 16; direction++)
		{
			for (float magnitude : { 32.0f, 16.0f })
				sticks.push_back(FallSearch::Stick{ int16_t(facing + direction * 4096), magnitude });
		}
		return sticks;
	}

	// A fall played in the air model on sticks given a frame at a time, by the search's own
	// rules: where it ends in a catch, the frames it took. A landing, a fourth hover frame
	// or a squish no push cancels ends it with nothing: 0. With a dive frame, B is pressed
	// on that frame of the fall, the dive in the air, and the fall is a dive from there; a
	// dive still fast enough at the squish to attack the bully is no catch.
	template <typename TStick>
	int PlayFall(AirStep::Mario& mario, AirStep::Pyramid& pyramid, const BitfsScEndingMetrics::PushRange& pushes, int frames, TStick stickOf, int diveFrame = 0)
	{
		std::array<Placement, BitfsScEndingMetrics::MaxPlacements> placements;
		int hovers = 0;
		for (int frame = 1; frame <= frames; frame++)
		{
			const FallSearch::Stick stick = stickOf(frame);
			const uint32_t action = diveFrame != 0 && frame >= diveFrame ? uint32_t(ACT_DIVE) : uint32_t(ACT_FREEFALL);
			if (!AirStep::Frame(mario, pyramid, stick.yaw, stick.mag, frame == diveFrame) || mario.landed || mario.action != action)
				return 0;
			if (mario.onPlatform)
			{
				if (++hovers > 3)
					return 0;
				continue;
			}
			AirStep::Pyramid next = pyramid;
			float x = 0.0f, y = 0.0f, z = 0.0f;
			next.Tilt(x, y, z, false);
			if (!next.Squishes(mario.x, mario.y, mario.z))
				continue;
			if (BitfsScEndingMetrics::Attacks(mario.action, mario.forwardVel))
				return 0;
			return BitfsScEndingMetrics::CatchPlacements(next.ToFace(), 0, 1, mario.x, mario.y, mario.z, pushes, placements) > 0 ? frame : 0;
		}
		return 0;
	}
}

// The fall searched in the air model (ROADMAP 4.27), without the game. From a dive
// recover's slow leave off the +z edge (the ending on the corner resource, 2026-11-30,
// where the game cancelled squishes over 32 units of the edge):
// - Every catch the search reports is a fall the model plays to that very state, frame by
//   frame on the sticks it names, and the state is a catch by the game's squish test and
//   the pushes' test.
// - The search leaves out nothing a fall can find. Falls on random sticks, and falls that
//   change one stick of a catch's own, are played in the model alone, with none of the
//   search's rules for dropping a state. Each one that ends in a catch has a catch of the
//   search after as many frames within 2 units of it along the edge.
// - A state with no catch ahead is refused before a stick is played, or costs little.
TEST_CASE("sc-ending: the searched fall reports falls the air model plays, and misses none a blind fall finds")
{
	const BitfsScEndingMetrics::PushRange pushes;
	auto pyramid = AirStep::Pyramid::Of(-0.257264316f, 0.801365376f, -0.297810376f, HomeX, HomeY, HomeZ);
	AirStep::Mario mario;
	mario.x = -2273.86084f; mario.y = -2919.07349f; mario.z = -526.627319f;
	mario.vy = 0.0f;
	mario.forwardVel = 7.42166948f;
	mario.yaw = -5021;
	mario.action = ACT_FREEFALL;
	const std::vector<FallSearch::Stick> sticks = FallSticks(mario.yaw);

	FallSearch search;
	REQUIRE(search.Start(mario, pyramid, 0, 1, pushes, 10, 3));
	search.Search(sticks.data(), int(sticks.size()));
	const std::vector<FallSearch::Catch> catches = search.Catches();
	const size_t statesPlayed = search.StatesPlayed();
	CHECK(!search.Overflowed());
	// 2,606 catches from 15,890 states played when this was written: the catches must not
	// become fewer, and the states are what the search costs.
	REQUIRE(catches.size() >= 2500);
	CHECK(statesPlayed < 25000);

	// Every catch is the model's fall.
	int replayed = 0;
	float low = INFINITY, high = -INFINITY;
	float slowest = INFINITY, fastest = -INFINITY;
	for (const FallSearch::Catch& found : catches)
	{
		FallSearch::Path path = {};
		search.Sticks(found, path);
		AirStep::Mario fallen = mario;
		AirStep::Pyramid tilted = pyramid;
		const int frames = PlayFall(fallen, tilted, pushes, found.frames, [&](int frame) { return sticks[path[size_t(frame) - 1]]; });
		replayed += frames == found.frames && fallen.x == found.x && fallen.y == found.y && fallen.z == found.z && fallen.forwardVel == found.speed ? 1 : 0;
		low = std::min(low, found.x);
		high = std::max(high, found.x);
		slowest = std::min(slowest, found.speed);
		fastest = std::max(fastest, found.speed);
	}
	CHECK(replayed == int(catches.size()));
	CHECK(high - low > 33.0f);

	// Blind falls: random sticks, then one stick of a catch's own changed.
	uint32_t seed = 20261130u;
	auto draw = [&](uint32_t bound)
	{
		seed = seed * 1664525u + 1013904223u;
		return (seed >> 8) % bound;
	};
	auto missed = [&](int frames, float x)
	{
		for (const FallSearch::Catch& found : catches)
		{
			if (found.frames == frames && std::fabs(found.x - x) <= 2.0f)
				return false;
		}
		return true;
	};
	int blind = 0, blindMissed = 0;
	for (int fall = 0; fall < 40000; fall++)
	{
		AirStep::Mario fallen = mario;
		AirStep::Pyramid tilted = pyramid;
		const int frames = PlayFall(fallen, tilted, pushes, 10, [&](int) { return sticks[draw(uint32_t(sticks.size()))]; });
		if (frames == 0)
			continue;
		blind++;
		blindMissed += missed(frames, fallen.x) ? 1 : 0;
	}
	int changed = 0, changedMissed = 0;
	for (int fall = 0; fall < 20000; fall++)
	{
		const FallSearch::Catch& found = catches[draw(uint32_t(catches.size()))];
		FallSearch::Path path = {};
		search.Sticks(found, path);
		path[draw(uint32_t(found.frames))] = uint8_t(draw(uint32_t(sticks.size())));
		AirStep::Mario fallen = mario;
		AirStep::Pyramid tilted = pyramid;
		const int frames = PlayFall(fallen, tilted, pushes, 10, [&](int frame) { return sticks[frame <= found.frames ? path[size_t(frame) - 1] : 0]; });
		if (frames == 0)
			continue;
		changed++;
		changedMissed += missed(frames, fallen.x) ? 1 : 0;
	}
	CHECK(blindMissed == 0);
	CHECK(changedMissed == 0);
	char line[300];
	std::snprintf(line, sizeof(line), "%zu catches from %zu states played, over %.1f units of the edge and speeds %.1f to %.1f; %d blind falls and %d changed falls ended in a catch, %d and %d of them not among the search's",
		catches.size(), statesPlayed, double(high - low), double(slowest), double(fastest), blind, changed, blindMissed, changedMissed);
	MESSAGE(line);

	// No frames to fall in, and a Mario far out from the edge: refused.
	CHECK(!search.Start(mario, pyramid, 0, 1, pushes, 0, 3));
	AirStep::Mario outside = mario;
	outside.z += 200.0f;
	CHECK(!search.Start(outside, pyramid, 0, 1, pushes, 10, 3));

	// A leave at the edge's low end, where every squish is a pancake: no push has room.
	{
		auto corner = AirStep::Pyramid::Of(-0.2272643f, 0.832218707f, -0.307810366f, HomeX, HomeY, HomeZ);
		AirStep::Mario stopped;
		stopped.x = -2269.8335f; stopped.y = -2906.71582f; stopped.z = -528.869873f;
		stopped.vy = 0.0f;
		stopped.forwardVel = 2.34140348f;
		stopped.yaw = 0;
		stopped.action = ACT_FREEFALL;
		const std::vector<FallSearch::Stick> cornerSticks = FallSticks(stopped.yaw);
		const bool searched = search.Start(stopped, corner, 0, 1, pushes, 10, 3);
		if (searched)
			search.Search(cornerSticks.data(), int(cornerSticks.size()));
		CHECK(search.Catches().empty());
		CHECK(search.StatesPlayed() < 1500); // 738 when this was written
		std::snprintf(line, sizeof(line), "the leave at the low end: %s, %zu states played", searched ? "searched" : "refused before any stick", search.StatesPlayed());
		MESSAGE(line);
	}
}

namespace
{
	// A fall played in the air model by the search's rules with the landings on a NUT spot
	// kept: PlayFall, except that a fall's landing on a NUT spot is not its end. The next
	// frame's tilt carries Mario off the top, and the fall goes on from there with the speeds
	// it has. `landings` has a bit for each frame that landed him, the first frame's the
	// lowest, as FallSearch::Landings has them. `kept` says whether every
	// landing was from a frame the pyramid was his platform on, and left his falling speed
	// 4 lower, as any frame of a fall does.
	template <typename TStick>
	int PlayFallWithLandings(AirStep::Mario& mario, AirStep::Pyramid& pyramid, const BitfsScEndingMetrics::PushRange& pushes, int frames, TStick stickOf, uint32_t& landings, bool& kept)
	{
		std::array<Placement, BitfsScEndingMetrics::MaxPlacements> placements;
		int hovers = 0;
		landings = 0;
		kept = true;
		for (int frame = 1; frame <= frames; frame++)
		{
			const FallSearch::Stick stick = stickOf(frame);
			const float falling = mario.vy;
			const bool wasPlatform = mario.onPlatform;
			if (!AirStep::Frame(mario, pyramid, stick.yaw, stick.mag, false))
				return 0;
			if (mario.landed)
			{
				if (mario.action != ACT_FREEFALL_LAND || !mario.onPlatform || !pyramid.NutSpot(mario.x, mario.y, mario.z))
					return 0;
				landings |= uint32_t(1) << (frame - 1);
				kept = kept && wasPlatform && mario.vy == falling - 4.0f;
				hovers = 0;
				mario.landed = false;
				mario.action = ACT_FREEFALL;
				continue;
			}
			if (mario.action != ACT_FREEFALL)
				return 0;
			if (mario.onPlatform)
			{
				if (++hovers > 3)
					return 0;
				continue;
			}
			AirStep::Pyramid next = pyramid;
			float x = 0.0f, y = 0.0f, z = 0.0f;
			next.Tilt(x, y, z, false);
			if (!next.Squishes(mario.x, mario.y, mario.z))
				continue;
			return BitfsScEndingMetrics::CatchPlacements(next.ToFace(), 0, 1, mario.x, mario.y, mario.z, pushes, placements) > 0 ? frame : 0;
		}
		return 0;
	}
}

// The landings on a NUT spot in the searched fall, and the sticks aimed at them (ROADMAP
// 4.56), without the game. From two departures of an ending's run of 2026-12-16, each a
// slow leave off the +z edge after a dive recover. The first has no catch at all while the
// landings are left out. The second has a few.
// - A search that is not asked for the landings has none, and aims no stick.
// - Asked for them, every catch is still a fall the model plays to that very state, frame
//   by frame on the sticks the search names, the aimed ones among them. Each landing on the
//   way is on a NUT spot by the model's own test, comes from a frame the pyramid was his
//   platform on, and leaves his falling speed 4 lower: the fall goes on, it does not start
//   again.
// - Each aimed stick is one the controller has: its yaw and its magnitude are what the game
//   reads from the stick's raw x and y under the camera's yaw.
// - Both departures have catches with a landing, by aimed sticks, and the first has them
//   where it had no catch before.
TEST_CASE("sc-ending: the searched fall lands on NUT spots, by sticks aimed at them")
{
	const BitfsScEndingMetrics::PushRange pushes;
	const int16_t cameraYaw = -16384;
	struct Departure
	{
		float x, y, z, speed;
		int16_t yaw;
		float nx, ny, nz;
		int turn; // what the stage turns the fall's sticks by from this place
		bool noneBefore;        // no catch while the landings are left out
		size_t landingsAtLeast; // the catches with a landing by an aimed stick must not become fewer
	};
	// 1,210 catches from 2,270 states played, all with a landing, and 361 from 2,350, of
	// them 350 with a landing, when this was written.
	const Departure departures[] = {
		{ -2269.75049f, -2914.14966f, -522.000305f, 5.16956472f, -1859, -0.244964227f, 0.821943998f, -0.293210387f, 2312, true, 1100 },
		{ -2298.7749f, -2926.19141f, -534.820801f, 2.27049065f, 0, -0.264964223f, 0.791485071f, -0.313210368f, 1544, false, 320 },
	};
	FallSearch search;
	for (const Departure& departure : departures)
	{
		auto pyramid = AirStep::Pyramid::Of(departure.nx, departure.ny, departure.nz, HomeX, HomeY, HomeZ);
		AirStep::Mario mario;
		mario.x = departure.x; mario.y = departure.y; mario.z = departure.z;
		mario.vy = 0.0f;
		mario.forwardVel = departure.speed;
		mario.yaw = departure.yaw;
		mario.action = ACT_FREEFALL;
		const std::vector<FallSearch::Stick> sticks = FallSticks(int16_t(mario.yaw + departure.turn));

		// Not asked for the landings.
		size_t plain = 0, plainLandings = 0;
		if (search.Start(mario, pyramid, 0, 1, pushes, 10, 3))
		{
			search.Search(sticks.data(), int(sticks.size()));
			plain = search.Catches().size();
			for (const FallSearch::Catch& found : search.Catches())
				plainLandings += search.Landings(found) != 0 ? 1 : 0;
			CHECK(search.AimedSticks().empty());
		}
		CHECK(plainLandings == 0);
		CHECK((plain == 0) == departure.noneBefore);

		// Asked for them.
		REQUIRE(search.Start(mario, pyramid, 0, 1, pushes, 10, 3, 0, true, cameraYaw));
		search.Search(sticks.data(), int(sticks.size()));
		const std::vector<FallSearch::Catch> catches = search.Catches();
		const std::vector<FallSearch::Aimed> aimed = search.AimedSticks();
		const size_t statesPlayed = search.StatesPlayed();
		CHECK(!search.Overflowed());
		CHECK(statesPlayed < 4000);

		int unread = 0;
		for (const FallSearch::Aimed& stick : aimed)
		{
			const auto read = Inputs::GetIntendedYawMagFromInput(stick.x, stick.y, cameraYaw);
			unread += read.first == stick.stick.yaw && read.second == stick.stick.mag ? 0 : 1;
		}
		CHECK(unread == 0);

		size_t replayed = 0, withLanding = 0, byAimed = 0, chained = 0, lost = 0;
		for (const FallSearch::Catch& found : catches)
		{
			FallSearch::Path path = {};
			search.Sticks(found, path);
			bool aims = false;
			for (int frame = 0; frame < found.frames; frame++)
				aims = aims || path[size_t(frame)] >= sticks.size();
			AirStep::Mario fallen = mario;
			AirStep::Pyramid tilted = pyramid;
			uint32_t landings = 0;
			bool kept = true;
			const int frames = PlayFallWithLandings(fallen, tilted, pushes, found.frames,
				[&](int frame)
				{
					const size_t index = path[size_t(frame) - 1];
					return index < sticks.size() ? sticks[index] : aimed[index - sticks.size()].stick;
				}, landings, kept);
			replayed += frames == found.frames && fallen.x == found.x && fallen.y == found.y && fallen.z == found.z && fallen.forwardVel == found.speed
				&& landings == search.Landings(found) ? 1 : 0;
			lost += kept ? 0 : 1;
			withLanding += landings != 0 ? 1 : 0;
			byAimed += landings != 0 && aims ? 1 : 0;
			chained += (landings & (landings >> 1)) != 0 ? 1 : 0;
		}
		CHECK(replayed == catches.size());
		CHECK(lost == 0);
		CHECK(withLanding >= departure.landingsAtLeast);
		CHECK(byAimed >= departure.landingsAtLeast);
		char line[300];
		std::snprintf(line, sizeof(line), "%zu catches without the landings; with them %zu from %zu states played, %zu with a landing, %zu of those by an aimed stick, %zu with two landings in a row; %zu aimed sticks kept",
			plain, catches.size(), statesPlayed, withLanding, byAimed, chained, aimed.size());
		MESSAGE(line);
	}
}

// The dive in the air, searched with the fall (ROADMAP 4.27, 2026-12-05), without the game.
// B on a fall is a dive: 15 more speed along Mario's facing. The search plays every stick
// with B as well, on each frame where a catch can still come of a dive, so the dive's frame
// and the sticks around it are found together. The leaves are a run's own departures off
// the +z edge (the ending on the corner resource, 2026-12-06):
// - A dive recover's slow leave up the edge, the quickturn and a walk off at 2 of speed
//   facing 62 degrees from straight off. No fall without a dive has a catch. Dives have
//   thousands: the dive carries Mario up the rising edge to where the top is far enough
//   above him. Which dives the search finds depends on the turn its sticks are given,
//   through the fall's first frame: every one of these falls has two hover frames, and
//   at one turn all of them begin with the same one or two of the 33 sticks. On the
//   sticks with no turn the dives are on the fall's third frame, over 30 units of the
//   edge. Turned by 1024 they are on the third to the seventh frame, over 67 units.
// - The same leave down the edge, at 3 of speed facing 50 degrees from straight off. The
//   falls without a dive have catches, and so do dives on the fall's last two frames.
// - A run off up the edge at 16 of speed. No fall without a dive has a catch; dives on the
//   third and fourth frames do, at just under the speed a dive attacks the bully from.
// - Every catch the search reports is a fall the model plays to that very state with B on
//   the frame it names. Falls that change one stick or the dive's frame of such a fall are
//   played in the model alone, and each that ends in a catch has a dive's catch of the
//   search after as many frames within 2 units of it along the edge.
// - With no dive asked for, no catch has one. A fall that faces straight off the edge has
//   no frame a dive's catch can come of, and its search is the one made without the dive.
TEST_CASE("sc-ending: the fall's search finds the dives in the air that the air model catches")
{
	const BitfsScEndingMetrics::PushRange pushes;
	FallSearch search;

	// A leave: Mario in the air beside the edge, and the pyramid under him.
	struct Leave
	{
		AirStep::Mario mario;
		AirStep::Pyramid pyramid;
		std::vector<FallSearch::Stick> sticks;
	};
	auto leaveOf = [](float x, float y, float z, float speed, int16_t yaw, float nx, float ny, float nz, int turn = 0)
	{
		Leave leave{ AirStep::Mario(), AirStep::Pyramid::Of(nx, ny, nz, HomeX, HomeY, HomeZ), FallSticks(int16_t(yaw + turn)) };
		leave.mario.x = x; leave.mario.y = y; leave.mario.z = z;
		leave.mario.vy = 0.0f;
		leave.mario.forwardVel = speed;
		leave.mario.yaw = yaw;
		leave.mario.action = ACT_FREEFALL;
		return leave;
	};
	// A leave's catches with the dive searched from a frame on: how many of each kind, the
	// dive's frames, and where along the edge and how fast the dives' catches are.
	struct Found
	{
		std::vector<FallSearch::Catch> catches;
		size_t plain = 0, dives = 0, played = 0, replayed = 0;
		int firstDive = 99, lastDive = 0;
		float low = INFINITY, high = -INFINITY;
		float slowest = INFINITY, fastest = -INFINITY;
	};
	auto searchOf = [&](const Leave& leave, int diveFrom)
	{
		Found found;
		if (!search.Start(leave.mario, leave.pyramid, 0, 1, pushes, 10, 3, diveFrom))
			return found;
		search.Search(leave.sticks.data(), int(leave.sticks.size()));
		found.played = search.StatesPlayed();
		found.catches = search.Catches();
		for (const FallSearch::Catch& caught : found.catches)
		{
			// The model's fall on the catch's own sticks, B on its dive frame.
			FallSearch::Path path = {};
			search.Sticks(caught, path);
			AirStep::Mario fallen = leave.mario;
			AirStep::Pyramid tilted = leave.pyramid;
			const int frames = PlayFall(fallen, tilted, pushes, caught.frames, [&](int frame) { return leave.sticks[path[size_t(frame) - 1]]; }, caught.diveFrame);
			found.replayed += frames == caught.frames && fallen.x == caught.x && fallen.y == caught.y && fallen.z == caught.z && fallen.forwardVel == caught.speed ? 1 : 0;
			if (caught.diveFrame == 0)
			{
				found.plain++;
				continue;
			}
			found.dives++;
			found.firstDive = std::min(found.firstDive, caught.diveFrame);
			found.lastDive = std::max(found.lastDive, caught.diveFrame);
			found.low = std::min(found.low, caught.x);
			found.high = std::max(found.high, caught.x);
			found.slowest = std::min(found.slowest, caught.speed);
			found.fastest = std::max(found.fastest, caught.speed);
		}
		return found;
	};
	// Falls that change one thing of a dive catch's own fall, a stick or the dive's frame,
	// played in the model alone: how many end in a catch, and how many of those the search
	// has no dive's catch for.
	uint32_t seed = 20261205u;
	auto draw = [&](uint32_t bound)
	{
		seed = seed * 1664525u + 1013904223u;
		return (seed >> 8) % bound;
	};
	struct Changed
	{
		int caught = 0;
		int missed = 0;
	};
	auto changedFalls = [&](const Leave& leave, const Found& found)
	{
		std::vector<FallSearch::Catch> dives;
		for (const FallSearch::Catch& caught : found.catches)
		{
			if (caught.diveFrame != 0)
				dives.push_back(caught);
		}
		Changed changed;
		for (int fall = 0; fall < 20000 && !dives.empty(); fall++)
		{
			const FallSearch::Catch& caught = dives[draw(uint32_t(dives.size()))];
			FallSearch::Path path = {};
			search.Sticks(caught, path);
			int diveFrame = caught.diveFrame;
			if (draw(2) == 0)
				path[draw(uint32_t(caught.frames))] = uint8_t(draw(uint32_t(leave.sticks.size())));
			else
				diveFrame = 1 + int(draw(uint32_t(caught.frames)));
			AirStep::Mario fallen = leave.mario;
			AirStep::Pyramid tilted = leave.pyramid;
			const int frames = PlayFall(fallen, tilted, pushes, 10, [&](int frame) { return leave.sticks[frame <= caught.frames ? path[size_t(frame) - 1] : 0]; }, diveFrame);
			if (frames == 0)
				continue;
			changed.caught++;
			bool known = false;
			for (const FallSearch::Catch& other : dives)
				known = known || (other.frames == frames && std::fabs(other.x - fallen.x) <= 2.0f);
			changed.missed += known ? 0 : 1;
		}
		return changed;
	};
	char line[400];

	// The slow leave up the edge.
	{
		auto turned = [&](int turn) { return leaveOf(-2290.706787f, -2928.177246f, -526.971313f, 1.790877f, 11275, -0.264964f, 0.789530f, -0.293210f, turn); };
		const Leave leave = turned(0);
		const Found without = searchOf(leave, 0);
		CHECK(without.catches.empty());
		const Found with = searchOf(leave, 1);
		CHECK(with.plain == 0);
		CHECK(with.dives >= 1500); // 1,651 when this was written
		CHECK(with.replayed == with.catches.size());
		CHECK(with.firstDive == 3);
		CHECK(with.lastDive == 3);
		CHECK(with.high - with.low > 30.0f);
		CHECK(with.fastest < BitfsScEndingMetrics::DiveAttackSpeed);
		const Changed changed = changedFalls(leave, with);
		CHECK(changed.caught > 1000);
		CHECK(changed.missed == 0);
		std::snprintf(line, sizeof(line), "the slow leave up the edge: no catch without a dive; %zu with, the dive on frames %d to %d, x %.1f to %.1f, speeds %.1f to %.1f, %zu states played; %d changed falls caught, %d not among the search's",
			with.dives, with.firstDive, with.lastDive, double(with.low), double(with.high), double(with.slowest), double(with.fastest), with.played, changed.caught, changed.missed);
		MESSAGE(line);

		// The same leave on the sticks turned by 1024, a quarter of the way to the next stick.
		// A dive is still needed, and now the dive's frames run from the third to the seventh:
		// a late dive ends nearer the leave, so the dives' catches cover twice the stretch.
		const Leave other = turned(1024);
		CHECK(searchOf(other, 0).catches.empty());
		const Found late = searchOf(other, 1);
		CHECK(late.plain == 0);
		CHECK(late.dives >= 8000); // 10,310 when this was written
		CHECK(late.replayed == late.catches.size());
		CHECK(late.firstDive == 3);
		CHECK(late.lastDive == 7);
		CHECK(late.high - late.low > 60.0f);
		CHECK(late.fastest < BitfsScEndingMetrics::DiveAttackSpeed);
		std::snprintf(line, sizeof(line), "the same leave on the sticks turned by 1024: %zu dives on frames %d to %d, x %.1f to %.1f, %zu states played",
			late.dives, late.firstDive, late.lastDive, double(late.low), double(late.high), late.played);
		MESSAGE(line);
	}

	// The slow leave down the edge.
	{
		const Leave leave = leaveOf(-2266.517822f, -2908.600830f, -526.644958f, 2.598137f, -9062, -0.234964f, 0.830710f, -0.303210f);
		const Found without = searchOf(leave, 0);
		CHECK(without.plain >= 500); // 594 to 733 over 16 turns of the sticks
		CHECK(without.dives == 0);
		CHECK(without.replayed == without.catches.size());
		const Found with = searchOf(leave, 1);
		CHECK(with.plain >= 500);
		CHECK(with.dives >= 40); // 55 to 72
		CHECK(with.replayed == with.catches.size());
		CHECK(with.firstDive >= 6);
		CHECK(with.lastDive == 7);
		CHECK(with.fastest < BitfsScEndingMetrics::DiveAttackSpeed);
		// A dive asked for from the fall's fourth frame on finds dives too; from a frame after
		// the fall's last, none.
		CHECK(searchOf(leave, 4).dives >= 40);
		CHECK(searchOf(leave, 9).dives == 0);
		const Changed changed = changedFalls(leave, with);
		CHECK(changed.missed == 0);
		std::snprintf(line, sizeof(line), "the slow leave down the edge: %zu catches without a dive from %zu states played; with the dive %zu and %zu dives on frames %d to %d, x %.1f to %.1f, speeds %.1f to %.1f, %zu states played; %d changed falls caught, %d not among the search's",
			without.plain, without.played, with.plain, with.dives, with.firstDive, with.lastDive, double(with.low), double(with.high), double(with.slowest), double(with.fastest), with.played, changed.caught, changed.missed);
		MESSAGE(line);
	}

	// The run off up the edge: 16 of speed, facing 69 degrees from straight off.
	{
		const Leave leave = leaveOf(-2276.332764f, -2960.396240f, -508.687592f, 16.183840f, 12553, -0.374964f, 0.787023f, -0.263210f);
		CHECK(searchOf(leave, 0).catches.empty());
		const Found with = searchOf(leave, 1);
		CHECK(with.plain == 0);
		CHECK(with.dives >= 8); // 10 to 29 over 16 turns of the sticks
		CHECK(with.replayed == with.catches.size());
		CHECK(with.firstDive >= 3);
		CHECK(with.lastDive <= 4);
		CHECK(with.low > leave.mario.x + 80.0f); // over 80 units up the edge from the leave
		CHECK(with.fastest < BitfsScEndingMetrics::DiveAttackSpeed);
		const Changed changed = changedFalls(leave, with);
		CHECK(changed.missed == 0);
		std::snprintf(line, sizeof(line), "the run off up the edge: no catch without a dive; %zu with, the dive on frames %d to %d, x %.1f to %.1f, speeds %.1f to %.1f, %zu states played; %d changed falls caught, %d not among the search's",
			with.dives, with.firstDive, with.lastDive, double(with.low), double(with.high), double(with.slowest), double(with.fastest), with.played, changed.caught, changed.missed);
		MESSAGE(line);
	}

	// A slow leave that faces straight off the edge: a dive there carries Mario out of the
	// sweep's reach, so no frame is a dive's, and the search is the one of a fall alone.
	{
		const Leave leave = leaveOf(-2289.770996f, -2921.241211f, -528.434937f, 3.404780f, 0, -0.254964f, 0.806291f, -0.303210f);
		const Found without = searchOf(leave, 0);
		const Found with = searchOf(leave, 1);
		CHECK(without.plain >= 1200); // 1,406 when this was written
		CHECK(with.dives == 0);
		CHECK(with.plain == without.plain);
		CHECK(with.played == without.played);
		std::snprintf(line, sizeof(line), "the leave straight off the edge: %zu catches from %zu states played, with the dive asked for and without", with.plain, with.played);
		MESSAGE(line);
	}
}

// The fall's search keeps nothing from one fall to the next (ROADMAP 4.27, 2026-12-06),
// without the game. The stage's moves must give the same inputs from the same state whatever
// ran before them (AGENTS.md, hard rule 3), and a frame's falls are searched by whoever asks
// for them: the metric script on a departure the fall is the next move from, the stage's
// fall move on any other frame. So a search's answer has to depend on what the search is
// given and on nothing else. One search object is asked for fall after fall here, as the
// cases of this file use one, and each answer is that of a search that never ran before:
// - The same fall again: the same states played, the same catches in the same order, each
//   with the same sticks.
// - The same fall on other sticks, with fewer frames, with no dive, from another place.
// - A fall refused before any stick is played is refused again, and the fall asked for after
//   it has its own answer.
TEST_CASE("sc-ending: a fall's search answers the same whatever it searched before")
{
	const BitfsScEndingMetrics::PushRange pushes;
	auto pyramid = AirStep::Pyramid::Of(-0.257264316f, 0.801365376f, -0.297810376f, HomeX, HomeY, HomeZ);
	AirStep::Mario mario;
	mario.x = -2273.86084f; mario.y = -2919.07349f; mario.z = -526.627319f;
	mario.vy = 0.0f;
	mario.forwardVel = 7.42166948f;
	mario.yaw = -5021;
	mario.action = ACT_FREEFALL;
	const std::vector<FallSearch::Stick> sticks = FallSticks(mario.yaw);
	const std::vector<FallSearch::Stick> turned = FallSticks(int16_t(mario.yaw + 1000));

	// A search's answer: whether it began, its catches, and the sticks of each.
	struct Answer
	{
		bool began = false;
		size_t played = 0;
		std::vector<FallSearch::Catch> catches;
		std::vector<FallSearch::Path> paths;
	};
	auto ask = [&](FallSearch& search, const AirStep::Mario& from, const std::vector<FallSearch::Stick>& with, int frames, int diveFrom)
	{
		Answer answer;
		answer.began = search.Start(from, pyramid, 0, 1, pushes, frames, 3, diveFrom);
		if (!answer.began)
			return answer;
		search.Search(with.data(), int(with.size()));
		answer.played = search.StatesPlayed();
		answer.catches = search.Catches();
		for (const FallSearch::Catch& found : answer.catches)
		{
			FallSearch::Path path = {};
			search.Sticks(found, path);
			answer.paths.push_back(path);
		}
		return answer;
	};
	auto same = [](const Answer& a, const Answer& b)
	{
		if (a.began != b.began || a.catches.size() != b.catches.size())
			return false;
		for (size_t i = 0; i < a.catches.size(); i++)
		{
			const FallSearch::Catch& x = a.catches[i];
			const FallSearch::Catch& y = b.catches[i];
			if (x.frames != y.frames || x.parent != y.parent || x.stick != y.stick || x.x != y.x || x.y != y.y || x.z != y.z
				|| x.speed != y.speed || x.stopped != y.stopped || x.diveFrame != y.diveFrame || a.paths[i] != b.paths[i])
				return false;
		}
		return true;
	};
	// A search that never ran before.
	auto anew = [&](const AirStep::Mario& from, const std::vector<FallSearch::Stick>& with, int frames, int diveFrom)
	{
		FallSearch search;
		return ask(search, from, with, frames, diveFrom);
	};

	FallSearch search;
	const Answer first = ask(search, mario, sticks, 10, 1);
	REQUIRE(first.began);
	REQUIRE(first.catches.size() >= 2500);
	CHECK(first.played > 10000);
	const Answer fresh = anew(mario, sticks, 10, 1);
	CHECK(fresh.played == first.played);
	CHECK(same(first, fresh));

	// The same fall again, three times: searched each time, with the first answer.
	for (int again = 0; again < 3; again++)
	{
		const Answer repeated = ask(search, mario, sticks, 10, 1);
		CHECK(repeated.played == first.played);
		CHECK(same(repeated, first));
	}

	// Other sticks: another answer, that of a search that never ran before.
	const Answer other = ask(search, mario, turned, 10, 1);
	CHECK(other.played > 10000);
	CHECK(same(other, anew(mario, turned, 10, 1)));
	CHECK(!same(other, first));

	// Back on the first sticks, with fewer frames, with no dive, from another place.
	const Answer back = ask(search, mario, sticks, 10, 1);
	CHECK(back.played == first.played);
	CHECK(same(back, first));
	const Answer shorter = ask(search, mario, sticks, 6, 1);
	CHECK(shorter.played > 0);
	CHECK(same(shorter, anew(mario, sticks, 6, 1)));
	CHECK(shorter.catches.size() < first.catches.size());
	const Answer noDive = ask(search, mario, sticks, 10, 0);
	CHECK(noDive.played > 0);
	CHECK(same(noDive, anew(mario, sticks, 10, 0)));
	AirStep::Mario moved = mario;
	moved.x = std::nextafter(mario.x, 0.0f); // the next number: a fall is the same only bit for bit
	const Answer beside = ask(search, moved, sticks, 10, 0);
	CHECK(beside.played > 0);
	CHECK(same(beside, anew(moved, sticks, 10, 0)));
	CHECK(same(ask(search, mario, sticks, 10, 1), first));

	// A fall refused before any stick is refused again, and the fall asked for after it has
	// its own answer.
	AirStep::Mario outside = mario;
	outside.z += 200.0f;
	CHECK(!ask(search, outside, sticks, 10, 1).began);
	CHECK(!ask(search, outside, sticks, 10, 1).began);
	const Answer after = ask(search, mario, sticks, 10, 1);
	CHECK(after.played == first.played);
	CHECK(same(after, first));

	char line[200];
	std::snprintf(line, sizeof(line), "%zu catches from %zu states played, the same each of six times; %zu catches on the other sticks",
		first.catches.size(), first.played, other.catches.size());
	MESSAGE(line);
}

// A frame's falls as the stage and the metric script ask for them (SearchFall), without the
// game. The metric script searches a departure's falls once, and every pellet that begins
// there draws from what it found; on any other frame the stage's fall move searches for
// itself. Both ask the same function, and it has to give the same falls from the same
// frame however often it is asked: the same catches, in the draw's order, with the same
// sticks. Mario and the pyramid are made by hand: the slow leave down the edge of the case
// above, whose falls end with a dive and without. The bully is the small bully the probe
// places.
TEST_CASE("sc-ending: a frame's falls are the same however often they are asked for")
{
	using Fall = BitfsScEndingMetrics::Fall;
	BitfsScEndingArgs args;
	args.squishEdgeX = 0;
	args.squishEdgeZ = 1;
	args.probeWindow = 10;
	BitfsScEndingMetrics::CustomScriptStatus state;
	state.frame = 4000;
	state.departureFrame = 4000;

	Object pyramid = {};
	pyramid.oPosX = HomeX;
	pyramid.oPosY = HomeY;
	pyramid.oPosZ = HomeZ;
	pyramid.oTiltingPyramidNormalX = -0.234964f;
	pyramid.oTiltingPyramidNormalY = 0.830710f;
	pyramid.oTiltingPyramidNormalZ = -0.303210f;
	Object marioObject = {};
	MarioState marioState = {};
	marioState.marioObj = &marioObject;
	marioState.pos[0] = -2266.517822f;
	marioState.pos[1] = -2908.600830f;
	marioState.pos[2] = -526.644958f;
	marioState.forwardVel = 2.598137f;
	marioState.faceAngle[1] = -9062;
	marioState.action = ACT_FREEFALL;
	marioState.floorHeight = Lava;
	const BitfsScEndingMetrics::PushRange pushes;

	auto same = [](const std::shared_ptr<const Fall>& a, const std::shared_ptr<const Fall>& b)
	{
		if ((a == nullptr) != (b == nullptr))
			return false;
		if (a == nullptr)
			return true;
		if (a->inputs != b->inputs || a->catches.size() != b->catches.size())
			return false;
		for (size_t i = 0; i < a->catches.size(); i++)
		{
			const Fall::Catch& x = a->catches[i];
			const Fall::Catch& y = b->catches[i];
			if (x.frames != y.frames || x.diveFrame != y.diveFrame || x.place != y.place || x.speed != y.speed || a->paths[x.path] != b->paths[y.path])
				return false;
		}
		return true;
	};

	const auto first = BitfsScEndingMetrics::SearchFall(args, state, &marioState, &pyramid, pushes, 0, false);
	REQUIRE(first != nullptr);
	REQUIRE(first->catches.size() >= 500);

	// The draw's order: by the frame of the dive, the falls with no dive first, then by the
	// place along the edge, then by the speed.
	bool ordered = true;
	size_t dives = 0;
	for (size_t i = 0; i < first->catches.size(); i++)
	{
		const Fall::Catch& found = first->catches[i];
		dives += found.diveFrame > 0 ? 1 : 0;
		if (i == 0)
			continue;
		const Fall::Catch& before = first->catches[i - 1];
		if (before.diveFrame != found.diveFrame)
			ordered = ordered && before.diveFrame < found.diveFrame;
		else if (before.place != found.place)
			ordered = ordered && before.place < found.place;
		else
			ordered = ordered && before.speed <= found.speed;
	}
	CHECK(ordered);
	CHECK(dives > 0);
	CHECK(dives < first->catches.size());

	// Asked again, and again after another frame's falls were asked for: the same falls.
	CHECK(same(first, BitfsScEndingMetrics::SearchFall(args, state, &marioState, &pyramid, pushes, 0, false)));
	MarioState elsewhere = marioState;
	elsewhere.pos[0] += 20.0f;
	const auto other = BitfsScEndingMetrics::SearchFall(args, state, &elsewhere, &pyramid, pushes, 0, false);
	CHECK(!same(first, other));
	CHECK(same(first, BitfsScEndingMetrics::SearchFall(args, state, &marioState, &pyramid, pushes, 0, false)));

	// B is a press only when it was up on the frame before. So with B down on the frame
	// before, no fall dives on its first frame. That takes a frame whose falls do dive on
	// their first frame: one of the falls above, played in the air model up to the frame
	// before its dive.
	auto divesOnFirst = [](const std::shared_ptr<const Fall>& fall)
	{
		size_t count = 0;
		for (size_t i = 0; fall != nullptr && i < fall->catches.size(); i++)
			count += fall->catches[i].diveFrame == 1 ? 1 : 0;
		return count;
	};
	size_t onFirst = 0;
	size_t onFirstHeld = 0;
	size_t heldCatches = 0;
	int framesOn = 0;
	for (size_t i = 0; i < first->catches.size() && onFirst == 0; i++)
	{
		const Fall::Catch& found = first->catches[i];
		if (found.diveFrame < 2)
			continue;
		AirStep::Mario mario = AirStep::Mario::Of(&marioState, &pyramid);
		AirStep::Pyramid tilted = AirStep::Pyramid::Of(&pyramid);
		bool played = true;
		for (int frame = 1; frame < found.diveFrame && played; frame++)
		{
			const auto input = first->inputs[first->paths[found.path][size_t(frame) - 1]];
			const auto intended = Inputs::GetIntendedYawMagFromInput(input.first, input.second, 0);
			played = AirStep::Frame(mario, tilted, intended.first, intended.second, false) && !mario.landed && mario.action == ACT_FREEFALL;
		}
		if (!played)
			continue;

		// That frame as the game's structs have it. A slow leave's falls hover, so the frame
		// may be one with the pyramid Mario's platform again.
		Object later = pyramid;
		later.oTiltingPyramidNormalX = tilted.nx;
		later.oTiltingPyramidNormalY = tilted.ny;
		later.oTiltingPyramidNormalZ = tilted.nz;
		later.oTiltingPyramidMarioOnPlatform = tilted.marioOnPlatform ? 1 : 0;
		Surface top = {};
		top.object = &later;
		Object fallenObject = {};
		fallenObject.platform = mario.onPlatform ? &later : nullptr;
		MarioState fallen = marioState;
		fallen.marioObj = &fallenObject;
		fallen.pos[0] = mario.x;
		fallen.pos[1] = mario.y;
		fallen.pos[2] = mario.z;
		fallen.vel[0] = mario.vx;
		fallen.vel[1] = mario.vy;
		fallen.vel[2] = mario.vz;
		fallen.forwardVel = mario.forwardVel;
		fallen.floorHeight = mario.floorHeight;
		fallen.floor = mario.floorIsTop ? &top : nullptr;
		BitfsScEndingMetrics::CustomScriptStatus then = state;
		then.frame = state.departureFrame + found.diveFrame - 1;

		onFirst = divesOnFirst(BitfsScEndingMetrics::SearchFall(args, then, &fallen, &later, pushes, 0, false));
		if (onFirst == 0)
			continue;
		const auto held = BitfsScEndingMetrics::SearchFall(args, then, &fallen, &later, pushes, 0, true);
		onFirstHeld = divesOnFirst(held);
		heldCatches = held != nullptr ? held->catches.size() : 0;
		framesOn = found.diveFrame - 1;
	}
	CHECK(onFirst > 0);
	CHECK(onFirstHeld == 0);

	// With the dive's weight at 0 no fall dives, and a frame past the probe's window has no
	// fall at all.
	BitfsScEndingArgs noDive = args;
	noDive.weightAirDive = 0;
	const auto plain = BitfsScEndingMetrics::SearchFall(noDive, state, &marioState, &pyramid, pushes, 0, false);
	REQUIRE(plain != nullptr);
	size_t plainDives = 0;
	for (const Fall::Catch& found : plain->catches)
		plainDives += found.diveFrame != 0 ? 1 : 0;
	CHECK(plainDives == 0);
	CHECK(plain->catches.size() == first->catches.size() - dives);
	BitfsScEndingMetrics::CustomScriptStatus late = state;
	late.frame = state.departureFrame + args.probeWindow;
	CHECK(BitfsScEndingMetrics::SearchFall(args, late, &marioState, &pyramid, pushes, 0, false) == nullptr);

	char line[320];
	std::snprintf(line, sizeof(line), "%zu falls end in a catch, %zu of them with a dive, %zu with the dive's weight at 0; %d frames on, dives on the first frame: %zu, and with B down on the frame before: %zu of %zu falls",
		first->catches.size(), dives, plain->catches.size(), framesOn, onFirst, onFirstHeld, heldCatches);
	MESSAGE(line);
}

// The run off along the squish edge (ROADMAP 4.34), without the game. A run that has braked
// for one frame and then turned up the edge leaves at about 21 of speed facing 55 degrees
// and more up the edge. Its fall moves 90 units and more up the rising edge, so the top is
// far enough above Mario after five air frames, where a slow leave needs six: the squish
// comes a frame sooner, with a frame of tilt to spare, or it still comes when the leave is
// two frames late. The states are from the ending on the corner resource, 2026-12-01: the
// tilt and the fast leave are a squish cancel's own departure, played in the game.
TEST_CASE("sc-ending: a run off along the edge is caught after five air frames, a slow leave after six")
{
	const BitfsScEndingMetrics::PushRange pushes;
	FallSearch search;

	// A leave's catches: how many, the shortest and the longest fall among them, the most
	// frames of tilt one had to spare, and how far up the edge they reach.
	struct Falls
	{
		int count = 0;
		int shortest = 99;
		int longest = 0;
		int mostSpare = 0;
		int shortestSpare = -1; // the tilt to spare of the shortest falls, -2 when they differ
		float highest = -INFINITY;  // the catch furthest up the edge, by its x
		float innermost = INFINITY; // and the one furthest in under the top, by its z
	};
	auto fallsOf = [&](const AirStep::Pyramid& pyramid, const AirStep::Mario& mario)
	{
		Falls falls;
		const std::vector<FallSearch::Stick> sticks = FallSticks(mario.yaw);
		if (!search.Start(mario, pyramid, 0, 1, pushes, 10, 3))
			return falls;
		search.Search(sticks.data(), int(sticks.size()));
		const std::vector<FallSearch::Catch> catches = search.Catches();
		for (const FallSearch::Catch& found : catches)
			falls.shortest = std::min(falls.shortest, found.frames);
		for (const FallSearch::Catch& found : catches)
		{
			FallSearch::Path path = {};
			search.Sticks(found, path);
			AirStep::Mario fallen = mario;
			AirStep::Pyramid tilted = pyramid;
			REQUIRE(PlayFall(fallen, tilted, pushes, found.frames, [&](int frame) { return sticks[path[size_t(frame) - 1]]; }) == found.frames);
			const int spare = BitfsScEndingMetrics::SteepFramesAfter(BitfsScEndingMetrics::NextFace(tilted.ToFace()), 0, 1);
			falls.count++;
			falls.longest = std::max(falls.longest, found.frames);
			falls.mostSpare = std::max(falls.mostSpare, spare);
			falls.highest = std::max(falls.highest, found.x);
			if (found.frames == falls.shortest)
			{
				falls.shortestSpare = falls.shortestSpare == -1 || falls.shortestSpare == spare ? spare : -2;
				falls.innermost = std::min(falls.innermost, found.z);
			}
		}
		return falls;
	};
	// A Mario in the air a unit and a half outside the squish edge, at the top's height there.
	auto leaveAt = [&](const AirStep::Pyramid& pyramid, float x, float speed, int16_t yaw)
	{
		const Face face = pyramid.ToFace();
		const float edgeZ = HomeZ + face.EdgeOut(0, 1, x, HomeZ);
		AirStep::Mario mario;
		mario.x = x;
		mario.y = face.TopHeight(x, edgeZ);
		mario.z = edgeZ + 1.5f;
		mario.vy = 0.0f;
		mario.forwardVel = speed;
		mario.yaw = yaw;
		mario.action = ACT_FREEFALL;
		return mario;
	};

	// The tilt of the squish cancel's departure. The side under the squish edge is steep for
	// seven more frames.
	const float nx = -0.357264221f;
	const float nz = -0.287810385f;
	const auto tilt = AirStep::Pyramid::Of(nx, 0.778699577f, nz, HomeX, HomeY, HomeZ);
	CHECK(BitfsScEndingMetrics::SteepFramesAfter(tilt.ToFace(), 0, 1) == 7);

	// The fast leave, as the game had it: 21 of speed, facing 56.5 degrees up the edge. Falls
	// of five frames, each with a frame of tilt to spare, and falls of six with none.
	AirStep::Mario fast;
	fast.x = -2290.71167f; fast.y = -2957.54712f; fast.z = -520.171387f;
	fast.vy = 0.0f;
	fast.forwardVel = 20.993927f;
	fast.yaw = 10286;
	fast.action = ACT_FREEFALL;
	const Falls fastFalls = fallsOf(tilt, fast);
	CHECK(fastFalls.count >= 120); // 143 when this was written, 37 of them five frames
	CHECK(fastFalls.shortest == 5);
	CHECK(fastFalls.shortestSpare == 1);
	CHECK(fastFalls.longest == 6);
	CHECK(fastFalls.mostSpare == 1);
	CHECK(fastFalls.highest > fast.x + 95.0f); // over 95 units up the edge from the leave
	CHECK(fastFalls.innermost < -496.0f);      // and further in than a six-frame fall's catch: the edge has swept a frame less

	// A slow leave on the same frame from the same stretch of the edge: 12 of speed, facing
	// 34 degrees up the edge. Six frames, nothing to spare.
	const Falls slowFalls = fallsOf(tilt, leaveAt(tilt, -2290.0f, 12.0f, 6144));
	CHECK(slowFalls.count >= 900); // 1,154 when this was written
	CHECK(slowFalls.shortest == 6);
	CHECK(slowFalls.longest == 6);
	CHECK(slowFalls.mostSpare == 0);

	// Two frames later the slow leave has no catch left, and a fast leave facing 67.5 degrees
	// up the edge still has its five-frame falls, further up the edge than the first.
	const auto later = AirStep::Pyramid::Of(nx - 0.01f - 0.01f, 0.786f, nz + 0.01f + 0.01f, HomeX, HomeY, HomeZ);
	CHECK(fallsOf(later, leaveAt(later, -2290.0f, 12.0f, 6144)).count == 0);
	const Falls lateFalls = fallsOf(later, leaveAt(later, -2290.0f, 21.0f, 12288));
	CHECK(lateFalls.count >= 1000); // 1,358 when this was written
	CHECK(lateFalls.shortest == 5);
	CHECK(lateFalls.longest == 5);
	CHECK(lateFalls.mostSpare == 0);
	CHECK(lateFalls.highest > fastFalls.highest + 10.0f);

	char line[300];
	std::snprintf(line, sizeof(line), "the fast leave: %d catches, falls of %d to %d frames, up to x %.1f; the slow leave: %d, of %d; two frames later the fast leave: %d, of %d, up to x %.1f",
		fastFalls.count, fastFalls.shortest, fastFalls.longest, double(fastFalls.highest), slowFalls.count, slowFalls.shortest, lateFalls.count, lateFalls.shortest, double(lateFalls.highest));
	MESSAGE(line);
}

// The two kinds of fall a run off has (ROADMAP 4.34), without the game. From the fast leave
// of the case above, 21 of speed facing 56.5 degrees up the edge:
// - Falls that keep their speed to the squish. The sweeping edge comes over Mario while he
//   is still moving.
// - Falls that end in a ceiling stop. The air slows him to 16 or under. Then, on his last
//   frame of movement, a quarter step would take him in under the squish edge, where the
//   side face is a ceiling over him. The game does not take that step, and sets his speed
//   to 0. He is right at the edge, further in than a Mario the sweep comes over, and is
//   squished a frame later.
// Over 16 the same frame is a bonk. The model does not play that action, and in the game a
// bonking Mario is invulnerable, so no bully knocks him back and the squish is not cancelled.
TEST_CASE("sc-ending: a run off's fall ends in a ceiling stop once the air has slowed it to 16")
{
	const BitfsScEndingMetrics::PushRange pushes;
	FallSearch search;
	const auto tilt = AirStep::Pyramid::Of(-0.357264221f, 0.778699577f, -0.287810385f, HomeX, HomeY, HomeZ);
	AirStep::Mario fast;
	fast.x = -2290.71167f; fast.y = -2957.54712f; fast.z = -520.171387f;
	fast.vy = 0.0f;
	fast.forwardVel = 20.993927f;
	fast.yaw = 10286;
	fast.action = ACT_FREEFALL;

	const std::vector<FallSearch::Stick> sticks = FallSticks(fast.yaw);
	REQUIRE(search.Start(fast, tilt, 0, 1, pushes, 10, 3));
	search.Search(sticks.data(), int(sticks.size()));
	const std::vector<FallSearch::Catch> catches = search.Catches();

	int stopped = 0;         // catches that end in a ceiling stop
	int moving = 0;          // and those that keep their speed
	int stoppedLate = 0;     // stops that came after a part of the frame's movement: a late quarter step
	int stoppedOnLast = 0;   // stops on the fall's last frame
	int stoppedSooner = 0;   // stopped catches with a frame of tilt to spare
	float fastestIntoStop = 0.0f;       // the most speed a fall had on the frame before its stop
	float stoppedInnermost = INFINITY;  // the stopped catch furthest in under the top, by its z
	float movingLastInnermost = INFINITY; // and the same of the moving catches with no tilt to spare
	float stoppedLowest = INFINITY;     // the stopped catch furthest down the edge, by its x
	float movingLowest = INFINITY;
	for (const FallSearch::Catch& found : catches)
	{
		// The fall again, a frame at a time, for the frame a side face stopped it on.
		FallSearch::Path path = {};
		search.Sticks(found, path);
		AirStep::Mario fallen = fast;
		AirStep::Pyramid tilted = tilt;
		int stopFrame = 0;
		bool movedOnStop = false;
		float speedIntoStop = 0.0f;
		for (int frame = 1; frame <= found.frames; frame++)
		{
			const float x = fallen.x;
			const float z = fallen.z;
			const float speed = fallen.forwardVel;
			const FallSearch::Stick stick = sticks[path[size_t(frame) - 1]];
			REQUIRE(AirStep::Frame(fallen, tilted, stick.yaw, stick.mag, false));
			REQUIRE(fallen.action == ACT_FREEFALL);
			if (fallen.hitWall && stopFrame == 0)
			{
				stopFrame = frame;
				movedOnStop = fallen.x != x || fallen.z != z;
				speedIntoStop = speed;
				CHECK(fallen.forwardVel == 0.0f);
			}
		}
		const int spare = BitfsScEndingMetrics::SteepFramesAfter(BitfsScEndingMetrics::NextFace(tilted.ToFace()), 0, 1);
		if (!found.stopped)
		{
			// Never stopped, or stopped and moving again by a stick since.
			CHECK((stopFrame == 0 || found.speed != 0.0f));
			moving++;
			movingLowest = std::min(movingLowest, found.x);
			if (spare == 0)
				movingLastInnermost = std::min(movingLastInnermost, found.z);
			continue;
		}
		CHECK(stopFrame > 0);
		CHECK(found.speed == 0.0f);
		stopped++;
		stoppedLate += movedOnStop ? 1 : 0;
		stoppedOnLast += stopFrame == found.frames ? 1 : 0;
		stoppedSooner += spare >= 1 ? 1 : 0;
		fastestIntoStop = std::max(fastestIntoStop, speedIntoStop);
		stoppedInnermost = std::min(stoppedInnermost, found.z);
		stoppedLowest = std::min(stoppedLowest, found.x);
	}
	CHECK(stopped >= 30); // 47 when this was written
	CHECK(moving >= 70);  // 96
	// Every stop came on the fall's last frame. Some came on a later quarter step, after a
	// part of that frame's movement (8 of the 47); the rest on its first, from beside the
	// edge. From this leave none came a frame sooner than the tilt's last frame: slowing
	// down to 16 costs the fall the reach up the edge that a squish a frame sooner needs.
	// The stage's runs found one such stop among 2,332 off a run (ROADMAP 4.34).
	CHECK(stoppedOnLast == stopped);
	CHECK(stoppedLate >= 4);
	CHECK(stoppedSooner == 0);
	// He left at 21 and was at 16 or under on the stop's frame, so under 16 and what a frame
	// of air can take, 1.85, on the frame before it.
	CHECK(fastestIntoStop <= 17.85f);
	CHECK(fastestIntoStop < fast.forwardVel);
	// The stopped catches lie further in than the moving ones of the same frame, and reach
	// further down the edge than any moving catch.
	CHECK(stoppedInnermost < movingLastInnermost - 2.0f);
	CHECK(stoppedLowest < movingLowest - 5.0f);

	// The stop needs 16 of speed or under. A Mario beside the squish edge, facing straight
	// in, more than the floor's reach below the top (higher, the step in lands him on it):
	// at 15 a frame's first quarter step is stopped and he has no speed left; at 17 it is a
	// bonk.
	{
		const auto pyramid = AirStep::Pyramid::Of(-0.207264289f, 0.849281609f, -0.247810408f, HomeX, HomeY, HomeZ);
		AirStep::Mario beside;
		beside.x = -2303.06494f; beside.y = -3030.0f; beside.z = -497.133179f;
		beside.vy = -24.0f;
		beside.yaw = int16_t(-32768);
		beside.action = ACT_FREEFALL;

		AirStep::Mario slow = beside;
		slow.forwardVel = 15.0f;
		AirStep::Pyramid slowPyramid = pyramid;
		slowPyramid.marioOnPlatform = false;
		REQUIRE(AirStep::Frame(slow, slowPyramid, slow.yaw, 0.0f, false));
		CHECK(slow.hitWall);
		CHECK(slow.action == ACT_FREEFALL);
		CHECK(slow.forwardVel == 0.0f);
		CHECK(slow.x == beside.x);

		AirStep::Mario quick = beside;
		quick.forwardVel = 17.0f;
		AirStep::Pyramid quickPyramid = pyramid;
		quickPyramid.marioOnPlatform = false;
		REQUIRE(AirStep::Frame(quick, quickPyramid, quick.yaw, 0.0f, false));
		CHECK(quick.hitWall);
		CHECK(quick.action == ACT_SOFT_BONK);
		// The soft bonk leaves him 8 of speed backward (common_air_action_step).
		CHECK(quick.forwardVel == -8.0f);

		// A dive is a bonk at any speed, into the backward knockback, and the bonk turns its
		// speed round (act_dive, mario_bonk_reflection): at 15 the frame's own 14.65,
		// backward. Until 2026-12-06 the model kept the speed's sign. The game's frames are
		// in the dive's case of `bitfs-turn --test`.
		AirStep::Mario dive = beside;
		dive.action = ACT_DIVE;
		dive.forwardVel = 15.0f;
		AirStep::Pyramid divePyramid = pyramid;
		divePyramid.marioOnPlatform = false;
		REQUIRE(AirStep::Frame(dive, divePyramid, dive.yaw, 0.0f, false));
		CHECK(dive.hitWall);
		CHECK(dive.action == ACT_BACKWARD_AIR_KB);
		CHECK(dive.forwardVel == -(15.0f - 0.35f));
		CHECK(dive.x == beside.x);
	}

	char line[300];
	std::snprintf(line, sizeof(line), "the fast leave: %d catches moving, %d stopped (%d after a part of the frame's movement), the stopped ones in to z %.1f and down to x %.1f, the moving ones of the last frame in to z %.1f; the most speed into a stop %.2f",
		moving, stopped, stoppedLate, double(stoppedInnermost), double(stoppedLowest), double(movingLastInnermost), double(fastestIntoStop));
	MESSAGE(line);
}
