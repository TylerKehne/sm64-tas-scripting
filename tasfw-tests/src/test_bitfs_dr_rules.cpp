#include <doctest/doctest.h>

#include <cmath>

#include <Scattershot_BitfsDr.hpp>
#include <ScriptMath.hpp>
#include <sm64/Trig.hpp>

// The oscillation stage's root rule (ROADMAP 4.6): a solution of a pass with a pass after it
// is a root the next pass can continue from only if a turnaround begun from its frame would
// end above the lava. The states are the maintainer's run of 2026-10-06, replayed through the
// game, each at its hand-over frame: the pyramid's normal, Mario's offset from the pyramid's
// home, his facing and speed. The first three are the roots its third pass started from,
// which all ended on the lava at the swing's -x end (the game had them 2 to 3 units above it
// on arrival, under it a frame later); the next three are slower hand-over candidates from
// the same pass's rows, which stood 40 to 63 above the lava.
TEST_CASE("dr-oscillations: the turnaround clearance refuses the roots whose end sinks")
{
	const float px = -1945.0f, py = -3225.0f, pz = -715.0f;
	struct Handover
	{
		float nx, ny, nz, dx, dz;
		int16_t yaw;
		float speed;
	};
	const Handover sunk[] = {
		{ -0.389f, 0.839f, 0.323f, -282.0f, 166.0f, -25530, 26.3f },
		{ -0.419f, 0.839f, 0.293f, -294.0f, 150.0f, -24576, 25.1f },
		{ -0.399f, 0.845f, 0.293f, -278.0f, 155.0f, -26188, 24.9f },
	};
	for (const Handover& h : sunk)
		CHECK(BitfsDrMetrics::TurnaroundClearance(h.nx, h.ny, h.nz, px + h.dx, pz + h.dz, h.yaw, h.speed, px, py, pz) < 10.0f);

	const Handover clear[] = {
		{ -0.329f, 0.84f, 0.303f, -222.0f, 148.0f, -24576, 22.9f },
		{ -0.289f, 0.84f, 0.343f, -189.0f, 171.0f, -24576, 22.8f },
		{ -0.329f, 0.84f, 0.343f, -225.0f, 181.0f, -24576, 21.5f },
	};
	for (const Handover& h : clear)
		CHECK(BitfsDrMetrics::TurnaroundClearance(h.nx, h.ny, h.nz, px + h.dx, pz + h.dz, h.yaw, h.speed, px, py, pz) > 25.0f);

	// At rest the clearance is the floor under Mario: the first root's frame had him 10.3 above
	// the lava (the inputs here are rounded, so within a few units).
	CHECK(BitfsDrMetrics::TurnaroundClearance(-0.389f, 0.839f, 0.323f, px - 282.0f, pz + 166.0f, -25530, 0.0f, px, py, pz) == doctest::Approx(10.3f).epsilon(0.3));
}

// The face's height at a normal's equilibrium point, which the sweep's lava check measures a
// crossing by (README.md, "Sweeps"). There Mario stands 500 times the normal's x and z over
// its y from the pyramid's position, and the face's plane gives 346 + 307 / ny - 500 / ny^2
// above the lava: the position is 154 under the lava, the top 307 above the position.
TEST_CASE("dr-oscillations: the face's height at a normal's equilibrium point")
{
	const float py = -3225.0f;
	const auto closedForm = [](double nx, double nz)
	{
		const double ny = std::sqrt(1 - nx * nx - nz * nz);
		return 346 + 307 / ny - 500 / (ny * ny);
	};

	// Flat, the top is 153 above the lava, wherever Mario stands.
	CHECK(BitfsDrMetrics::EquilibriumClearance(0.0f, 0.0f, py) == doctest::Approx(153.0f).epsilon(1e-5));

	// The cells of the final oscillation at three window targets of the sweep of 2026-12-08,
	// the tilts 0.638, 0.658 and 0.678 at the axis difference 0.408: the first is 8.3 above
	// the lava and handed over 37 crossings, the other two are 1.3 and 11.6 under it and
	// handed over none.
	const float cells[][2] = {
		{ -0.114964161f, -0.523210417f },
		{ -0.124964161f, -0.533210417f },
		{ -0.134964161f, -0.543210417f },
	};
	for (const auto& cell : cells)
		CHECK(BitfsDrMetrics::EquilibriumClearance(cell[0], cell[1], py) == doctest::Approx(closedForm(cell[0], cell[1])).epsilon(1e-4));
	CHECK(BitfsDrMetrics::EquilibriumClearance(cells[0][0], cells[0][1], py) == doctest::Approx(8.34f).epsilon(1e-3));

	// The height depends on the normal's x and z through their squares alone: the signs and
	// which axis is the larger do not change it.
	const float h = BitfsDrMetrics::EquilibriumClearance(-0.2f, -0.45f, py);
	CHECK(BitfsDrMetrics::EquilibriumClearance(0.2f, 0.45f, py) == doctest::Approx(h).epsilon(1e-4));
	CHECK(BitfsDrMetrics::EquilibriumClearance(0.45f, -0.2f, py) == doctest::Approx(h).epsilon(1e-4));

	// A steeper normal stands lower.
	CHECK(BitfsDrMetrics::EquilibriumClearance(-0.2f, -0.46f, py) < h);
}

// The speed rule (the maintainer's form of 2026-10-10, held to the regime on 2026-10-18, the
// scope a setting since 2026-10-19; ROADMAP 4.6 and 4.12): a crossing must beat the one two
// before it, in speed and in its probed downhill peak, whatever the tilt did between, where
// the setting compares the two: both in the regime ("regime"), or both below it or both in
// it ("everywhere"); never across the regime's edge, never when "off". The third crossing
// here is slower than the first on both counts.
TEST_CASE("dr-oscillations: the speed rule compares crossings where its setting says, never across the regime's edge")
{
	auto status = [](float firstSum, bool firstInRegime, float thirdSum, bool thirdInRegime)
	{
		BitfsDrMetrics::CustomScriptStatus state;
		state.reachedNormRegime = thirdInRegime;
		state.crossingData.push_back({ 3300, 0.f, firstSum, 0.3f, 0.3f, 30.f, 24.f, firstInRegime });
		state.crossingData.push_back({ 3340, 0.f, firstSum, 0.3f, 0.3f, 28.f, 22.f, firstInRegime });
		state.crossingData.push_back({ 3380, 0.f, thirdSum, 0.3f, 0.3f, 23.f, 20.f, thirdInRegime });
		return state;
	};
	const float threshold = 0.1f;
	const SpeedRule regime = SpeedRule::REGIME;
	const SpeedRule everywhere = SpeedRule::EVERYWHERE;
	const SpeedRule off = SpeedRule::OFF;

	// Both below the regime, at the same tilt or a grown one: compared everywhere, not in the
	// regime-only setting.
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.632f, false, 0.632f, false), threshold, 0.0f, regime));
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.632f, false, 0.652f, false), threshold, 0.0f, regime));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(status(0.632f, false, 0.632f, false), threshold, 0.0f, everywhere));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(status(0.632f, false, 0.652f, false), threshold, 0.0f, everywhere));

	// Both in the regime: compared under both settings, whatever the tilt did.
	CHECK(!BitfsDrMetrics::ValidateCrossingData(status(0.672f, true, 0.712f, true), threshold, 0.0f, regime));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(status(0.672f, true, 0.672f, true), threshold, 0.0f, regime));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(status(0.672f, true, 0.712f, true), threshold, 0.0f, everywhere));

	// The earlier crossing below the regime, this one in it: never compared.
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.652f, false, 0.672f, true), threshold, 0.0f, regime));
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.652f, false, 0.672f, true), threshold, 0.0f, everywhere));

	// Off: nothing is compared.
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.672f, true, 0.712f, true), threshold, 0.0f, off));
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.632f, false, 0.632f, false), threshold, 0.0f, off));

	// The same answers from the question the metric script asks before it probes.
	CHECK(BitfsDrMetrics::SpeedRuleCompares(regime, true, true));
	CHECK(!BitfsDrMetrics::SpeedRuleCompares(regime, false, false));
	CHECK(!BitfsDrMetrics::SpeedRuleCompares(regime, true, false));
	CHECK(BitfsDrMetrics::SpeedRuleCompares(everywhere, false, false));
	CHECK(BitfsDrMetrics::SpeedRuleCompares(everywhere, true, true));
	CHECK(!BitfsDrMetrics::SpeedRuleCompares(everywhere, true, false));
	CHECK(!BitfsDrMetrics::SpeedRuleCompares(off, true, true));

	// A faster crossing passes in the regime.
	BitfsDrMetrics::CustomScriptStatus faster = status(0.672f, true, 0.712f, true);
	faster.crossingData.back().speed = 31.f;
	faster.crossingData.back().maxDownhillSpeed = 31.f;
	CHECK(BitfsDrMetrics::ValidateCrossingData(faster, threshold, 0.0f, regime));

	// Which comparisons apply (speedGates, the maintainer, 2026-10-19). The earlier crossing
	// here has a speed of 0 and a swing's peak of 30; a crossing no faster at the crossing
	// but with a faster probed run (31) passes the run-only setting and no other, and one
	// faster at the crossing (31) with a slower run (20) passes the crossing-only setting
	// and no other.
	BitfsDrMetrics::CustomScriptStatus runOnly = status(0.672f, true, 0.712f, true);
	runOnly.crossingData.back().maxDownhillSpeed = 31.f;
	CHECK(BitfsDrMetrics::ValidateCrossingData(runOnly, threshold, 0.0f, regime, SpeedGates::RUN));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(runOnly, threshold, 0.0f, regime, SpeedGates::BOTH));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(runOnly, threshold, 0.0f, regime, SpeedGates::CROSSING));
	BitfsDrMetrics::CustomScriptStatus crossingOnly = status(0.672f, true, 0.712f, true);
	crossingOnly.crossingData.back().speed = 31.f;
	CHECK(BitfsDrMetrics::ValidateCrossingData(crossingOnly, threshold, 0.0f, regime, SpeedGates::CROSSING));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(crossingOnly, threshold, 0.0f, regime, SpeedGates::BOTH));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(crossingOnly, threshold, 0.0f, regime, SpeedGates::RUN));
	// Where the rule does not compare, the gates do not matter.
	CHECK(BitfsDrMetrics::ValidateCrossingData(status(0.672f, true, 0.712f, true), threshold, 0.0f, off, SpeedGates::RUN));

	// The crossing's axes at least minCrossingAxisDiff apart (the maintainer, 2026-10-10): the
	// crossings here are (0.3, 0.3), apart by nothing, so 0.1 refuses the third and 0 lets it
	// be; at (0.5, 0.2) it passes the example's 0.26. (In the regime and faster, so the speed
	// rule lets it be.)
	BitfsDrMetrics::CustomScriptStatus apart = status(0.672f, true, 0.712f, true);
	apart.crossingData.back().speed = 31.f;
	apart.crossingData.back().maxDownhillSpeed = 31.f;
	CHECK(BitfsDrMetrics::ValidateCrossingData(apart, threshold, 0.0f, regime));
	CHECK(!BitfsDrMetrics::ValidateCrossingData(apart, threshold, 0.1f, regime));
	apart.crossingData.back().nX = 0.5f;
	apart.crossingData.back().nZ = 0.2f;
	CHECK(BitfsDrMetrics::ValidateCrossingData(apart, threshold, 0.26f, regime));
}

// A pass's crossings (the maintainer's root mixture, 2026-10-20): a count of the target's
// parity at or under the target. The target itself, from a root at the oscillation before;
// two or four under it, from a root filled in from an earlier aligned pool; never a count
// over the target or of the other parity (the roots' own crossings), and nothing without a
// target.
TEST_CASE("dr-oscillations: a pass's crossings are those of its target's parity at or under it")
{
	CHECK(Scattershot_BitfsDr::PassCrossing(9, 9));
	CHECK(Scattershot_BitfsDr::PassCrossing(7, 9));
	CHECK(Scattershot_BitfsDr::PassCrossing(5, 9));
	CHECK(!Scattershot_BitfsDr::PassCrossing(8, 9));
	CHECK(!Scattershot_BitfsDr::PassCrossing(10, 9));
	CHECK(!Scattershot_BitfsDr::PassCrossing(11, 9));
	CHECK(Scattershot_BitfsDr::PassCrossing(0, 0));
	CHECK(Scattershot_BitfsDr::PassCrossing(1, 1));
	CHECK(!Scattershot_BitfsDr::PassCrossing(0, 1));
	CHECK(!Scattershot_BitfsDr::PassCrossing(0, -1));
}

// One direction per oscillation (the maintainer, 2026-10-17): the first crossing's
// roughTargetAngle is the chord end the leg runs to, the far side of the corner on the rest's
// steeper axis, and the crossings alternate from it. The committed rest (-0.179, 0.393) in
// corner 4 is steeper on z, so the leg runs to the -x -z end (-24576, the corner's A) and the
// first crossing has Mario running toward +x +z, the squish edge's corner, the second back.
TEST_CASE("dr-oscillations: the first crossing's direction follows from the rest's normal and the crossings alternate")
{
	const int16_t a = BitfsDrMetrics::RoughTargetAngleA(4);
	const int16_t b = BitfsDrMetrics::RoughTargetAngleB(4);
	CHECK(Scattershot_BitfsDr::FirstCrossingAngle(-0.1792f, 0.393f, 4) == a);
	CHECK(Scattershot_BitfsDr::FirstCrossingAngle(-0.393f, 0.1792f, 4) == b); // x the steeper axis: the leg runs the other way
	CHECK(Scattershot_BitfsDr::CrossingAngle(a, 1, 4) == a);
	CHECK(Scattershot_BitfsDr::CrossingAngle(a, 2, 4) == b);
	CHECK(Scattershot_BitfsDr::CrossingAngle(a, 3, 4) == a);
	CHECK(Scattershot_BitfsDr::CrossingAngle(b, 1, 4) == b);
	CHECK(Scattershot_BitfsDr::CrossingAngle(b, 4, 4) == a);

	// In every corner, with z the steeper axis: the leg's end lies on the corner's side of x
	// and the other side of z, and is one of the corner's two chord ends.
	for (int quadrant = 1; quadrant <= 4; quadrant++)
	{
		CAPTURE(quadrant);
		const float nx = 0.2f * float(BitfsDrMetrics::CornerSignX(quadrant));
		const float nz = 0.4f * float(BitfsDrMetrics::CornerSignZ(quadrant));
		const int16_t first = Scattershot_BitfsDr::FirstCrossingAngle(nx, nz, quadrant);
		CHECK((first == BitfsDrMetrics::RoughTargetAngleA(quadrant) || first == BitfsDrMetrics::RoughTargetAngleB(quadrant)));
		CHECK(ScriptMath::Sign(gSineTable[uint16_t(first) >> 4]) == BitfsDrMetrics::CornerSignX(quadrant));
		CHECK(ScriptMath::Sign(gCosineTable[uint16_t(first) >> 4]) == -BitfsDrMetrics::CornerSignZ(quadrant));
		CHECK(Scattershot_BitfsDr::CrossingAngle(first, 2, quadrant) != first);
		CHECK(Scattershot_BitfsDr::CrossingAngle(first, 3, quadrant) == first);
	}
}

// The one-cell rule (the maintainer, 2026-11-23; ROADMAP 4.6): with the hand-over's tilt held
// to one value, the cell of the normal follows from the least difference between its axes,
// and nothing picks it by hand. The normals are the committed setup's three crossings at a
// tilt of 0.665, as the game has them: the fixer's target plus whole 0.01 steps, so their
// differences lie 0.02 apart. At 0.3 the cell is the first of them; raising the difference
// by a step gives the next; a normal under the difference is in no cell, in either corner.
TEST_CASE("dr-oscillations: the tilt and the least difference between the axes name one cell of the normal")
{
	const float first[2] = { -0.177264154f, -0.487810194f };  // a difference of 0.311
	const float second[2] = { -0.167264149f, -0.497810185f }; // 0.331
	const float third[2] = { -0.157264143f, -0.507810175f };  // 0.351
	const float under[2] = { -0.187264159f, -0.477810204f };  // 0.291

	CHECK(BitfsDrMetrics::InFirstCell(first[0], first[1], 0.3f));
	CHECK_FALSE(BitfsDrMetrics::InFirstCell(second[0], second[1], 0.3f));
	CHECK_FALSE(BitfsDrMetrics::InFirstCell(third[0], third[1], 0.3f));
	CHECK_FALSE(BitfsDrMetrics::InFirstCell(under[0], under[1], 0.3f));

	CHECK_FALSE(BitfsDrMetrics::InFirstCell(first[0], first[1], 0.32f));
	CHECK(BitfsDrMetrics::InFirstCell(second[0], second[1], 0.32f));
	CHECK(BitfsDrMetrics::InFirstCell(third[0], third[1], 0.34f));

	// The axes' sizes decide, not their signs or which is the steeper: the same cell in
	// another corner, and with x the steeper axis.
	CHECK(BitfsDrMetrics::InFirstCell(-first[0], first[1], 0.3f));
	CHECK(BitfsDrMetrics::InFirstCell(first[1], first[0], 0.3f));
}

// The squish edge's corner (the maintainer, 2026-11-24: the edge is one setting and the same
// stages serve either). The final run goes from the oscillation corner into a neighbouring
// corner: the one with the other sign on z for an x-aligned squish edge (uscx), on x for a
// z-aligned one (uscz). A crossing that runs toward it has the opposite end of the chord as
// its roughTargetAngle. From corner 3 that is corner 4 for uscx and corner 2 for uscz; the
// setup the config had before, uscz from corner 4, runs toward corner 1.
TEST_CASE("dr-oscillations: the crossing toward the squish edge's corner follows from the corner and the edge")
{
	// The corner Mario runs toward after a crossing: the signs of the chord end opposite its
	// roughTargetAngle.
	auto runsToward = [](int16_t roughTargetAngle)
	{
		const int16_t heading = int16_t(roughTargetAngle + 0x8000);
		const bool x = gSineTable[uint16_t(heading) >> 4] > 0;
		const bool z = gCosineTable[uint16_t(heading) >> 4] > 0;
		return x ? (z ? 1 : 2) : (z ? 4 : 3);
	};
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(3, true)) == 4);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(3, false)) == 2);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(4, false)) == 1);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(4, true)) == 3);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(1, true)) == 2);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(1, false)) == 4);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(2, false)) == 3);
	CHECK(runsToward(Scattershot_BitfsDr::SquishCornerCrossingAngle(2, true)) == 1);

	// It is one of the corner's two chord ends, and the two edges have different ones.
	for (int quadrant = 1; quadrant <= 4; quadrant++)
	{
		CAPTURE(quadrant);
		const int16_t a = BitfsDrMetrics::RoughTargetAngleA(quadrant);
		const int16_t b = BitfsDrMetrics::RoughTargetAngleB(quadrant);
		const int16_t alongX = Scattershot_BitfsDr::SquishCornerCrossingAngle(quadrant, true);
		const int16_t alongZ = Scattershot_BitfsDr::SquishCornerCrossingAngle(quadrant, false);
		CHECK((alongX == a || alongX == b));
		CHECK(alongZ == (alongX == a ? b : a));
	}

	// The two setups the config has had, uscx from corner 3 and before it uscz from corner
	// 4, both have that crossing at the angle A, where a config without the setting has it.
	CHECK(Scattershot_BitfsDr::SquishCornerCrossingAngle(3, true) == BitfsDrMetrics::RoughTargetAngleA(3));
	CHECK(Scattershot_BitfsDr::SquishCornerCrossingAngle(4, false) == BitfsDrMetrics::RoughTargetAngleA(4));
}

// The first oscillation's deadline (ROADMAP 4.28). The leg runs against the rest's steeper
// axis, so that axis of the normal steps toward flat by 0.01 on every frame until Mario is
// back past the equilibrium point on it, and the stage refuses a normal under minAxis on an
// axis. The frames left are the steps that axis can still take, counted in the game's float
// arithmetic: 27 from the track movie's hand-over and 28 from the pyramid movie's, the two
// the first oscillation was measured from, and 15 at the end of a leg of twelve frames.
TEST_CASE("dr-oscillations: the first oscillation's frames left are the steps its leg's axis has above minAxis")
{
	const float trackRest[2] = { -0.217264295f, -0.327810347f };   // the fixer's hand-over on the track movie, z the steeper axis
	const float pyramidRest[2] = { -0.227264181f, -0.337810338f }; // and on the pyramid movie

	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(trackRest[0], trackRest[1], trackRest[0], trackRest[1], 0.05f) == 27);
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(pyramidRest[0], pyramidRest[1], pyramidRest[0], pyramidRest[1], 0.05f) == 28);

	// Twelve frames into the leg, each a step of the game's own: x has grown, z has 15 left.
	float normalX = trackRest[0], normalZ = trackRest[1];
	for (int frame = 0; frame < 12; frame++)
	{
		normalX -= 0.01f;
		normalZ += 0.01f;
	}
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(normalX, normalZ, trackRest[0], trackRest[1], 0.05f) == 15);

	// The axis is the rest's steeper one, also once the other axis has become the steeper,
	// and the corner's signs do not matter.
	CHECK(std::fabs(normalX) > std::fabs(normalZ));
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(-normalX, normalZ, -trackRest[0], trackRest[1], 0.05f) == 15);
	// From a rest steeper on x the leg runs against x.
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(-0.2573f, -0.30f, -0.35f, -0.20f, 0.05f) == 20);

	// A lower floor leaves more frames; a normal at or under the floor has none.
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(trackRest[0], trackRest[1], trackRest[0], trackRest[1], 0.02f) == 30);
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(-0.3f, -0.0378f, -0.2f, -0.3f, 0.0f) == 3);
	CHECK(Scattershot_BitfsDr::FirstOscillationFramesLeft(-0.3f, -0.04f, -0.2f, -0.3f, 0.05f) == 0);
}

// The floors' floor below the rest (the maintainer, 2026-12-01). The tilt may fall
// maxDropBelowRest below the rest's own, 0.05 unless the config says otherwise. Where the
// regime's floor, startXzSum, is lower than that, the tilt may fall as far as startXzSum:
// the floor is the lower of the two.
TEST_CASE("dr-oscillations: the tilt's floor is the lower of the rest's tilt less the drop and the regime's floor")
{
	const float rest = 0.575074642f; // the fixer's hand-over on the track movie

	NormalSpecsDto specs;
	CHECK(specs.maxDropBelowRest == 0.05f);

	// The regime's floor above the rest's: the drop below the rest is the floor.
	specs.startXzSum = 0.64f;
	CHECK(Scattershot_BitfsDr::TiltFloor(rest, specs) == rest - 0.05f);
	// The tilt moves in steps of 0.02 from the rest's: two steps down pass, three do not.
	CHECK_FALSE(rest - 0.04f < Scattershot_BitfsDr::TiltFloor(rest, specs));
	CHECK(rest - 0.06f < Scattershot_BitfsDr::TiltFloor(rest, specs));

	// The drop is the config's: at 0.07 three steps down pass.
	specs.maxDropBelowRest = 0.07f;
	CHECK(Scattershot_BitfsDr::TiltFloor(rest, specs) == rest - 0.07f);
	CHECK_FALSE(rest - 0.06f < Scattershot_BitfsDr::TiltFloor(rest, specs));

	// The regime's floor lower than the rest's tilt less the drop: it is the floor.
	specs.maxDropBelowRest = 0.05f;
	specs.startXzSum = 0.45f;
	CHECK(Scattershot_BitfsDr::TiltFloor(rest, specs) == 0.45f);
	CHECK_FALSE(rest - 0.12f < Scattershot_BitfsDr::TiltFloor(rest, specs));
	// Between the two the lower one holds, whichever it is.
	specs.startXzSum = 0.53f;
	CHECK(Scattershot_BitfsDr::TiltFloor(rest, specs) == rest - 0.05f);
}

// The three floors, the dr stage's rule for the tilt (TiltRule::FLOORS), and the window
// rule in their place (the maintainer, 2026-12-01 and 02; ROADMAP 4.35). The numbers are
// those of the run that showed what the floors do to a stage that continues another. The
// fixer handed over at a tilt of 0.675, the dr stage brought the tilt down to 0.615, and
// the final oscillation stage, whose regime begins at 0.64, started from those crossings.
// Under the floors a root's first frame is refused: the lineage has been at 0.675, so the
// climb rule asks for 0.655, and the floor below the rest is 0.64. Under the window rule
// the floors are not read.
TEST_CASE("dr-oscillations: the tilt floors are the regime's, the one below the rest and the climb; the window rule reads none of them")
{
	const float rest = 0.675074f, root = 0.615074f, window = 0.655074f;

	// A state's tilt record: its tilt, whether its lineage has been in the regime and has
	// begun to rise, the highest tilt the lineage has had, and whether a frame of its
	// oscillation broke the window rule.
	auto state = [](float xzSum, bool reachedRegime, bool startedIncreasing, float highest, bool windowRuleBroken = false)
	{
		BitfsDrMetrics::CustomScriptStatus status;
		status.xzSum = xzSum;
		status.reachedNormRegime = reachedRegime;
		status.xzSumStartedIncreasing = startedIncreasing;
		status.maxXzSum = highest;
		status.windowRuleBroken = windowRuleBroken;
		return status;
	};
	auto passes = [](const BitfsDrMetrics::CustomScriptStatus& status, float restXzSum, const NormalSpecsDto& specs)
	{
		return Scattershot_BitfsDr::TiltPasses(status, restXzSum, specs);
	};

	NormalSpecsDto specs;
	specs.startXzSum = 0.64f;
	specs.minXzSum = 0.64f;
	specs.maxDropBelowRest = 0.0f;
	CHECK(specs.tiltRule == TiltRule::FLOORS);

	// A frame from a root is refused, below the regime with the lineage's highest tilt the
	// rest's. The floor alone refuses it and so does the climb rule alone.
	CHECK_FALSE(passes(state(root, false, true, rest), rest, specs));
	specs.maxDropBelowRest = 0.07f; // the floor at 0.605, under the root: the climb rule still refuses
	CHECK_FALSE(passes(state(root, false, true, rest), rest, specs));
	CHECK(passes(state(root, false, false, root), rest, specs)); // a lineage that has not risen yet
	specs.maxDropBelowRest = 0.0f;

	// The three floors, each on its own.
	CHECK_FALSE(passes(state(root, true, true, rest), rest, specs));        // in the regime, under its floor
	CHECK_FALSE(passes(state(0.635074f, false, false, rest), rest, specs)); // under the lower of the rest's tilt and the regime's floor
	CHECK(passes(state(window, true, true, rest), rest, specs));
	CHECK(passes(state(window, false, true, rest), rest, specs));           // 0.02 under the highest: one shift is allowed
	CHECK_FALSE(passes(state(window, false, true, 0.715074f), 0.715074f, specs)); // 0.06 under it: not
	// The floors do not read the window rule's record.
	CHECK(passes(state(window, true, true, rest, true), rest, specs));

	// With the drop at 0 and the rest below the regime's floor, the floor is the rest's own
	// tilt. A state at that tilt passes, also when the float sum of its two axes comes out
	// a little under the rest's, as it does a few steps along the chord. A step below is
	// refused.
	const float lowRest = 0.575074f;
	CHECK(Scattershot_BitfsDr::TiltFloor(lowRest, specs) == lowRest);
	CHECK(passes(state(lowRest, false, false, lowRest), lowRest, specs));
	CHECK(passes(state(lowRest - 0.0000002f, false, false, lowRest), lowRest, specs));
	CHECK_FALSE(passes(state(lowRest - 0.02f, false, false, lowRest), lowRest, specs));

	// The window rule: a state passes unless a frame of its oscillation broke the rule,
	// whatever its lineage did before. The root's frame, which the floors refuse, passes.
	specs.tiltRule = TiltRule::WINDOW;
	CHECK(passes(state(root, false, true, rest), rest, specs));
	CHECK(passes(state(root, true, true, rest), rest, specs));
	CHECK_FALSE(passes(state(window, true, true, rest, true), rest, specs));
}

// The window rule for one frame (the maintainer, 2026-12-01; ROADMAP 4.35), judged against
// the frame before it. A tilt below the window floor may not go down. A tilt at the floor
// or above it may not go below the floor. The numbers are those of the two runs that
// showed the need, both with the final oscillation stage's floor at 0.64. In the first its
// roots were below the window: the dr stage had brought the tilt down from the fixer's
// 0.675 to 0.615. In the second they were above it, at 0.675. The tilt moves in steps of
// 0.02.
TEST_CASE("dr-oscillations: under the window rule a tilt below the window floor may not go down, and one above it may not go below it")
{
	const float windowFloor = 0.64f;
	const float t595 = 0.595074f, t615 = 0.615074f, t635 = 0.635074f, t655 = 0.655074f, t675 = 0.675074f, t695 = 0.695074f;
	auto allowed = [&](float before, float now) { return BitfsDrMetrics::TiltStepAllowed(before, now, windowFloor); };

	// Below the floor the tilt may stay or rise, into the window too.
	CHECK(allowed(t615, t615));
	CHECK(allowed(t615, t635));
	CHECK(allowed(t635, t655));
	// It may not go down. The rule looks one frame back, so a step up before does not buy
	// a step down.
	CHECK_FALSE(allowed(t635, t615));
	CHECK_FALSE(allowed(t615, t595));
	// A float sum that rounds a little lower is not a step down.
	CHECK(allowed(t635, t635 - 0.00001f));

	// At the floor or above it the tilt may rise, stay, and come down as far as the floor.
	CHECK(allowed(t655, t675));
	CHECK(allowed(t675, t675));
	CHECK(allowed(t695, t675));
	CHECK(allowed(t675, t655));
	// It may not go below the floor, from the window or from above it.
	CHECK_FALSE(allowed(t655, t635));
	CHECK_FALSE(allowed(t675, t635));
	// A tilt exactly at the floor is at it, not below it.
	CHECK(allowed(windowFloor, windowFloor));
	CHECK_FALSE(allowed(windowFloor, t635));

	// The floor is the stage's own: the same steps under a floor of 0.66.
	CHECK_FALSE(BitfsDrMetrics::TiltStepAllowed(t675, t655, 0.66f));
	CHECK(BitfsDrMetrics::TiltStepAllowed(t695, t675, 0.66f));
	CHECK(BitfsDrMetrics::TiltStepAllowed(t655, t655, 0.66f));
	CHECK_FALSE(BitfsDrMetrics::TiltStepAllowed(t655, t635, 0.66f));
}
