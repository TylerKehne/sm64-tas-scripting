#include <Scattershot_BitfsScEnding.hpp>
#include <BitFsObjects.hpp>
#include <MarioDeath.hpp>
#include <MarioXzVelocity.hpp>
#include <Sm64ActionNames.hpp>
#include <ScriptMath.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

void Scattershot_BitfsScEnding::SelectMovementOptions()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    auto state = GetMetrics(GetCurrentFrame());
    const uint32_t action = marioState->action;
    const float speed = marioState->forwardVel;
    const bool running = action == ACT_WALKING || action == ACT_FINISH_TURNING_AROUND;
    const bool stopped = action == ACT_FREEFALL_LAND_STOP || action == ACT_BRAKING_STOP;
    // The brake begins within BrakeReach of the squish edge, where the maintainer's example
    // movies begin their approach, and a stick held back is offered only there: on the run
    // it is a turnaround in the middle of the platform, half of the fourth run's rows.
    const float edgeDistance = SquishEdgeDistance(marioState, pyramid);
    // A boost's landing, on the landing stop's first frame, further inside than the dive
    // recover's landing zone: the landing's speed is still there. From it, and on the
    // boosted run after it, the brake begins as much further out as a turnaround from
    // that speed needs (BoostBrakeReach): the run can be as fast as 48.
    const bool boostLanding = action == ACT_FREEFALL_LAND_STOP && speed != 0.0f && edgeDistance > DrLandingReach
        && state.approach == BitfsScEndingMetrics::Approach::DIVE_RECOVER;
    const bool nearEdge = edgeDistance <= (state.boosted || boostLanding ? BoostBrakeReach(speed) : BrakeReach);
    const bool freeYaw = nearEdge || state.phase != BitfsScEndingMetrics::Phase::SWING;
    // The approach begins within the dive recover's reach of the edge (DrReach plus the
    // landing's), the turn toward the aim counted: the run turns 2048 a frame, so the turn
    // from its heading to the aim's takes its frames at the run's speed (the uscz movie
    // turns its last five frames, 150 units, from 8 to 17 thousand). Until then the run
    // keeps its speed: the minimum downhill angle toward the target corner, which at the
    // hand-over's tilt is the movie's own heading, up the low edge toward the far corner
    // (the movie runs 7 frames at it from 28 to 35; a random stick ran uphill and bled to
    // 25). The dive recover does its own turn (Dive); it is offered where the speed the
    // turn leaves, TurnSpeedCost a frame of it, is still the dive's 29, and the edge not
    // yet nearer than the dive's window.
    float aimX, aimZ;
    AimPoint(CatchFace(BitfsScEndingMetrics::Face::Of(pyramid)), Pushes(marioState), aimX, aimZ);
    const int16_t aimYaw = atan2s(aimZ - marioState->pos[2], aimX - marioState->pos[0]);
    const float turnFrames = std::fabs(float(int16_t(aimYaw - marioState->faceAngle[1]))) / 2048.0f;
    // A boosted run has its speed already, and is approaching wherever it is.
    const bool approaching = state.boosted || edgeDistance - turnFrames * std::max(speed, 1.0f) <= DrReach + DrLandingReach;
    const bool diveSpeed = speed - TurnSpeedCost * turnFrames >= 29.0f;
    const bool diveReaches = edgeDistance - turnFrames * std::max(speed, 1.0f) <= DrDiveFrom && edgeDistance >= DrReach - 2.0f * DrLandingReach;
    // The slide to the edge is offered on the same speed, from where its dive is first tried
    // until the edge is too near for a slide to slow down in.
    const bool slideReaches = edgeDistance - turnFrames * std::max(speed, 1.0f) <= SlideDiveFrom && edgeDistance >= SlideDiveNear;
    // The boost's dive is offered at the dive's 29 while the edge is still far enough for a
    // landing with room, once a run. The crouch slide is offered on the boosted run from
    // where a slide is first tried.
    const bool boostReaches = !state.boosted && speed >= 29.0f && edgeDistance >= BoostDiveNear;
    const bool crouchReaches = state.boosted && action == ACT_WALKING && edgeDistance <= SlideDiveFrom;
    // The second dive recover, after a boost: at the dive's 29, from the boost's landing
    // frame or the boosted run, while the edge is no nearer than a dive recover lands from.
    const bool secondDiveReaches = (state.boosted || boostLanding) && speed >= 29.0f && edgeDistance >= DrReach - 2.0f * DrLandingReach;
    // The searched run off: from a run at over the run off's speed, within its reach of the
    // squish edge.
    const bool runOffReaches = running && speed > BitfsScEndingMetrics::RunOffSpeed && edgeDistance <= RunOffReach;
    // The C-up NUT spot trick: from a stop or from idle within CUpReach of the squish edge,
    // which a walk at the move's most speed and the slowdown after it cover. Or from a walk
    // or a slowdown that is slow already, within the reach of the speed it has: what it
    // moves while it loses 1 a frame, and a unit more for the press's own frame, on which
    // a stick can still add to it. Offered within CUpReach from a walk as well, the move
    // was drawn 12,000 to 16,000 times from one in a run of 100,000 shots, and found a
    // press from one once in two runs: a failed move ends the pellet (ROADMAP 4.11).
    const bool slow = (action == ACT_WALKING || action == ACT_DECELERATING) && speed >= 0.0f && speed <= CUpSpeed;
    float slowReach = 1.0f;
    for (float left = speed; slow && left > 0.0f; left -= 1.0f)
        slowReach += left;
    const bool cUpReaches = ((stopped || action == ACT_IDLE) && edgeDistance <= CUpReach) || (slow && edgeDistance <= slowReach);

    // The random frame's stick: mostly full, any yaw where a turnaround is wanted; its buttons
    // from ApplyMovement's probabilities.
    AddRandomMovementOption(
        {
            {BasicMoves::MAX_MAGNITUDE, 4},
            {BasicMoves::RANDOM_MAGNITUDE, 2}
        });

    AddRandomMovementOption(
        {
            {BasicMoves::MATCH_FACING_YAW, 2},
            {BasicMoves::ANTI_FACING_YAW, freeYaw ? 1 : 0},
            {BasicMoves::SAME_YAW, 2},
            {BasicMoves::RANDOM_YAW, freeYaw ? 8 : 0}
        });

    AddRandomMovementOption(
        {
            {BasicMoves::RANDOM_BUTTONS, 1}
        });

    // The last frame before the C-up NUT spot trick's fall has the fall next, nothing else
    // (the metric script's cUpNutNext): the next frame is the fall's first whatever a move
    // writes on it, and the metric script has searched the falls from here already.
    if (state.fallNext && !state.departed)
    {
        AddMovementOption(CustomMoves::FALL_TO_CATCH);
        return;
    }

    switch (state.phase)
    {
    case BitfsScEndingMetrics::Phase::SWING:
        // The run toward the target corner and its edge, and the two ways the approach begins:
        // the dive recover from 29 speed where it keeps the band, or, within reach of the edge,
        // the stick held back or released. The turn toward the edge is uphill and costs about
        // a unit of speed a frame, so it is offered once the run is fast (the examples turn at
        // 34 to 37 and dive at 31; the sixth run turned from the hand-over's 13 to 21 and never
        // reached 29 again): until then the run gathers speed along the low edge.
        AddRandomMovementOption(
            {
                // The run is the minimum downhill angle and little else throughout: the dive
                // needs 29 after its turn toward the aim, which costs about half a unit of speed
                // a frame for five frames, so the run must gather 32 or more first (the movie
                // turns at 35; from the day's roots, 23 at the crossing, the runs reached 34 at
                // most seven frames in, and with the turn drawn from the crossing on, where the
                // approach already begins for most roots, none completed it: every frame in
                // the dive's window still headed up the low edge, 2026-10-12). The turn to the
                // edge and the stick within a quarter turn serve the brake's approach.
                // A boosted run does not draw the minimum downhill angle: that heading
                // is for gathering speed along the low edge, and it has its speed.
                {CustomMoves::NO_SCRIPT, 1},
                {CustomMoves::RUN_RANDOM, running && approaching ? 2 : 0},
                {CustomMoves::RUN_DOWNHILL_MIN, state.boosted ? 0 : 8},
                {CustomMoves::RUN_DOWNHILL, state.boosted ? 0 : 2},
                {CustomMoves::TURN_UPHILL, running && speed > 16.0f && approaching ? 1 : 0},
                {CustomMoves::RUN_TO_EDGE, running && speed >= 27.0f && approaching ? 4 : 0},
                // The snake: a climb before the downhill run, and the turn back onto it.
                // It is offered anywhere on the run and at any speed. The turn to the edge
                // above is offered from 27 of speed, and half the hand-overs at the highest
                // tilts are slower. From those a climb of several frames came about only by
                // chance, out of the one-frame moves (ROADMAP 4.53). A boosted run does not
                // draw it, as it does not draw the minimum downhill angle the move ends on.
                {CustomMoves::SNAKE, running && !state.boosted ? _args.weightSnake : 0},
                {CustomMoves::DIVE, !state.boosted && running && diveSpeed && diveReaches ? 6 * _args.weightDive : 0},
                // After a boost the dive recover to the edge is the second one, a move of
                // its own: no turn is asked of it, and it aims further up the edge.
                {CustomMoves::SECOND_DIVE, running && secondDiveReaches ? 3 * _args.weightSecondDive : 0},
                // The boost: a dive recover for its speed, while the edge is still far. Drawn
                // as often as the slide to the edge.
                {CustomMoves::BOOST_DIVE, running && boostReaches ? 3 * _args.weightBoost : 0},
                // The slide to the edge, drawn half as often as the dive recover. At that it
                // brought most of a run's squish cancels on the +z edge and left the other
                // approaches' counts where they were (ROADMAP 4.27, 2026-11-24).
                {CustomMoves::DIVE_SLIDE, running && diveSpeed && slideReaches ? 3 * _args.weightDiveSlide : 0},
                {CustomMoves::CROUCH_SLIDE, crouchReaches ? 3 * _args.weightCrouchSlide : 0},
                {CustomMoves::HOLD_BACK, running && nearEdge ? 2 * _args.weightBrake : 0},
                {CustomMoves::RELEASE, running && nearEdge ? _args.weightBrake : 0},
                // The searched run off, drawn as often as the random frame: it fails
                // wherever no leave from here has a catch, 99 calls in 100, and a failed move
                // ends the pellet. It is offered from the run alone. It plays its own
                // braking frames, so a brake's state has no leave that the run before it
                // lacks. Offered from the brake as well it was one of the brake's draws in
                // six, and 98 in 100 of those failed (ROADMAP 4.34).
                {CustomMoves::RUN_OFF, runOffReaches ? _args.weightRunOff : 0}
            });
        break;

    case BitfsScEndingMetrics::Phase::DIVE:
        // The dive recover's moves after the dive, nothing else: from the slide the rollout's
        // press and first frame, from the rollout its flight to the landing stop. They are
        // the frames the recover played as one move until 2026-10-13, steered by the same
        // compares; they are moves of their own for the CSV's rows (Dive).
        // A dive that began the slide to the edge has the slide next instead. With the pause
        // buffer off the two dives look alike, and either move may follow, by its weight.
        if (action == ACT_FORWARD_ROLLOUT)
            AddMovementOption(CustomMoves::LANDING);
        else if (state.approach == BitfsScEndingMetrics::Approach::DIVE_SLIDE)
        {
            AddRandomMovementOption(
                {
                    {CustomMoves::SLIDE, _args.pauseBuffer ? 1 : _args.weightDiveSlide},
                    {CustomMoves::ROLLOUT, _args.pauseBuffer ? 0 : _args.weightDive}
                });
        }
        else
            AddMovementOption(CustomMoves::ROLLOUT);
        break;

    case BitfsScEndingMetrics::Phase::BRAKE:
        // A crouch slide has the slide next, nothing else, as the slide to the edge's dive has.
        if (action == ACT_CROUCH_SLIDE)
        {
            AddMovementOption(CustomMoves::SLIDE);
            break;
        }
        AddRandomMovementOption(
            {
                {CustomMoves::NO_SCRIPT, 1},
                {CustomMoves::TURN_UPHILL, running ? 1 : 0},
                {CustomMoves::HOLD_BACK, 3 * _args.weightBrake},
                {CustomMoves::RELEASE, 3 * _args.weightBrake},
                {CustomMoves::WALK_OFF, speed < 16.0f ? _args.weightWalkOff : 0},
                {CustomMoves::PARALLEL, _args.weightParallel},
                // The C-up NUT spot trick fails wherever no frame ahead has a NUT spot, most
                // calls, and a failed move ends the pellet, so it is drawn about as often
                // as the random frame, here and from a stop.
                {CustomMoves::CUP_DECEL, cUpReaches ? _args.weightCUp : 0}
            });
        break;

    case BitfsScEndingMetrics::Phase::EDGE:
        // A boost's landing: the moves that keep the landing's speed are the only ones, the
        // run on, the crouch slide, within a turnaround's reach of the edge the stick held
        // back, which is a turnaround at that speed on the same frame, and a second dive
        // recover, whose dive may be on this frame. A stop this far from the edge has
        // nothing to do.
        if (boostLanding)
        {
            AddRandomMovementOption(
                {
                    {CustomMoves::RUN_TO_EDGE, 2},
                    {CustomMoves::CROUCH_SLIDE, _args.weightCrouchSlide},
                    {CustomMoves::HOLD_BACK, nearEdge ? 2 * _args.weightBrake : 0},
                    {CustomMoves::SECOND_DIVE, secondDiveReaches ? 3 * _args.weightSecondDive : 0}
                });
            break;
        }
        AddRandomMovementOption(
            {
                {CustomMoves::NO_SCRIPT, 1},
                {CustomMoves::WALK_OFF, 2 * _args.weightWalkOff},
                // The leave along the edge, from a stop or from idle, where a walk from idle
                // can reach the edge in the frames the move holds its stick for.
                {CustomMoves::LEAVE_ALONG, (stopped || action == ACT_IDLE) && edgeDistance <= LeaveAlongReach ? 3 * _args.weightWalkOff : 0},
                // The low-speed departure on the first frame it can be had, drawn about as often
                // as the other leaves from a stop together: every squish cancel a dive recover
                // made left one to three frames after its landing, and the other leaves take
                // three frames or more, most often five to eight (ROADMAP 4.11, 2026-11-23).
                {CustomMoves::LEAVE_SLOW, (stopped || action == ACT_IDLE) && edgeDistance <= LeaveSlowReach ? 8 * _args.weightLeaveSlow : 0},
                {CustomMoves::PARALLEL, _args.weightParallel},
                {CustomMoves::QUICKTURN, stopped ? 3 * _args.weightQuickturn : 0},
                {CustomMoves::PUNCH_CANCEL, action == ACT_FREEFALL_LAND_STOP || action == ACT_IDLE ? 2 * _args.weightPunchCancel : 0},
                {CustomMoves::CUP_DECEL, cUpReaches ? _args.weightCUp : 0},
                {CustomMoves::WAIT, 2 * _args.weightWait},
                {CustomMoves::WAIT_FOR_TILT, stopped ? 3 * _args.weightWait : 0},
                // NutStop fails wherever the tilt has no NUT spot, and a failed move ends the
                // pellet, so it is drawn about as often as the random frame.
                {CustomMoves::NUT_STOP, (stopped || action == ACT_IDLE) && edgeDistance <= NutStopReach ? _args.weightNutStop : 0}
            });
        break;

    case BitfsScEndingMetrics::Phase::AIR:
    {
        // The platform frames NutLand seeks are to be had while Mario is shallower than the
        // catch (the top within FloorReach above him: deeper, the sweep squishes him instead)
        // and the edge, as it will stand a frame on, is about to cover him or within a
        // sideways stick's reach of it (SidewaysStrain, across the facing; along it a stick
        // moves him 1.5, so the reach is taken as the smaller).
        const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
        const auto next = BitfsScEndingMetrics::NextFace(pyramid);
        const float outside = face.Out(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2])
            - next.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2]);
        const float topAbove = face.TopHeight(marioState->pos[0], marioState->pos[2]) - marioState->pos[1];
        const bool platformInReach = !state.onPlatform && topAbove < BitfsScEndingMetrics::FloorReach && outside <= 2.0f;
        // The fall to the catch is the whole fall, so it is drawn as often as the one-frame
        // strain: a pellet that leaves the platform draws its next move from here, and the
        // fall's first frames are the ones that cannot be had again.
        const bool falling = (action & ACT_FLAG_AIR) != 0 && !state.onPlatform;
        // A run off's departure has the fall next, nothing else, as the dive's slide has
        // its rollout. The searched leave was kept for the catch that fall has, and every
        // draw of the fall from the departure takes another of its catches. Drawn by its
        // weight among the one-frame air moves, the fall was one draw in eight after a
        // run off in the working config. Two runs then had 47 and 102 squish cancels near
        // the outlier of 2026-12-01, from 136 and 289 leaves with the most tilt left. With
        // the fall next, runs have 449 to 481 from 108 to 128 such leaves. The one-frame
        // moves had made 1 in 20 of the run offs' squish cancels, and 1 of their 271
        // ceiling stops (ROADMAP 4.34).
        //
        // A leave along the edge's departure has the fall next too (2026-12-05). The dive
        // in the air needs it: a dive's frame and the sticks around it are found together
        // by the fall's search alone, and a one-frame move drawn first takes the fall's
        // first frame from it. With this rule a run of 100,000 shots had 165 dive recover
        // squish cancels that end in a dive, 81 down the edge and 84 up it. Without it two
        // runs had 20 and 3. The leave is told by the game's state, as the run off is: a walk off
        // the squish edge, from idle or from a slower walk than a run off's, that faces
        // LeaveAlongFirst or more from straight off the edge, either way. The leave's own
        // move makes such a leave (LeaveAlong), and so do the other walks off the edge now
        // and then.
        //
        // The metric script names both departures (fallNext), and on such a frame it has
        // searched the falls already: every pellet that begins there plays one of them.
        if (state.fallNext)
        {
            AddMovementOption(CustomMoves::FALL_TO_CATCH);
            break;
        }
        AddRandomMovementOption(
            {
                {CustomMoves::NO_SCRIPT, 1},
                {CustomMoves::WAIT, 1},
                {CustomMoves::STRAIN_BACK, 6 * _args.weightStrainBack},
                {CustomMoves::AIR_DIVE, action == ACT_FREEFALL ? 2 * _args.weightAirDive : 0},
                {CustomMoves::NUT_LAND, platformInReach ? 2 * _args.weightNutLand : 0},
                {CustomMoves::FALL_TO_CATCH, falling ? 6 * _args.weightFallToCatch : 0}
            });
        break;
    }
    }
}

bool Scattershot_BitfsScEnding::ApplyMovement()
{
    auto state = GetMetrics(GetCurrentFrame());

    if (!CheckMovementOptions(CustomMoves::NO_SCRIPT))
    {
        if (CheckMovementOptions(CustomMoves::RUN_RANDOM))
            return RunRandom();
        if (CheckMovementOptions(CustomMoves::RUN_DOWNHILL_MIN))
            return RunDownhill_1f();
        if (CheckMovementOptions(CustomMoves::RUN_DOWNHILL))
            return RunDownhill_1f(false);
        if (CheckMovementOptions(CustomMoves::TURN_UPHILL))
            return TurnUphill_1f();
        if (CheckMovementOptions(CustomMoves::RUN_TO_EDGE))
            return RunToEdge();
        if (CheckMovementOptions(CustomMoves::SNAKE))
            return Snake();
        if (CheckMovementOptions(CustomMoves::DIVE))
            return Dive();
        if (CheckMovementOptions(CustomMoves::SECOND_DIVE))
            return Dive(DiveKind::SECOND);
        if (CheckMovementOptions(CustomMoves::BOOST_DIVE))
            return Dive(DiveKind::BOOST);
        if (CheckMovementOptions(CustomMoves::ROLLOUT))
            return Rollout();
        if (CheckMovementOptions(CustomMoves::LANDING))
            return Landing();
        if (CheckMovementOptions(CustomMoves::DIVE_SLIDE))
            return DiveSlide();
        if (CheckMovementOptions(CustomMoves::SLIDE))
            return Slide();
        if (CheckMovementOptions(CustomMoves::CROUCH_SLIDE))
            return CrouchSlide();
        if (CheckMovementOptions(CustomMoves::HOLD_BACK))
            return HoldBack();
        if (CheckMovementOptions(CustomMoves::RELEASE) || CheckMovementOptions(CustomMoves::WAIT))
        {
            AdvanceFrameWrite(Inputs(0, 0, 0));
            return true;
        }
        if (CheckMovementOptions(CustomMoves::WAIT_FOR_TILT))
            return WaitForTilt();
        if (CheckMovementOptions(CustomMoves::WALK_OFF))
            return WalkOff();
        if (CheckMovementOptions(CustomMoves::LEAVE_ALONG))
            return LeaveAlong();
        if (CheckMovementOptions(CustomMoves::LEAVE_SLOW))
            return LeaveSlow();
        if (CheckMovementOptions(CustomMoves::PUNCH_CANCEL))
            return PunchCancel();
        if (CheckMovementOptions(CustomMoves::PARALLEL))
            return Parallel();
        if (CheckMovementOptions(CustomMoves::RUN_OFF))
            return RunOff();
        if (CheckMovementOptions(CustomMoves::QUICKTURN))
            return Quickturn();
        if (CheckMovementOptions(CustomMoves::CUP_DECEL))
            return CUpDecel();
        if (CheckMovementOptions(CustomMoves::STRAIN_BACK))
            return StrainBack();
        if (CheckMovementOptions(CustomMoves::AIR_DIVE))
            return AirDive();
        if (CheckMovementOptions(CustomMoves::NUT_STOP))
            return NutStop();
        if (CheckMovementOptions(CustomMoves::NUT_LAND))
            return NutLand();
        if (CheckMovementOptions(CustomMoves::FALL_TO_CATCH))
            return FallToCatch();
    }

    // The random frame. No A (the setup is for an A-button-challenge run), no B (the dive
    // recover's moves press it, and no random frame is drawn in the recover), no Z (the
    // crouch slide's move presses it; drawn here it would begin a crouch slide anywhere on
    // the run, which nothing follows, and from a stop or in the air it is a crouch or a
    // ground pound, which the stage refuses), C-up now and then, since anything but A is
    // allowed (the maintainer, 2026-10-05). On the run it must keep the pyramid stepping;
    // afterwards the validation judges the frame.
    Inputs inputs = RandomInputs(
        {
            {Buttons::A, 0},
            {Buttons::B, 0},
            {Buttons::Z, 0},
            {Buttons::C_UP, 0.1}
        });
    if (state.phase == BitfsScEndingMetrics::Phase::SWING)
        return StepInputs(inputs);

    AdvanceFrameWrite(inputs);
    return true;
}

BinaryStateBin<16> Scattershot_BitfsScEnding::GetStateBin()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    auto metrics = GetMetrics(GetCurrentFrame());

    int actionValue;
    switch (marioState->action)
    {
        case ACT_WALKING: actionValue = 0; break;
        case ACT_FINISH_TURNING_AROUND: actionValue = 1; break;
        case ACT_TURNING_AROUND: actionValue = 2; break;
        case ACT_BRAKING: actionValue = 3; break;
        case ACT_BRAKING_STOP: actionValue = 4; break;
        case ACT_DECELERATING: actionValue = 5; break;
        case ACT_IDLE: actionValue = 6; break;
        case ACT_FREEFALL: actionValue = 7; break;
        case ACT_FREEFALL_LAND: actionValue = 8; break;
        case ACT_FREEFALL_LAND_STOP: actionValue = 9; break;
        case ACT_DIVE: actionValue = 10; break;
        case ACT_DIVE_SLIDE: actionValue = 11; break;
        case ACT_FORWARD_ROLLOUT: actionValue = 12; break;
        case ACT_CROUCH_SLIDE: actionValue = 13; break;
        default: actionValue = 14;
    }

    const float xMin = pyramid->oPosX - SearchHalfExtent;
    const float xMax = pyramid->oPosX + SearchHalfExtent;
    const float zMin = pyramid->oPosZ - SearchHalfExtent;
    const float zMax = pyramid->oPosZ + SearchHalfExtent;
    const float xPosValue = std::clamp(marioState->pos[0], xMin, xMax);
    const float zPosValue = std::clamp(marioState->pos[2], zMin, zMax);

    uint8_t bitCursor = 0;
    BinaryStateBin<16> state;

    if (!metrics.initialized)
    {
        state.AddValueBits(bitCursor, 1, 0);
        state.AddValueBits(bitCursor, 4, actionValue);
        state.AddRegionBitsByRegionSize(bitCursor, 8, xPosValue, xMin, xMax, 100.0f);
        state.AddRegionBitsByRegionSize(bitCursor, 8, zPosValue, zMin, zMax, 100.0f);
        return state;
    }

    // The scenario so far keeps its own populations: the phase, the approach and the
    // quickturn; in the dive recover, near the edge and in the air the position to the unit
    // (each of the recover's rows is a dive of its own, which a coarser bin would merge). Speed is the
    // fitness on the run, not a bin: with it the first run made 416,000 blocks in 1,730
    // shots, near-duplicates a block apart, and would have hit the block cap before the
    // leave was explored (2026-10-06).
    // A crouch slide's row is a slide of its own as well. And a boosted run keeps its own
    // population: on the run the fitness is speed, and a run at 45 would take every bin
    // from the runs at 30 that share it. The last frame before the C-up NUT spot trick's
    // fall is fine as well, and has its facing to the HAU at the bin's end: the fall
    // begins there, and a walk onto the spot that faces another way has other falls.
    const bool fine = metrics.phase == BitfsScEndingMetrics::Phase::DIVE || metrics.phase == BitfsScEndingMetrics::Phase::EDGE
        || metrics.phase == BitfsScEndingMetrics::Phase::AIR || marioState->action == ACT_CROUCH_SLIDE || metrics.cUpNutNext;
    state.AddValueBits(bitCursor, 1, 1);
    state.AddValueBits(bitCursor, 4, actionValue);
    state.AddValueBits(bitCursor, 3, int(metrics.phase));
    state.AddValueBits(bitCursor, 3, int(metrics.approach));
    state.AddValueBits(bitCursor, 1, metrics.quickturn ? 1 : 0);
    state.AddValueBits(bitCursor, 1, metrics.boosted ? 1 : 0);
    if (metrics.departed)
    {
        // After the departure the bin is fine (the maintainer, 2026-10-17): the position to
        // the quarter unit across and the unit up, the speed to the unit, the facing to the
        // HAU, and the pyramid's normal as the tilt |nX| + |nZ| and the axes' difference
        // |nX| - |nZ| to the hundredth (the components step by 0.01, so rounding reads the
        // step they are on) and its y to the ten-thousandth. A squish cancel is kept once
        // per block, so this keeps squish cancels a fraction of a unit apart as distinct
        // solutions, and the falling states on the way to them apart as well; what it
        // costs in blocks and time is measured in ROADMAP 4.11.
        const float yMin = BitfsScEndingMetrics::LavaHeight - 128.0f;
        const float yMax = pyramid->oPosY + 512.0f;
        const float normalX = std::fabs(pyramid->oTiltingPyramidNormalX);
        const float normalZ = std::fabs(pyramid->oTiltingPyramidNormalZ);
        const long tiltHundredths = std::clamp(std::lround((normalX + normalZ) / 0.01f), 0L, 255L);
        const long axisDiffHundredths = std::clamp(std::lround((normalX - normalZ) / 0.01f), -200L, 200L) + 200L;
        const long normalYTenThousandths = std::clamp(std::lround(pyramid->oTiltingPyramidNormalY / 0.0001f), 0L, 16383L);
        state.AddValueBits(bitCursor, 1, 1);
        state.AddRegionBitsByRegionSize(bitCursor, 12, xPosValue, xMin, xMax, 0.25f);
        state.AddRegionBitsByRegionSize(bitCursor, 12, zPosValue, zMin, zMax, 0.25f);
        state.AddRegionBitsByRegionSize(bitCursor, 10, std::clamp(marioState->pos[1], yMin, yMax), yMin, yMax, 1.0f);
        state.AddRegionBitsByRegionSize(bitCursor, 9, std::clamp(marioState->forwardVel, -256.0f, 256.0f), -256.0f, 256.0f, 1.0f);
        state.AddValueBits(bitCursor, 12, uint16_t(marioState->faceAngle[1]) >> 4);
        state.AddValueBits(bitCursor, 8, uint64_t(tiltHundredths));
        state.AddValueBits(bitCursor, 9, uint64_t(axisDiffHundredths));
        state.AddValueBits(bitCursor, 14, uint64_t(normalYTenThousandths));
    }
    else
    {
        state.AddValueBits(bitCursor, 1, 0);
        state.AddRegionBitsByRegionSize(bitCursor, 10, xPosValue, xMin, xMax, fine ? 1.0f : 5.0f);
        state.AddRegionBitsByRegionSize(bitCursor, 10, zPosValue, zMin, zMax, fine ? 1.0f : 5.0f);
        state.AddRegionBitsByNRegions(bitCursor, 5, int(marioState->faceAngle[1]), -32768, 32767, 32);
        // And whether the camera's C-up mode is on. From the next frame it puts Mario in first
        // person, so the same Mario without it has other frames ahead: a deceleration with no
        // stick looks the same with first person and without, until a stick ends one of them.
        const int16_t cameraFlags = *static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
        state.AddValueBits(bitCursor, 1, (cameraFlags & CamMoveCUpMode) ? 1 : 0);
    }

    // The normal as what matters of it: the steps to the target on each axis, and their side.
    state.AddValueBits(bitCursor, 6, std::clamp(std::abs(metrics.incrementFrames[0]), 0, 63));
    state.AddValueBits(bitCursor, 6, std::clamp(std::abs(metrics.incrementFrames[2]), 0, 63));
    state.AddValueBits(bitCursor, 1, metrics.incrementFrames[0] < 0 ? 1 : 0);
    state.AddValueBits(bitCursor, 1, metrics.incrementFrames[2] < 0 ? 1 : 0);

    if (metrics.departed)
    {
        state.AddValueBits(bitCursor, 4, int(std::clamp<int64_t>(int64_t(GetCurrentFrame()) - metrics.departureFrame, 0, 15)));
        state.AddValueBits(bitCursor, 2, std::clamp(metrics.strainBackFrames, 0, 3));
        state.AddValueBits(bitCursor, 2, std::clamp(metrics.nutLandings, 0, 3));
        state.AddValueBits(bitCursor, 1, metrics.leaveFirstPerson ? 1 : 0);
    }
    else if (metrics.cUpNutNext)
    {
        state.AddValueBits(bitCursor, 1, 1);
        state.AddValueBits(bitCursor, 12, uint16_t(marioState->faceAngle[1]) >> 4);
    }

    return state;
}

bool Scattershot_BitfsScEnding::ValidateState()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    // A dying Mario is a failed lineage (MarioDeath.hpp): the death is never played out.
    if (MarioDeath::IsDying(*marioState))
        return false;

    // Near the platform, and not above where it could carry him.
    if (std::fabs(marioState->pos[0] - pyramid->oPosX) > SearchHalfExtent)
        return false;
    if (std::fabs(marioState->pos[2] - pyramid->oPosZ) > SearchHalfExtent)
        return false;
    if (marioState->pos[1] > pyramid->oPosY + 465.0f)
        return false;

    // And on the side of the platform the edge is on (edgeSide): the squish cancel is at
    // that edge, and a lineage that has run across the platform has nothing to come back to.
    {
        float edgeX, edgeZ, outX, outZ;
        EdgeDirections(edgeX, edgeZ, outX, outZ);
        if (outX * (marioState->pos[0] - pyramid->oPosX) + outZ * (marioState->pos[2] - pyramid->oPosZ) < _args.edgeSide)
            return false;
    }

    // The actions of the run, the approaches, the leave and the squish itself. Anything else
    // (the lava boost, a punch, the slide stopped on the stomach, first person) is a lineage
    // with no ending.
    switch (marioState->action)
    {
    case ACT_WALKING:
    case ACT_FINISH_TURNING_AROUND:
    case ACT_TURNING_AROUND:
    case ACT_BRAKING:
    case ACT_BRAKING_STOP:
    case ACT_DECELERATING:
    case ACT_IDLE:
    case ACT_FREEFALL:
    case ACT_FREEFALL_LAND:
    case ACT_FREEFALL_LAND_STOP:
    case ACT_DIVE:
    case ACT_DIVE_SLIDE:
    case ACT_FORWARD_ROLLOUT:
    case ACT_CROUCH_SLIDE:
    case ACT_SQUISHED: // the landing on the lava under the face: the squish cancel's own frame
        break;
    default:
        return false;
    }

    // Double turnaround (ideally should prevent this in movement choices)
    if (marioState->action == ACT_WALKING && marioState->forwardVel < 0)
        return false;

    // No pause outside the dive recover (the maintainer, 2026-10-13): START is the pause
    // buffer's, pressed on the dive's frame and on the menu's, both of which leave Mario on
    // the dive slide; no move draws it elsewhere, and a frame that did is refused here.
    if ((GetInputs(GetCurrentFrame() - 1).buttons & Buttons::START) && marioState->action != ACT_DIVE_SLIDE)
        return false;

    auto state = GetMetrics(GetCurrentFrame());
    if (!state.initialized)
        return false;

    // A ground action on the lava is the lava boost a frame later, invulnerable and over, so
    // the frame is kept only when the probe judged it (the normal within the probe's frames
    // of the target): the edge the run follows stands 4 to 30 units above the lava at the
    // tilts of the ending, under the 100 the game needs to leave the ground, so a step past
    // it is never a fall but a step onto the lava floor, still walking, and that frame is the
    // one place a squish cancel from this edge can be. Every other such frame is a dead end,
    // two thirds of the second run's table (43,784 of 66,013 rows, 2026-10-06). Airborne
    // over the lava he is a candidate throughout (Scattershot_BitfsDr has the plain rule).
    if (marioState->floorHeight == BitfsScEndingMetrics::LavaHeight && !(marioState->action & ACT_FLAG_AIR) && !state.probed)
        return false;

    // Conserve the adjusted remainder error exactly, on both axes, from the frame after the
    // hand-over on and through the departure, as the oscillation stage does
    // (Scattershot_BitfsDr::ValidateState): a tilt short of a full step snaps the normal to
    // the goal, and the target, which the squish cancel's frame must have exactly, is off
    // the lattice for good. Off the platform the steps toward flat are full on their own.
    if (int64_t(GetCurrentFrame()) - _args.initialFrame >= 2)
    {
        auto initialState = GetMetrics(_args.initialFrame + 1);
        if (state.adjustedRemainderError[0] != initialState.adjustedRemainderError[0])
            return false;
        if (state.adjustedRemainderError[2] != initialState.adjustedRemainderError[2])
            return false;
    }

    // The lattice pins the leave (the maintainer's example movies, 2026-10-06; ROADMAP 4.11):
    // off the platform both axes step toward flat together, so on the squish cancel's frame
    // each must have been the same number of steps further from flat than the target at the
    // leave, the fall's length. On the platform the run takes the squish axis one step toward
    // flat a frame and the run's axis one step away from it, and so does a strain back over
    // the platform in the air. Once the squish axis is nearer flat than the run's axis, or
    // nearer than the target, nothing brings it back: the lineage ends here instead of
    // filling the table (two thirds of the third run's rows were past that point). Without
    // a target there is no frame to pin, and any leave may be the one.
    if (_args.targetGiven)
    {
        const bool squishX = _args.squishEdgeX != 0;
        const int toFlatSquish = StepsToFlat(state, squishX ? 0 : 2);
        const int toFlatRun = StepsToFlat(state, squishX ? 2 : 0);
        if (toFlatSquish < 0 || toFlatSquish < toFlatRun)
            return false;
        // And the fall itself takes at least MinFallFrames, each a step toward flat: a leave
        // with fewer left on the squish axis cannot land on the target's frame, and on the
        // platform the count only falls (the fourth run's frontier arrived at the edge with 0
        // to 3 left).
        if (!state.departed && toFlatSquish < MinFallFrames)
            return false;
    }

    // A dive recover's stop (the maintainer, 2026-10-12): within the landing's reach of the
    // squish edge, where it is the approach; further inside, the flight that left the band
    // was a departure in the middle of the platform, with nothing to come back to. A landing
    // further inside is the boost's (the maintainer, 2026-11-30): it is kept on its first
    // frame, which still has the landing's speed for a stick to run on with, and refused on
    // the next if the stop has taken that speed.
    if (!state.departed && state.approach == BitfsScEndingMetrics::Approach::DIVE_RECOVER
        && state.phase == BitfsScEndingMetrics::Phase::EDGE
        && SquishEdgeDistance(marioState, pyramid) > DrLandingReach)
    {
        const auto last = GetMetrics(GetCurrentFrame() - 1);
        if (last.phase == BitfsScEndingMetrics::Phase::EDGE && last.marioAction == ACT_FREEFALL_LAND_STOP && last.fSpd != 0.0f)
            return false;
    }

    // Departed: over the squish edge (the maintainer, 2026-10-06: the squish spot is past the
    // far edge; a step onto the lava at the run's edge, or a dive leaving the band over the
    // platform, has no squish cancel to find), and the squish test has its window.
    if (state.departed && !state.leaveAtSquishEdge)
        return false;
    if (state.departed && int64_t(GetCurrentFrame()) - state.departureFrame > _args.probeWindow)
        return false;

    // After the departure a landing back on the platform ends the lineage, unless it is on a
    // NUT spot (the maintainer, 2026-11-22: a landing that is not a hover or a NUT spot is
    // refused). A landing starts the fall again from no vertical speed, and the tilt across
    // the squish edge does not last a second fall: landed states were two thirds of those
    // after the departure, and none was ever caught (ROADMAP 4.11). A hover, a frame in the
    // air with the pyramid his platform, is not a landing and is kept. A landing is kept on
    // its first frame only, and only where a neutral frame from it, played and reverted,
    // drops him with no step of his own (OnNutSpot). Its first frame is one he came to from
    // the air, or from another landing whose NUT spot dropped him on this frame, a chain:
    // such a frame takes a fall's 4 off his vertical speed, where a Mario who stays landed
    // has it set to 0.
    if (state.departed && state.onPlatform && !(marioState->action & ACT_FLAG_AIR))
    {
        const auto last = GetMetrics(GetCurrentFrame() - 1);
        const bool chained = marioState->vel[1] < 0.0f && marioState->vel[1] < last.ySpd;
        if (!(last.marioAction & ACT_FLAG_AIR) && !chained)
            return false;
        if (!OnNutSpot())
            return false;
    }

    // And not moving off the edge faster than a landing under the face allows (maxLeaveSpeed).
    if (state.departed && _args.maxLeaveSpeed > 0.0f)
    {
        float outX, outZ, alongX, alongZ;
        SquishDirections(outX, outZ, alongX, alongZ);
        if (outX * marioState->vel[0] + outZ * marioState->vel[2] > _args.maxLeaveSpeed)
            return false;
    }

    // After the departure, in the air: a fall that cannot be squished in time ends the lineage
    // (ROADMAP 4.27, 2026-11-24; the maintainer: as long as nothing is ruled out early).
    // Nearly every squish cancel comes on the last frame the side under the squish edge is
    // still steep, and most falls are a frame or two too late for it. This refuses those that
    // are too late even with every hover frame a fall can still have (FallInTime), about a
    // fifth of the states in the air. It refused nothing a squish cancel came through: each
    // of the 572 squish cancels of two runs carried whether a state on its way would have
    // been refused, and none would. With no hover frame allowed for, 23 of one run's 60
    // dive recover squish cancels would have been.
    if (state.departed && (marioState->action & ACT_FLAG_AIR) && !FallInTime(marioState, pyramid, state))
        return false;

    // On the platform: the time budget (the maintainer, 2026-10-11: compute the bound, allow a
    // little less). The tilt across the squish edge falls 0.01 a frame while Mario is on the
    // edge's half of the platform, the catch needs it at the catch face's, the least that
    // keeps the side steep, and the fall from the edge to the catch is FallFrames of it; what
    // is left is for reaching the edge. The frames that takes, at the least: the distance to
    // the edge at his position from the half's middle, or from him once he is on it, at his
    // speed or a walk-off's. A state that cannot make it is refused, BudgetSlack frames
    // allowed (the first runs' leaves came 16 frames late with the tilt spent, 2026-10-11).
    if (!state.departed)
    {
        const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
        const float across = _args.squishEdgeX != 0 ? pyramid->oTiltingPyramidNormalX : pyramid->oTiltingPyramidNormalZ;
        const float framesLeft = (std::fabs(across) - std::fabs(CatchAcross(BitfsScEndingMetrics::Face::Of(pyramid)))) / 0.01f - float(FallFrames);
        const float out = face.Out(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2]);
        const float distance = face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2]) - std::max(out, 0.0f);
        const float framesNeeded = std::max(distance, 0.0f) / std::max(marioState->forwardVel, WalkOffSpeed);
        if (framesNeeded > framesLeft + BudgetSlack)
            return false;
    }

    // Departed and not yet squished: beside the squish edge, where the untilting face's sweep
    // can still catch him (ROADMAP 4.11, 2026-10-10: the squish is the frame whose new edge
    // first covers his position at its start, and the maintainer's movies fall 0 to 6.5
    // outside the edge), and up the edge from the corner enough for the cancel: where the
    // shortest push lands him the top must still stand over 100 (LeastEdgeHeight), less
    // CornerSlack. Both by the face as the game places it. And when the next frame's face
    // squishes him here, the squish must be one the probe's pushes can cancel
    // (CatchPlacements): a pancake is the end of the lineage. A landing back on the
    // platform is judged above.
    if (state.departed && marioState->action != ACT_SQUISHED && !state.onPlatform)
    {
        // No further outside the edge than the sweep covers in the frames the window has
        // left (the edge's move over the next frame, read from the stepped normal), or than
        // SweepReach, whichever is less, plus the slack: a state the sweep cannot reach in
        // time only fills the table (2.5 million departed rows of a run the block cap ended,
        // 2026-10-11, all but one of them never caught).
        const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
        const auto next = BitfsScEndingMetrics::NextFace(pyramid);
        const float x = marioState->pos[0];
        const float z = marioState->pos[2];
        const float edge = face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, x, z);
        const float outside = face.Out(_args.squishEdgeX, _args.squishEdgeZ, x, z) - edge;
        const float sweep = next.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, x, z) - edge;
        const float framesLeft = float(_args.probeWindow - (int64_t(GetCurrentFrame()) - state.departureFrame));
        if (outside > std::min(SweepReach, sweep * framesLeft) + BitfsScEndingMetrics::CatchSlack)
            return false;

        // And the tilt across the edge still a step over the catch's: it flattens a step a frame
        // in the air, and a side no longer steep cancels nothing (the uscz crossing's falls
        // reached the catch's height at -0.10 to -0.12, 2026-10-11).
        const float across = _args.squishEdgeX != 0 ? pyramid->oTiltingPyramidNormalX : pyramid->oTiltingPyramidNormalZ;
        if (std::fabs(across) + 0.0005f < std::fabs(CatchAcross(BitfsScEndingMetrics::Face::Of(pyramid))) + 0.01f)
            return false;

        // When the next frame's face squishes him here, this is the catch, and the squish
        // must be one a push can cancel. A pancake is the end of the lineage, and so is a
        // dive fast enough to attack the bully, which leaves the squish with next to no
        // speed (BitfsScEndingMetrics::Attacks). A catch that can be cancelled is kept
        // here: the rule below asks where the rest of a fall can come to, and this fall
        // has no rest. Until 2026-12-05 that rule judged catches too, as if the fall still
        // had what is left of FallFrames ahead. For a catch that comes sooner, as a dive
        // up the edge's does, it then looked further along the edge than the catch is.
        const BitfsScEndingMetrics::PushRange pushes = Pushes(marioState);
        std::array<BitfsScEndingMetrics::Placement, BitfsScEndingMetrics::MaxPlacements> placements;
        const int catchCount = BitfsScEndingMetrics::CatchPlacements(next, _args.squishEdgeX, _args.squishEdgeZ, x, marioState->pos[1], z, pushes, placements);
        if (catchCount >= 0)
            return catchCount > 0 && !BitfsScEndingMetrics::Attacks(marioState->action, marioState->forwardVel);

        // And able to reach the catch's window along the edge: somewhere in what he can still
        // reach along it in the frames the fall has left (ReachAlongEdge: his forward speed's
        // drift, the strain across and along his facing, a dive in the air), the edge on the
        // face the fall ends on must stand in the window of heights, from LeastEdgeHeight
        // less CornerSlack to SquishSpace plus the depth two sweeps lower the side. The
        // edge's height is linear along it, so the two ends of his reach bound it (the
        // 50,000-shot run of 2026-10-11 caught 1,105 states, all near the corner where the
        // edge stands 128 at the catch, 405 squished to a pancake, none cancelled; the three
        // squish cancels had left at 278 along the edge and drifted to 206). Until 2026-11-20
        // the rule carried him along the edge by his velocity alone, which at a step off is
        // the walk's, about a unit a frame: it refused the maintainer's fourth example at
        // its leave, where the edge stands 20 under the window and the fall moves him 54 units
        // up it (ROADMAP 4.11). The face is the one expected when the fall's frames are up,
        // not the latest the cancel allows: a brake's leave comes with the tilt nearly spent,
        // so for it the two are the same, but a dive recover's landing leaves with 0.06 more
        // across, where the latest face put the edge 20 lower than it stands at the catch
        // and refused every one of its leaves (194 of 243, 2026-10-13).
        const float fallLeft = std::max(0.0f, float(FallFrames) - float(int64_t(GetCurrentFrame()) - state.departureFrame));
        float alongLow, alongHigh;
        ReachAlongEdge(marioState, pyramid, fallLeft, alongLow, alongHigh);
        const auto catchFace = ExpectedCatchFace(x, z, face, fallLeft);
        float edgeX, edgeZ;
        EdgePoint(catchFace, alongLow, edgeX, edgeZ);
        const float heightLow = catchFace.TopHeight(edgeX, edgeZ) - BitfsScEndingMetrics::LavaHeight;
        EdgePoint(catchFace, alongHigh, edgeX, edgeZ);
        const float heightHigh = catchFace.TopHeight(edgeX, edgeZ) - BitfsScEndingMetrics::LavaHeight;
        if (std::max(heightLow, heightHigh) < LeastEdgeHeight(catchFace, pushes) - CornerSlack
            || std::min(heightLow, heightHigh) > BitfsScEndingMetrics::SquishSpace + SweepDepthSlack)
            return false;
    }

    return true;
}

float Scattershot_BitfsScEnding::GetStateFitness()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    auto state = GetMetrics(GetCurrentFrame());
    if (!state.initialized)
        return -std::numeric_limits<float>::infinity();

    switch (state.phase)
    {
    case BitfsScEndingMetrics::Phase::SWING:
        return marioState->forwardVel;

    case BitfsScEndingMetrics::Phase::DIVE:
    case BitfsScEndingMetrics::Phase::BRAKE:
    case BitfsScEndingMetrics::Phase::EDGE:
    case BitfsScEndingMetrics::Phase::AIR:
    default:
        // Once anything decelerates, speed is no measure (the maintainer, 2026-10-10): the
        // fastest leaves land past the face, where the example's walk off at 5 to 8 lands
        // under its edge. Time instead, the earlier the better, and the validation rules do
        // the pruning (the steps to the target that stood here until then, with the lattice
        // pin for target mode, are among them).
        return -float(GetCurrentFrame());
    }
}

std::string Scattershot_BitfsScEnding::GetCsvLabels()
{
    return std::string("MarioX,MarioY,MarioZ,MarioFYaw,MarioFSpd,MarioXVel,MarioZVel,MarioXzSpd,MarioXzYaw,MarioAction,PlatNormX,PlatNormY,PlatNormZ,Phase,Approach,StepsX,StepsZ,Departed,SquishCancel,MarioYVel,ProbeAction,ProbeSpeed,ProbeHeight,SquishEdgeDist,Catch,LeaveAction,Boosted,CeilingStop,Move");
}

bool Scattershot_BitfsScEnding::ForceAddToCsv()
{
    // The departure, the frames the next frame's face squishes him on, the squish cancels,
    // and a dive recover's slide, rollout and landing stop (the maintainer, 2026-10-13: every
    // landing that validates, not one in ten, and the recover itself in the viewer): what a
    // run's leaves and recoveries are read by. Every departed frame was 2.5 million rows of
    // a run the block cap ended (2026-10-11); the sampled rows keep the rest. A crouch
    // slide's first frame is forced as the dive's slide is. And every row after a boost
    // (the maintainer, 2026-12-01: the new moves are to show in the CSV): the run on from
    // its landing, the brake, the crouch slide, the second dive recover and whatever
    // they come to. A boost's own dive, rollout and landing are rows of the dive's phase
    // and a dive recover's landing, forced already. And the last frame before the C-up NUT
    // spot trick's fall, which is the row of a press the C-up move kept.
    const auto state = GetMetrics(GetCurrentFrame());
    if (state.boosted || state.cUpNutNext)
        return true;
    if (state.departed)
        return int64_t(GetCurrentFrame()) == state.departureFrame || state.catchPlacements >= 0 || state.squishCancel;
    if (state.phase == BitfsScEndingMetrics::Phase::DIVE || state.marioAction == ACT_CROUCH_SLIDE)
        return true;
    return state.phase == BitfsScEndingMetrics::Phase::EDGE && state.approach == BitfsScEndingMetrics::Approach::DIVE_RECOVER
        && GetMetrics(GetCurrentFrame() - 1).phase == BitfsScEndingMetrics::Phase::DIVE;
}

std::string Scattershot_BitfsScEnding::GetCsvRow()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    auto state = GetMetrics(GetCurrentFrame());

    // The action in hex with its name, the phase and approach by name and the flags as true
    // or false, as the viewer shows them: a categorical column is text where text makes
    // sense (the maintainer, 2026-10-06).
    char line[620];
    snprintf(line, sizeof(line), "%f,%f,%f,%d,%f,%f,%f,%f,%d,0x%08X (%s),%f,%f,%f,%s,%s,%d,%d,%s,%s,%f,0x%08X (%s),%f,%f,%f,%d,0x%08X (%s),%s,%s,%s",
        marioState->pos[0],
        marioState->pos[1],
        marioState->pos[2],
        marioState->faceAngle[1],
        marioState->forwardVel,
        // His velocity over the ground: its x and z, then its speed and its direction
        // (MarioXzVelocity.hpp). The viewer draws its arrows from the last two.
        marioState->vel[0],
        marioState->vel[2],
        MarioXzVelocity::Speed(*marioState),
        MarioXzVelocity::Yaw(*marioState),
        unsigned(marioState->action),
        Sm64ActionName(marioState->action),
        pyramid->oTiltingPyramidNormalX,
        pyramid->oTiltingPyramidNormalY,
        pyramid->oTiltingPyramidNormalZ,
        BitfsScEndingMetrics::PhaseName(state.phase),
        BitfsScEndingMetrics::ApproachName(state.approach, state.boosted),
        state.incrementFrames[0],
        state.incrementFrames[2],
        state.departed ? "true" : "false",
        state.squishCancel ? "true" : "false",
        marioState->vel[1],
        // The probe's recorded placement on a probed frame (the one that succeeded, else the one
        // whose knockback took, else the fastest), zeros where the probe did not run: what the
        // bully made of Mario a frame on, for reading a run's squish frames.
        state.probed ? unsigned(state.probeAction) : 0u,
        state.probed ? Sm64ActionName(state.probeAction) : "-",
        state.probed ? state.probeSpeed : 0.0f,
        state.probed ? state.probeHeight : 0.0f,
        // Mario's distance inside the squish edge (negative outside it), and the catch: -2
        // not looked at, -1 no squish next frame, 0 a pancake, else the pushes that cancel it.
        SquishEdgeDistance(marioState, pyramid),
        state.catchPlacements,
        // The action Mario left the platform from, on the departed rows: a rollout flying off
        // the edge and a walk off a landing stop are both the dive recover's, and read apart here.
        state.departed ? unsigned(state.leaveAction) : 0u,
        state.departed ? Sm64ActionName(state.leaveAction) : "-",
        // Whether the run carries a dive recover's speed (the boost).
        state.boosted ? "true" : "false",
        // Whether his fall ended in a ceiling stop: a side face stopped him at the squish
        // edge and he has no speed on this frame. On a squish cancel's row it tells the
        // squish cancels with no speed from those that kept theirs.
        state.ceilingStop ? "true" : "false",
        // The move that made this row.
        AppliedMove());

    return std::string(line);
}

bool Scattershot_BitfsScEnding::IsSolution()
{
    const auto& state = GetMetrics(GetCurrentFrame());
    return state.initialized && state.squishCancel;
}

BitfsScEndingSolution Scattershot_BitfsScEnding::GetSolutionState()
{
    const auto& state = GetMetrics(GetCurrentFrame());

    auto solution = BitfsScEndingSolution();
    solution.fSpd = state.fSpd;
    solution.pyraNormX = state.pyraNormX;
    solution.pyraNormY = state.pyraNormY;
    solution.pyraNormZ = state.pyraNormZ;
    solution.xzSum = state.xzSum;
    solution.approach = int(state.approach);
    solution.boosted = state.boosted ? 1 : 0;
    solution.leaveAction = state.leaveAction;
    solution.leaveSpeed = state.leaveSpeed;
    solution.leaveYaw = state.leaveYaw;
    solution.leaveFirstPerson = state.leaveFirstPerson ? 1 : 0;
    solution.quickturn = state.quickturn ? 1 : 0;
    solution.leaveEdgeDistance = state.leaveEdgeDistance;
    solution.strainBackFrames = state.strainBackFrames;
    solution.nutLandings = state.nutLandings;
    solution.departureFrame = state.departureFrame;
    solution.squishFrame = state.frame;
    solution.probeIndex = state.probeIndex;
    solution.probeDx = state.probeDx;
    solution.probeDz = state.probeDz;
    solution.probeSpeed = state.probeSpeed;
    solution.probeHeight = state.probeHeight;
    solution.probeNormalX = state.probeNormalX;
    solution.probeNormalZ = state.probeNormalZ;

    // Mario on this frame, the frame before the squish, as the game has him and in the squish
    // edge's own terms. Along the edge, away from the target corner is against the outward
    // side of the edge the run followed; the facing is counted from straight off the squish
    // edge, positive turned that way.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    float runX, runZ, runOutX, runOutZ;
    EdgeDirections(runX, runZ, runOutX, runOutZ);
    const int16_t offYaw = SquishEdgeYaw();
    const int16_t awayYaw = atan2s(-runOutZ, -runOutX);
    const int facing = int(int16_t(marioState->faceAngle[1] - offYaw));
    solution.marioX = marioState->pos[0];
    solution.marioY = marioState->pos[1];
    solution.marioZ = marioState->pos[2];
    solution.faceYaw = marioState->faceAngle[1];
    solution.ySpeed = marioState->vel[1];
    solution.squishAction = marioState->action;
    solution.xSpeed = marioState->vel[0];
    solution.zSpeed = marioState->vel[2];
    solution.xzSpeed = MarioXzVelocity::Speed(*marioState);
    solution.xzYaw = MarioXzVelocity::Yaw(*marioState);
    solution.edgeAlong = -runOutX * (marioState->pos[0] - pyramid->oPosX) - runOutZ * (marioState->pos[2] - pyramid->oPosZ);
    solution.edgeOutside = -SquishEdgeDistance(marioState, pyramid);
    solution.heightAboveLava = marioState->pos[1] - BitfsScEndingMetrics::LavaHeight;
    solution.edgeFacing = int16_t(int16_t(awayYaw - offYaw) < 0 ? -facing : facing);
    // The tilt to spare: the squish is on the next frame's face, and the side under the
    // squish edge loses its steepness a step at a time after it.
    solution.framesToSpare = BitfsScEndingMetrics::SteepFramesAfter(BitfsScEndingMetrics::NextFace(pyramid), _args.squishEdgeX, _args.squishEdgeZ);
    solution.ceilingStop = state.ceilingStop ? 1 : 0;

    // The track platform on this frame, where the resource has one (a corner run without it
    // has an empty slot), and whether Mario touched it after its activation, where the
    // resource keeps a record of his contacts (BitFsObjects.hpp). The record is the
    // platform's index at his last contact. It is read here, for the frames up to this
    // one, and the probe read it after the squish's own frame, under the push that cancels
    // the squish. The index only grows, so the later of the two decides.
    const Object& trackPlatform = static_cast<const Object*>(ReadState("gObjectPool"))[BitFsTrackPlatformSlot];
    if (trackPlatform.activeFlags != 0)
        solution.trackPlatformIndex = BitFsTrackPlatformIndex(trackPlatform);
    if (_args.trackPlatformContacts)
    {
        const int32_t lastContact = std::max(*static_cast<const int32_t*>(ReadState("trackPlatformContactIndex")), state.probeTrackPlatformContact);
        solution.trackPlatformContact = lastContact >= BitFsTrackPlatformContactFrom ? 1 : 0;
    }

    return solution;
}

Object* Scattershot_BitfsScEnding::Pyramid()
{
    Object* objectPool = (Object*)(ReadState("gObjectPool"));
    return &objectPool[_args.platform];
}

const char* Scattershot_BitfsScEnding::AppliedMove()
{
    // Each move by its enumerator's name. A step has one of them set.
    static constexpr std::pair<CustomMoves, const char*> Names[] =
    {
        { CustomMoves::NO_SCRIPT, "NO_SCRIPT" }, { CustomMoves::RUN_RANDOM, "RUN_RANDOM" }, { CustomMoves::RUN_DOWNHILL_MIN, "RUN_DOWNHILL_MIN" },
        { CustomMoves::RUN_DOWNHILL, "RUN_DOWNHILL" }, { CustomMoves::TURN_UPHILL, "TURN_UPHILL" }, { CustomMoves::RUN_TO_EDGE, "RUN_TO_EDGE" },
        { CustomMoves::SNAKE, "SNAKE" },
        { CustomMoves::DIVE, "DIVE" }, { CustomMoves::ROLLOUT, "ROLLOUT" }, { CustomMoves::LANDING, "LANDING" },
        { CustomMoves::SECOND_DIVE, "SECOND_DIVE" }, { CustomMoves::BOOST_DIVE, "BOOST_DIVE" }, { CustomMoves::DIVE_SLIDE, "DIVE_SLIDE" },
        { CustomMoves::SLIDE, "SLIDE" }, { CustomMoves::CROUCH_SLIDE, "CROUCH_SLIDE" }, { CustomMoves::HOLD_BACK, "HOLD_BACK" },
        { CustomMoves::RELEASE, "RELEASE" }, { CustomMoves::WALK_OFF, "WALK_OFF" }, { CustomMoves::LEAVE_ALONG, "LEAVE_ALONG" },
        { CustomMoves::LEAVE_SLOW, "LEAVE_SLOW" }, { CustomMoves::PUNCH_CANCEL, "PUNCH_CANCEL" }, { CustomMoves::PARALLEL, "PARALLEL" },
        { CustomMoves::RUN_OFF, "RUN_OFF" },
        { CustomMoves::QUICKTURN, "QUICKTURN" }, { CustomMoves::CUP_DECEL, "CUP_DECEL" }, { CustomMoves::WAIT, "WAIT" },
        { CustomMoves::WAIT_FOR_TILT, "WAIT_FOR_TILT" }, { CustomMoves::STRAIN_BACK, "STRAIN_BACK" }, { CustomMoves::AIR_DIVE, "AIR_DIVE" },
        { CustomMoves::NUT_STOP, "NUT_STOP" }, { CustomMoves::NUT_LAND, "NUT_LAND" }, { CustomMoves::FALL_TO_CATCH, "FALL_TO_CATCH" }
    };
    for (const auto& name : Names)
    {
        if (CheckMovementOptions(name.first))
            return name.second;
    }
    return "-";
}

void Scattershot_BitfsScEnding::EdgeDirections(float& edgeX, float& edgeZ, float& outX, float& outZ) const
{
    // Along the edge in the run's direction, and off it away from the platform: the edge
    // lies on the side whose sign the oscillation corner and the target corner share.
    edgeX = gSineTable[uint16_t(_roughTargetAngle) >> 4];
    edgeZ = gCosineTable[uint16_t(_roughTargetAngle) >> 4];
    if (BitfsScEndingMetrics::CornerSignZ(_args.oscQuadrant) == BitfsScEndingMetrics::CornerSignZ(_args.targetQuadrant))
    {
        outX = 0.0f;
        outZ = float(BitfsScEndingMetrics::CornerSignZ(_args.oscQuadrant));
    }
    else
    {
        outX = float(BitfsScEndingMetrics::CornerSignX(_args.oscQuadrant));
        outZ = 0.0f;
    }
}

void Scattershot_BitfsScEnding::SquishDirections(float& outX, float& outZ, float& alongX, float& alongZ) const
{
    // Off the squish edge, away from the platform, and along it (either way).
    outX = float(_args.squishEdgeX);
    outZ = float(_args.squishEdgeZ);
    alongX = -outZ;
    alongZ = outX;
}

int16_t Scattershot_BitfsScEnding::SquishEdgeYaw() const
{
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);
    return atan2s(outZ, outX);
}

float Scattershot_BitfsScEnding::SquishEdgeDistance(float x, float z, const BitfsScEndingMetrics::Face& face) const
{
    return face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, x, z) - face.Out(_args.squishEdgeX, _args.squishEdgeZ, x, z);
}

float Scattershot_BitfsScEnding::SquishEdgeDistance(const MarioState* marioState, const Object* pyramid) const
{
    return SquishEdgeDistance(marioState->pos[0], marioState->pos[2], BitfsScEndingMetrics::Face::Of(pyramid));
}

BitfsScEndingMetrics::PushRange Scattershot_BitfsScEnding::Pushes(const MarioState* marioState) const
{
    // The bully's radii from the object when there is one; a small bully's 73 and 63 else.
    return BitfsScEndingMetrics::PushRange::Of((Object*)(ReadState("gObjectPool")), _args.bully, marioState->marioObj);
}

float Scattershot_BitfsScEnding::LeastEdgeHeight(const BitfsScEndingMetrics::Face& face, const BitfsScEndingMetrics::PushRange& pushes) const
{
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);
    return BitfsScEndingMetrics::LeaveGroundHeight + std::fabs(face.Rise(alongX, alongZ)) * pushes.shortest;
}

void Scattershot_BitfsScEnding::EdgePoint(const BitfsScEndingMetrics::Face& face, float along, float& x, float& z) const
{
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);
    x = face.homeX + alongX * along;
    z = face.homeZ + alongZ * along;
    const float edgeOut = face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, x, z);
    x += outX * edgeOut;
    z += outZ * edgeOut;
}

void Scattershot_BitfsScEnding::AimPoint(const BitfsScEndingMetrics::Face& face, const BitfsScEndingMetrics::PushRange& pushes, float& x, float& z, float fraction) const
{
    // The edge's height is linear along it: read at two points, then the coordinate where it
    // is the fraction asked for of the catch's window, from its low end, kept within ten
    // units of the edge's ends.
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);
    float x0, z0, x1, z1;
    EdgePoint(face, 0.0f, x0, z0);
    EdgePoint(face, 100.0f, x1, z1);
    const float height0 = face.TopHeight(x0, z0) - BitfsScEndingMetrics::LavaHeight;
    const float height1 = face.TopHeight(x1, z1) - BitfsScEndingMetrics::LavaHeight;
    const float least = LeastEdgeHeight(face, pushes);
    const float wanted = least + fraction * (BitfsScEndingMetrics::SquishSpace - least);
    float along = 0.0f;
    if (height1 != height0)
        along = (wanted - height0) / (height1 - height0) * 100.0f;
    const float endForward = face.CornerAlong(_args.squishEdgeX, _args.squishEdgeZ, alongX, alongZ);
    const float endBack = -face.CornerAlong(_args.squishEdgeX, _args.squishEdgeZ, -alongX, -alongZ);
    along = std::clamp(along, endBack + 10.0f, endForward - 10.0f);
    EdgePoint(face, along, x, z);
}

void Scattershot_BitfsScEnding::ReachAlongEdge(const MarioState* marioState, const Object* pyramid, float frames, float& low, float& high) const
{
    // The air's controls, as update_air_without_turn applies them: the forward speed moves
    // him along his facing, and a stick changes it by up to ForwardStrain a frame, less the
    // drag, so over the frames that part of his reach grows with their triangle number; a
    // stick across his facing moves him SidewaysStrain a frame, at once and not kept, of
    // which the share along the edge is his facing's share across it; and B on a fall adds
    // the dive's speed along his facing. Each bound is the most the control can do, so the
    // range holds every position he can come to.
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);
    const uint16_t yaw = uint16_t(marioState->faceAngle[1]) >> 4;
    const float facingAlong = alongX * gSineTable[yaw] + alongZ * gCosineTable[yaw];
    const float facingOut = outX * gSineTable[yaw] + outZ * gCosineTable[yaw];
    const float position = alongX * (marioState->pos[0] - pyramid->oPosX) + alongZ * (marioState->pos[2] - pyramid->oPosZ);
    const float drift = marioState->forwardVel * facingAlong * frames;
    const float strain = SidewaysStrain * std::fabs(facingOut) * frames
        + (ForwardStrain + AirDrag) * std::fabs(facingAlong) * frames * (frames + 1.0f) / 2.0f;
    const float dive = marioState->action == ACT_FREEFALL ? AirDiveSpeed * facingAlong * frames : 0.0f;
    low = position + drift - strain + std::min(dive, 0.0f);
    high = position + drift + strain + std::max(dive, 0.0f);
}

float Scattershot_BitfsScEnding::CatchAcross(const BitfsScEndingMetrics::Face& face) const
{
    float nx = face.nx;
    const float ny = face.ny;
    float nz = face.nz;
    if (_args.targetGiven)
        return _args.squishEdgeX != 0 ? _args.targetNx : _args.targetNz;

    // The component across the squish edge, a step at a time toward flat while the side
    // stays steep (the first runs of 2026-10-11 left with it spent, at 0.0 to -0.1, where
    // the edge no longer sweeps and no catch comes).
    float& across = _args.squishEdgeX != 0 ? nx : nz;
    const float sign = across < 0.0f ? -1.0f : 1.0f;
    float magnitude = std::fabs(across);
    while (magnitude > 0.01f)
    {
        across = sign * (magnitude - 0.01f);
        if (BitfsScEndingMetrics::Face::Of(nx, ny, nz, face.homeX, face.homeY, face.homeZ).SideNormalY(_args.squishEdgeX, _args.squishEdgeZ)
            <= BitfsScEndingMetrics::SteepCeiling - BitfsScEndingMetrics::SteepSlack)
            break;
        magnitude -= 0.01f;
    }
    return sign * magnitude;
}

bool Scattershot_BitfsScEnding::FallInTime(const MarioState* marioState, const Object* pyramid, const BitfsScEndingMetrics::CustomScriptStatus& state) const
{
    // The frames free fall takes to the height a squish cancel needs (apply_gravity: 4 more a
    // frame, 75 at the most); the squish is the frame after.
    const float catchHeight = BitfsScEndingMetrics::LavaHeight + BitfsScEndingMetrics::SquishSpace + BitfsScEndingMetrics::CatchSlack + SweepDepthSlack
        - (BitfsScEndingMetrics::FloorReach - BitfsScEndingMetrics::CatchSlack);
    float y = marioState->pos[1];
    float ySpeed = marioState->vel[1];
    int frames = 0;
    while (y > catchHeight && frames < 64)
    {
        y += ySpeed;
        ySpeed = std::max(ySpeed - 4.0f, -75.0f);
        frames++;
    }
    const int steps = frames + 1;

    // The hover frames still to come: MaxHoverFrames less those this fall has had. After a
    // landing on a NUT spot the count begins again: the fall goes on from the top's height.
    const int hovers = state.nutLandings > 0 ? MaxHoverFrames : std::max(0, MaxHoverFrames - state.strainBackFrames);
    const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
    return BitfsScEndingMetrics::SideSteepAfter(face, _args.squishEdgeX, _args.squishEdgeZ, steps, std::min(hovers, steps))
        || BitfsScEndingMetrics::SideSteepAfter(face, _args.squishEdgeX, _args.squishEdgeZ, steps + 1, std::min(hovers + 2, steps + 1));
}

BitfsScEndingMetrics::Face Scattershot_BitfsScEnding::CatchFace(const BitfsScEndingMetrics::Face& face) const
{
    float nx = face.nx;
    float nz = face.nz;
    (_args.squishEdgeX != 0 ? nx : nz) = CatchAcross(face);
    if (_args.targetGiven)
        (_args.squishEdgeX != 0 ? nz : nx) = _args.squishEdgeX != 0 ? _args.targetNz : _args.targetNx;
    return BitfsScEndingMetrics::Face::Of(nx, face.ny, nz, face.homeX, face.homeY, face.homeZ);
}

float Scattershot_BitfsScEnding::FramesToCatch(float edgeDistance, float forwardVel) const
{
    return std::max(edgeDistance, 0.0f) / std::max(forwardVel, WalkOffSpeed) + float(LeaveFrames) + float(FallFrames);
}

BitfsScEndingMetrics::Face Scattershot_BitfsScEnding::ExpectedCatchFace(float x, float z, const BitfsScEndingMetrics::Face& face, float framesToCatch, float flightFrames) const
{
    if (_args.targetGiven)
        return CatchFace(face);
    float nx = face.nx;
    float nz = face.nz;
    float& across = _args.squishEdgeX != 0 ? nx : nz;
    float& along = _args.squishEdgeX != 0 ? nz : nx;
    const float frames = std::floor(framesToCatch);
    const float latest = CatchAcross(face);
    const float sign = across < 0.0f ? -1.0f : 1.0f;
    across = sign * std::max(std::fabs(across) - 0.01f * frames, std::fabs(latest));

    // The run's axis: on the platform the normal approaches the goal Mario's position sets
    // (the game's (dx, 500, dz) normalized, dx and dz his offset from the home) by 0.01 a
    // frame, and off it the goal is flat. The frames on the platform are all but the
    // fall's and those a dive recover still ahead flies above the band (flightFrames);
    // the goal is read from where he is now, close enough to where the aim is drawn
    // (0.54 at the dive, 0.43 at the landing; the normal reaches neither).
    auto approach = [](float value, float goal, float steps)
    {
        const float move = std::min(std::fabs(goal - value), 0.01f * steps);
        return value + (goal > value ? move : -move);
    };
    const float airFrames = std::min(frames, float(FallFrames) + flightFrames);
    const float dx = x - face.homeX;
    const float dz = z - face.homeZ;
    const float goal = (_args.squishEdgeX != 0 ? dz : dx) / std::sqrt(dx * dx + 500.0f * 500.0f + dz * dz);
    along = approach(along, goal, frames - airFrames);
    along = approach(along, 0.0f, airFrames);
    return BitfsScEndingMetrics::Face::Of(nx, face.ny, nz, face.homeX, face.homeY, face.homeZ);
}

BitfsScEndingMetrics::Face Scattershot_BitfsScEnding::ExpectedCatchFace(const MarioState* marioState, const Object* pyramid, float flightFrames) const
{
    const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
    return ExpectedCatchFace(marioState->pos[0], marioState->pos[2], face,
        FramesToCatch(SquishEdgeDistance(marioState->pos[0], marioState->pos[2], face), marioState->forwardVel), flightFrames);
}

int Scattershot_BitfsScEnding::StepsToFlat(const BitfsScEndingMetrics::CustomScriptStatus& state, int axis) const
{
    // The metric counts steps to the target with the sign of target minus normal; toward flat
    // is toward zero, so the count is read against the target's sign (the hand-over's normal
    // when no target is given).
    const float target = axis == 0 ? state.targetNx : state.targetNz;
    return (target < 0.0f ? 1 : -1) * state.incrementFrames[axis];
}

void Scattershot_BitfsScEnding::PyramidGoal(const MarioState* marioState, const Object* pyramid, float& goalX, float& goalZ)
{
    // The normal the pyramid tilts toward while Mario stands where he is, as
    // bhv_tilting_inverted_pyramid_loop computes it: his direction from the pyramid's home
    // while he is on it, flat when he is not.
    if (marioState->marioObj->platform != pyramid)
    {
        goalX = 0.0f;
        goalZ = 0.0f;
        return;
    }
    float dx = marioState->pos[0] - pyramid->oPosX;
    float dy = 500.0f;
    float dz = marioState->pos[2] - pyramid->oPosZ;
    float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    d = float(1.0 / d);
    goalX = dx * d;
    goalZ = dz * d;
}

bool Scattershot_BitfsScEnding::Steps(const MarioState* marioState, const Object* pyramid)
{
    float goalX, goalZ;
    PyramidGoal(marioState, pyramid, goalX, goalZ);

    // approach_by_increment(goal, src, 0.01f) moves src the whole increment only when the goal
    // is at least that far away on that side; otherwise src becomes the goal.
    auto fullStep = [](float goal, float normal)
    {
        bool up = normal <= goal && !(goal - normal < 0.01f);
        bool down = normal > goal && !(goal - normal > -0.01f);
        return up || down;
    };
    return fullStep(goalX, pyramid->oTiltingPyramidNormalX) && fullStep(goalZ, pyramid->oTiltingPyramidNormalZ);
}

bool Scattershot_BitfsScEnding::StepInputs(Inputs inputs)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    return ModifyAdhoc([&]()
        {
            AdvanceFrameWrite(inputs);
            return Steps(marioState, pyramid);
        }).executed;
}

bool Scattershot_BitfsScEnding::StepFrame(int16_t intendedYaw, float intendedMag, uint16_t buttons, Rotation bias)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));

    auto stick = Inputs::GetClosestInputByYawExact(intendedYaw, intendedMag, camera->yaw, bias);
    if (StepInputs(Inputs(buttons, stick.first, stick.second)))
        return true;

    // The variants: the yaw a step of 16 HAU at a time to either side, the nearer first and
    // the side to start on drawn, so two pellets in the same state do not always resolve the
    // same way.
    int first = GetTempRng() % 2 == 0 ? 1 : -1;
    for (int k = 1; k <= 8; k++)
    {
        for (int side : { first, -first })
        {
            stick = Inputs::GetClosestInputByYawHau(int16_t(intendedYaw + side * k * 256), intendedMag, camera->yaw);
            if (StepInputs(Inputs(buttons, stick.first, stick.second)))
                return true;
        }
    }

    // A released stick brakes from 16 speed, and keeps braking below it.
    bool brakes = marioState->action == ACT_BRAKING ? marioState->forwardVel > 5.0f : marioState->action == ACT_WALKING && marioState->forwardVel >= 16.0f;
    return brakes && StepInputs(Inputs(buttons, 0, 0));
}

bool Scattershot_BitfsScEnding::RunDownhill_1f(bool min)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    bool stepped = false;
    ModifyAdhoc([&]()
        {
            if (marioState->action != ACT_TURNING_AROUND && marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
                return true;

            auto status = Test<GetMinimumDownhillWalkingAngle>(_roughTargetAngle, marioState->faceAngle[1]);
            if (!status.asserted)
                return true;

            int16_t intendedYaw;
            int16_t minAngle = marioState->action == ACT_TURNING_AROUND ? status.angleFacingAnalogBack : status.angleFacing;
            if (min)
                intendedYaw = minAngle;
            else
            {
                // A deviation of up to 45 degrees from the minimum angle, toward the floor's
                // downhill or toward the target and no further than it (Scattershot_BitfsDr).
                int16_t toFloor = ScriptMath::Sign(int16_t(status.floorAngle - minAngle));
                int16_t toTarget = int16_t(_roughTargetAngle - minAngle);
                if (marioState->action == ACT_TURNING_AROUND || GetTempRng() % 2 == 0)
                    intendedYaw = int16_t(minAngle + toFloor * int16_t(GetTempRng() % 8192));
                else
                    intendedYaw = int16_t(minAngle + ScriptMath::Sign(toTarget) * std::min(std::abs(int(toTarget)), int(GetTempRng() % 8192)));
            }

            stepped = StepFrame(intendedYaw, 32, 0, status.downhillRotation);
            return stepped;
        });

    return stepped && (marioState->action == ACT_FINISH_TURNING_AROUND || marioState->action == ACT_WALKING);
}

bool Scattershot_BitfsScEnding::TurnUphill_1f()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    bool stepped = false;
    ModifyAdhoc([&]()
        {
            if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
                return true;

            auto status = Test<GetMinimumDownhillWalkingAngle>(0);
            if (!status.asserted)
                return true;

            int16_t uphillAngle = status.floorAngle + 0x8000;

            // Toward uphill by 2048 at most
            int16_t intendedYaw = uphillAngle;
            if (abs(int16_t(uphillAngle - marioState->faceAngle[1])) >= 16384)
                intendedYaw = marioState->faceAngle[1] + 2048 * ScriptMath::Sign(int16_t(uphillAngle - marioState->faceAngle[1]));

            stepped = StepFrame(intendedYaw, 32);
            return stepped;
        });

    return stepped && (marioState->action == ACT_FINISH_TURNING_AROUND || marioState->action == ACT_WALKING);
}

bool Scattershot_BitfsScEnding::RunRandom()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
        return false;

    // The run's exploration: a full stick within 90 degrees of the facing, so the run bends
    // but never turns around or slows (the brake is its own move, offered near the edge; a
    // random magnitude here bled the speed the approach needs, 2026-10-11).
    int16_t intendedYaw = int16_t(marioState->faceAngle[1] + int(GetTempRng() % 32769) - 16384);
    const bool stepped = StepFrame(intendedYaw, 32.0f);
    return stepped && (marioState->action == ACT_FINISH_TURNING_AROUND || marioState->action == ACT_WALKING);
}

bool Scattershot_BitfsScEnding::RunToEdge()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    // From a run, or from a landing stop on its first frame, where the landing's speed is
    // still there and a stick turns the stop into a run at that speed (the boost).
    const bool landed = marioState->action == ACT_FREEFALL_LAND_STOP && marioState->forwardVel != 0.0f;
    if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING && !landed)
        return false;

    // A full stick toward the aim on the squish edge, within 15 degrees either way, held for
    // one to six frames: the run turns at the walking rate, 2048 a frame, so a turn of 70
    // degrees from the hand-over's heading is seven frames of the same stick, which one-frame
    // draws almost never string together (the fifth run's fast rows all still faced the run's
    // edge's side).
    //
    // The aim is where the edge will stand in the catch's window of heights, up the edge from
    // the corner (AimPoint; ROADMAP 4.11, 2026-10-11), and the window moves: while Mario is
    // on the platform the edge sinks at its corner end, so the window lies nearer the corner
    // the sooner the catch comes. Half the draws take the face of the latest catch the
    // cancel allows and the window's middle, as every draw did until 2026-11-23. The other
    // half take the face the catch is expected on if he goes there now, and a spot drawn
    // across its window: a run that can be there sooner than the last frame is then aimed
    // where the edge is in the window when it arrives. On the +x edge from the dr stage's
    // hand-overs the stage came to 1,000 squish cancels in 77,000 and 98,000 shots with
    // this, against 184,000 and 206,000 without; on the committed +z edge it made no
    // difference that five runs could show (ROADMAP 4.27).
    Object* pyramid = Pyramid();
    float aimX, aimZ;
    if (GetTempRng() % 2 == 0)
        AimPoint(ExpectedCatchFace(marioState, pyramid), Pushes(marioState), aimX, aimZ, float(GetTempRng() % 101) / 100.0f);
    else
        AimPoint(CatchFace(BitfsScEndingMetrics::Face::Of(pyramid)), Pushes(marioState), aimX, aimZ);
    const int16_t aimYaw = atan2s(aimZ - marioState->pos[2], aimX - marioState->pos[0]);
    const int16_t intendedYaw = int16_t(aimYaw + int(GetTempRng() % 5462) - 2731);
    const int frames = 1 + int(GetTempRng() % 6);
    for (int i = 0; i < frames; i++)
    {
        if (!StepFrame(intendedYaw, 32))
            return i > 0;
        if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
            return false;
    }
    return true;
}

bool Scattershot_BitfsScEnding::Snake()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
        return false;

    // The climb's heading: the minimum downhill angle on the target corner's side, turned
    // away from the downhill by a drawn angle, from one frame's turn to a quarter turn, which
    // is straight up the slope. Both are the slope's as the move begins. The pyramid goes on
    // tilting under the climb, and its downhill turns about 270 a frame the same way, so a
    // climb at a small angle runs level again after a few frames.
    auto status = Test<GetMinimumDownhillWalkingAngle>(_roughTargetAngle, marioState->faceAngle[1]);
    if (!status.asserted)
        return false;
    const int uphillSide = status.angleFacing > status.floorAngle ? 1 : -1;
    const int16_t climbYaw = int16_t(status.angleFacing + uphillSide * (2048 + int(GetTempRng() % 14337)));
    const int frames = 1 + int(GetTempRng() % 6);

    // The climb: the stick held at that heading, the facing turning 2048 a frame toward it.
    // The stick is kept within a quarter turn of the facing, since the game takes one at 100
    // degrees from it for a turnaround. The hold ends early where no stick near the heading
    // leaves both of the pyramid's leads a full step long (StepInputs keeps no other frame).
    // That is where Mario comes level with the equilibrium point on the axis he climbs along.
    bool climbed = false;
    for (int i = 0; i < frames; i++)
    {
        const int turn = std::clamp(int(int16_t(climbYaw - marioState->faceAngle[1])), -16384, 16384);
        if (!StepFrame(int16_t(marioState->faceAngle[1] + turn), 32))
            break;
        if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
            return false;
        climbed |= ClimbedOnFrame(marioState);
    }
    // A hold that never faced up the slope was no climb: the facing began too far round on
    // the downhill side to reach the uphill half in the frames drawn.
    if (!climbed)
        return false;

    // The turn back down: the minimum downhill angle, the run's own frame, until the facing
    // is in the downhill half again. That is as many frames as the climb turned up, and one
    // or two more where the downhill has turned on meanwhile.
    for (int i = 0; i < 10; i++)
    {
        if (!RunDownhill_1f())
            return false;
        if (!ClimbedOnFrame(marioState))
            return true;
    }
    return false;
}

bool Scattershot_BitfsScEnding::ClimbedOnFrame(const MarioState* marioState)
{
    // The game's own test (apply_slope_accel): a walk gains the slope's acceleration where
    // the floor's downhill angle, read as Mario's update began, is within a quarter turn of
    // the facing he turned to on that frame, and loses it everywhere else.
    const int floorDYaw = int16_t(marioState->floorAngle - marioState->faceAngle[1]);
    return floorDYaw <= -0x4000 || floorDYaw >= 0x4000;
}

bool Scattershot_BitfsScEnding::Dive(DiveKind kind)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    const bool boost = kind == DiveKind::BOOST;
    const bool second = kind == DiveKind::SECOND;

    // From a run. The second dive recover also from a boost's landing stop on its first
    // frame: the landing's speed is still there, and a stick and B on that frame are the
    // run and its dive at once.
    auto landedFrame = [&]()
    {
        return second && marioState->action == ACT_FREEFALL_LAND_STOP && marioState->forwardVel != 0.0f;
    };
    if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND && !landedFrame())
        return false;
    if (marioState->forwardVel < 29.0f)
        return false;

    // The recover's first move, reverted unless it dives: the turn, the dive and the pause.
    // The rollout and its landing are the next two (Rollout, Landing), each a block of its
    // own with a CSV row, so that the viewer shows the slide, the rollout and the landing
    // stop (the maintainer, 2026-10-13); a dive whose rollout cannot land in reach leaves
    // its slide in the table, a lineage the next move ends.
    return ModifyAdhoc([&]()
        {
            // The turn toward the aim first, a full stick at it each frame (the run turns 2048
            // a frame), then the dive on the first frame from which a rollout lands in reach:
            // the turn is uphill and costs about half a unit of speed a frame, and so does
            // every frame run straight at the aim after it, so a run that arrives slow fails
            // here, its frames reverted (the uscz movie turns its last five frames from 35 to
            // 31 and dives 200 from the edge; drawn a frame at a time, the turn was never
            // completed, and with a dive point drawn across the window the runs that waited
            // for it arrived at 27, 2026-10-12). The aim is drawn across the catch's window of
            // heights: nearer the corner the turn is shorter.
            // The aim drawn across the catch's window (an aim past its high end, tried
            // 2026-10-13, moved no landing: the landing is where the rollout comes down, set by
            // the dive point and the heading the turn can afford, not by the aim).
            const float aimFraction = float(GetTempRng() % 101) / 100.0f;
            // The second dive recover's aim is further up the squish edge (Recover): by this
            // share of the frames the tilt still has.
            const float wait = second ? float(GetTempRng() % 101) / 100.0f : 0.0f;
            // Whether this dive must keep the band: drawn, true for the landingBand share of
            // the dives. At 0 and at 1 nothing is drawn, so a run at 0 makes the search it
            // made with the setting false, and a run at 1 the one it made with it true.
            const bool band = _args.landingBand >= 1.0
                || (_args.landingBand > 0.0 && double(GetTempRng() % 1000) < _args.landingBand * 1000.0);

            // The dive from where Mario is, in the model. It goes the way he faces (the stick
            // full: a dive needs over 48 of raw magnitude), and the model plays it and the
            // rollout after it with each of the recover's sticks held: a dive none of them
            // lands in reach is not taken (the maintainer, 2026-10-21; before it a gate on the
            // floor's rise under the dive, 16 a frame along the facing at the dive's speed,
            // stood in for this: the 8,000-shot corner runs' dives up the low edge rose 13 and
            // ended 20 to 36 over the floor with the edge 10 to 25 away). A dive that must
            // keep the band (landingBand) is not taken either unless one of them keeps the
            // pyramid Mario's platform on every frame, the dive's own included (the
            // maintainer, 2026-11-22).
            // A rollout above the band flattens the tilt a step a frame, and the falls from
            // its landings were over half of a run's rows for a handful of catches (ROADMAP
            // 4.11).
            //
            // The boost's dive has another gate (the maintainer, 2026-11-30): no rollout from
            // it reaches the zone at the edge, so it is not the dive recover's, and one lands
            // with the room a crouch slide from its speed needs to slow down in (SlideRoom).
            std::pair<int8_t, int8_t> stick;
            auto diveLands = [&](bool band)
            {
                using AirStep = BitfsScEndingMetrics::AirStep;
                stick = Inputs::GetClosestInputByYawHau(marioState->faceAngle[1], 32, camera->yaw);
                auto mario = AirStep::Mario::Of(marioState, pyramid);
                auto model = AirStep::Pyramid::Of(pyramid);
                // On a landing stop's first frame the game makes the stop a walk before it
                // reads B, so the model's dive is the walk's.
                if (landedFrame())
                    mario.action = ACT_WALKING;
                const auto intended = Inputs::GetIntendedYawMagFromInput(stick.first, stick.second, camera->yaw);
                if (!AirStep::Frame(mario, model, intended.first, intended.second, true) || !mario.floorIsTop)
                    return false;
                if (band && !mario.onPlatform)
                    return false;
                if (!boost)
                    return RecoverReachable(mario, model, false, band, RolloutFrames);
                return !RecoverReachable(mario, model, false, false, RolloutFrames) && RecoverReachable(mario, model, true, band, RolloutFrames);
            };

            bool dives = false;
            for (int frame = 0; frame < 24; frame++)
            {
                if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND && !landedFrame())
                    return false;
                if (marioState->forwardVel < 29.0f)
                    return false;
                // The catch's face counts the recover's flight: above the band the pyramid
                // steps toward flat, so the edge at the catch stands higher than a run's
                // frames would leave it, and the window lies nearer the corner.
                // A boost's flight is short and its landing is far from the edge, so its
                // aim counts none of it either. The second dive recover's catch is taken to
                // come later by its drawn share of the frames the tilt has left (AimFrames).
                const float edgeDistance = SquishEdgeDistance(marioState, pyramid);
                float aimX, aimZ;
                if (second)
                {
                    const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
                    const float framesToEdge = std::max(edgeDistance, 0.0f) / std::max(marioState->forwardVel, WalkOffSpeed);
                    AimPoint(ExpectedCatchFace(marioState->pos[0], marioState->pos[2], face, AimFrames(face, framesToEdge, wait), band ? 0.0f : RecoverFlightFrames),
                        Pushes(marioState), aimX, aimZ, aimFraction);
                }
                else
                    AimPoint(ExpectedCatchFace(marioState, pyramid, boost || band ? 0.0f : RecoverFlightFrames), Pushes(marioState), aimX, aimZ, aimFraction);
                const int16_t aimYaw = atan2s(aimZ - marioState->pos[2], aimX - marioState->pos[0]);
                // Within a turn step of the aim: the game ends a turn on the stick's own yaw from
                // there, and the frame saved is half a unit of speed.
                const bool turned = std::abs(int(int16_t(aimYaw - marioState->faceAngle[1]))) <= 2048;
                // The dive: on the first frame, the turn done, from which the model lands a
                // rollout in reach. How far a recover carries depends on the slope under it,
                // so the frame is the model's to find, from DrDiveFrom of the edge in.
                const bool walking = marioState->action == ACT_WALKING;
                if (second)
                {
                    // The second dive recover asks no turn: on the first frame from which a
                    // rollout lands in reach. Its dive may be on the landing's own frame.
                    if ((walking || landedFrame()) && diveLands(band))
                    {
                        dives = true;
                        break;
                    }
                    // Nearer than any dive lands from: too late.
                    if (edgeDistance < DrReach - 2.0f * DrLandingReach)
                        return false;
                }
                else if (!boost)
                {
                    if (turned && walking && edgeDistance <= DrDiveFrom && diveLands(band))
                    {
                        dives = true;
                        break;
                    }
                    // Nearer than any dive lands from: too late.
                    if (edgeDistance < DrReach - 2.0f * DrLandingReach)
                        return false;
                }
                else
                {
                    // The boost's dive. A flight gains on the run only by what it covers
                    // toward the squish edge, so the turn comes first, as far as the speed
                    // allows: the hand-overs cross at 27 to 32, 40 to 55 degrees off the aim,
                    // and the whole turn would leave most of them under the dive's 29. The
                    // dive is taken on the first of three frames. One from which a rollout
                    // keeps the band on every frame and lands with room: the top then rises
                    // under the flight as fast as the flight climbs, and it is down again
                    // within two or three frames. The frame the turn is done on. Or the
                    // frame after which another frame of the turn would cost the dive, below.
                    if (edgeDistance < BoostDiveNear)
                        return false;
                    if (walking && diveLands(true))
                    {
                        dives = true;
                        break;
                    }
                    if (turned && walking)
                    {
                        if (!diveLands(false))
                            return false;
                        dives = true;
                        break;
                    }
                }
                // The stick at the aim, or as far toward it as the game turns without a
                // turnaround (analog_stick_held_back: a stick over 0x471C from the facing is
                // one, which ends the run; the facing turns 2048 a frame either way).
                int16_t turnYaw = aimYaw;
                const int away = int(int16_t(aimYaw - marioState->faceAngle[1]));
                if (std::abs(away) > 0x4000)
                    turnYaw = int16_t(marioState->faceAngle[1] + (away > 0 ? 0x4000 : -0x4000));
                if (!boost)
                {
                    if (!StepFrame(turnYaw, 32))
                        return false;
                    continue;
                }
                // The boost's turn goes on only while it leaves the dive its speed and its
                // room: a frame of it that does not is reverted, and the dive is taken from
                // the frame before it.
                const bool turnsOn = ModifyAdhoc([&]()
                    {
                        if (!StepFrame(turnYaw, 32))
                            return false;
                        const bool runs = marioState->action == ACT_WALKING || marioState->action == ACT_FINISH_TURNING_AROUND;
                        return runs && marioState->forwardVel >= 29.0f && SquishEdgeDistance(marioState, pyramid) >= BoostDiveNear;
                    }).executed;
                if (turnsOn)
                    continue;
                if (!walking || !diveLands(false))
                    return false;
                dives = true;
                break;
            }
            if (!dives)
                return false;

            if (!_args.pauseBuffer)
            {
                AdvanceFrameWrite(Inputs(Buttons::B, stick.first, stick.second));
                if (marioState->action != ACT_DIVE && marioState->action != ACT_DIVE_SLIDE)
                    return false;
            }
            else
            {
                // The pause buffer: the dive's frame pauses the game too (the level still updates
                // on it), the paused frame releases B, the next unpauses, and the one after is the
                // unpause's own transition; none of the three updates the level, and a press on
                // any of them is lost (the maintainer's example movies replayed, 2026-10-06). A
                // dive that lands on its own frame then has its slide's first update still ahead
                // with B up, for the rollout's press. The corner resource pauses as the game
                // does (ROADMAP 4.22).
                AdvanceFrameWrite(Inputs(Buttons::B | Buttons::START, stick.first, stick.second));
                if (marioState->action != ACT_DIVE && marioState->action != ACT_DIVE_SLIDE)
                    return false;
                AdvanceFrameWrite(Inputs(0, 0, 0));
                AdvanceFrameWrite(Inputs(Buttons::START, 0, 0));
                AdvanceFrameWrite(Inputs(0, 0, 0));
            }

            // On the dive's slide, or in its air short of it: the rollout's moves are next.
            return marioState->action == ACT_DIVE || marioState->action == ACT_DIVE_SLIDE;
        }).executed;
}

bool Scattershot_BitfsScEnding::Rollout()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_DIVE && marioState->action != ACT_DIVE_SLIDE)
        return false;

    // The recover's second move: the rollout's press and its first frame, steered by the
    // model (RecoverFrame). It ends in the rollout, for the landing's move; a rollout that
    // lands this early must land in reach.
    return ModifyAdhoc([&]()
        {
            const Recover recover = StartRecover(RolloutFrames);
            for (int frame = 0; frame < RolloutFirstFrames; frame++)
            {
                if (!RecoverFrame(recover, RolloutFrames - frame))
                    return false;
                if (marioState->action == ACT_FREEFALL_LAND_STOP)
                    return LandedInReach(recover.boost, recover.insideMax);
            }
            return marioState->action == ACT_FORWARD_ROLLOUT;
        }).executed;
}

bool Scattershot_BitfsScEnding::Landing()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_FORWARD_ROLLOUT)
        return false;

    // The recover's third move: the rest of the rollout's flight, steered by the model, to
    // its landing stop, in reach.
    return ModifyAdhoc([&]()
        {
            const Recover recover = StartRecover(RolloutFrames - RolloutFirstFrames);
            for (int frame = RolloutFirstFrames; frame < RolloutFrames && marioState->action != ACT_FREEFALL_LAND_STOP; frame++)
            {
                if (!RecoverFrame(recover, RolloutFrames - frame))
                    return false;
            }
            return LandedInReach(recover.boost, recover.insideMax);
        }).executed;
}

Scattershot_BitfsScEnding::Recover Scattershot_BitfsScEnding::StartRecover(int framesLeft)
{
    using AirStep = BitfsScEndingMetrics::AirStep;
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    // Whether this recover aims at a landing spot (landingTargeted of them do) and which: a
    // height drawn across the catch's window, from the least the edge may stand above the
    // lava at a catch to the most, which the landing's place on the edge is to have when
    // the catch comes (HeldLanding works it out for each stick, from the face the model's
    // flight lands on); and the zone it lands in. It takes only the band's flights
    // wherever there is one from here, as the dive's gate asks (RecoverReachable): a dive
    // taken for the band is flown in it, and a dive that cannot keep it takes the plain
    // range.
    //
    // A boost's recover is one from which no held stick lands in the zone at the edge (the
    // boost's dive is taken only where that is so, the dive recover's only where one does).
    // Its zone is wherever the landing has the room a crouch slide from its speed needs
    // (SlideRoom), and the share that aims takes the stick whose landing leaves the run
    // nearest the squish edge in time (RecoverFrame).
    Recover recover;
    const auto mario = AirStep::Mario::Of(marioState, pyramid);
    const auto model = AirStep::Pyramid::Of(pyramid);
    recover.insideMax = LandingZones[GetTempRng() % 3];
    recover.targeted = double(GetTempRng() % 1000) < _args.landingTargeted * 1000.0;
    recover.boost = !RecoverReachable(mario, model, false, false, framesLeft);
    recover.bandOnly = RecoverReachable(mario, model, recover.boost, true, framesLeft);
    if (recover.targeted && !recover.boost)
    {
        const float least = LeastEdgeHeight(BitfsScEndingMetrics::Face::Of(pyramid), Pushes(marioState));
        recover.targetHeight = least + (BitfsScEndingMetrics::SquishSpace - least) * float(GetTempRng() % 101) / 100.0f;
    }
    // The second dive recover (Recover has both). A boost's recover is steered for one by
    // the second dive's share of what may follow a boost. And a recover to the edge on a
    // boosted run is one: its catch is taken to wait for a drawn share of the frames the
    // tilt still has, which puts its landing further up the squish edge.
    if (recover.boost)
    {
        const double follow = _args.weightSecondDive + _args.weightCrouchSlide + _args.weightBrake;
        recover.secondDive = follow > 0.0 && double(GetTempRng() % 1000) < _args.weightSecondDive / follow * 1000.0;
    }
    else if (GetMetrics(GetCurrentFrame()).boosted)
        recover.wait = float(GetTempRng() % 101) / 100.0f;
    return recover;
}

bool Scattershot_BitfsScEnding::RecoverFrame(const Recover& recover, int framesLeft)
{
    using AirStep = BitfsScEndingMetrics::AirStep;
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();

    // The frame's range of inputs: of the recover's sticks, as the game reads them, those
    // whose flight held from here lands in the zone, and keeps the pyramid his platform
    // on every frame when this recover takes only those (HeldLanding), each with the
    // height the squish edge will have at its landing's place when the catch comes. Then
    // the one nearest the drawn height, or one drawn from the range; the game's frame is
    // the check. A boost's recover aims for time instead: the stick after whose landing
    // the run, at the landing's speed, is at the squish edge soonest. A stick along the
    // facing keeps the speed and one across it moves the landing 10 units a frame nearer.
    const auto mario = AirStep::Mario::Of(marioState, pyramid);
    const auto model = AirStep::Pyramid::Of(pyramid);
    struct Candidate
    {
        std::pair<int8_t, int8_t> stick;
        HeldFlight flight;
    };
    std::array<Candidate, 1 + RecoverYaws * 2> candidates;
    int count = 0;
    auto consider = [&](std::pair<int8_t, int8_t> stick)
    {
        const auto intended = stick == std::pair<int8_t, int8_t>(0, 0)
            ? std::pair<int16_t, float>(marioState->faceAngle[1], 0.0f)
            : Inputs::GetIntendedYawMagFromInput(stick.first, stick.second, camera->yaw);
        HeldFlight flight;
        if (HeldLanding(mario, model, intended.first, intended.second, recover.boost, recover.insideMax, recover.wait, recover.bandOnly, framesLeft, flight))
            candidates[count++] = { stick, flight };
    };
    consider({ 0, 0 });
    for (int i = 0; i < RecoverYaws; i++)
    {
        for (float magnitude : RecoverMagnitudes)
            consider(Inputs::GetClosestInputByYawHau(int16_t(i * (65536 / RecoverYaws)), magnitude, camera->yaw));
    }
    if (count == 0)
        return false;
    // A boost's recover that a second dive recover is to follow keeps only the landings
    // that leave one room, where there is such a landing.
    if (recover.secondDive)
    {
        int kept = 0;
        for (int i = 0; i < count; i++)
        {
            if (candidates[i].flight.diveRoom)
                candidates[kept++] = candidates[i];
        }
        if (kept > 0)
            count = kept;
    }
    const Candidate* chosen = &candidates[GetTempRng() % count];
    if (recover.targeted)
    {
        for (int i = 0; i < count; i++)
        {
            const bool better = recover.boost ? candidates[i].flight.arrival < chosen->flight.arrival
                : std::fabs(candidates[i].flight.catchHeight - recover.targetHeight) < std::fabs(chosen->flight.catchHeight - recover.targetHeight);
            if (better)
                chosen = &candidates[i];
        }
    }
    const uint16_t buttons = marioState->action == ACT_DIVE_SLIDE ? Buttons::B : 0;
    AdvanceFrameWrite(Inputs(buttons, chosen->stick.first, chosen->stick.second));
    return marioState->floor != nullptr && marioState->floor->object == pyramid;
}

bool Scattershot_BitfsScEnding::HeldLanding(BitfsScEndingMetrics::AirStep::Mario mario, BitfsScEndingMetrics::AirStep::Pyramid pyramid, int16_t intendedYaw, float intendedMag, bool boost, float insideMax, float wait, bool band, int framesLeft, HeldFlight& flight) const
{
    using AirStep = BitfsScEndingMetrics::AirStep;
    for (int frame = 0; frame < framesLeft; frame++)
    {
        // B on the slide for the rollout's press, as the move writes it; before it the dive's
        // own air and its landing, when the dive did not land on its frame. With `band`,
        // every frame must end with the pyramid Mario's platform, within 4 of the top (the
        // maintainer, 2026-10-21: so the pyramid tilts toward him throughout; a flight above
        // the band flattened the run's axis to 0.36 by the landing where the squish cancels
        // need about 0.42, which the side under the edge is steep enough at).
        if (!AirStep::Frame(mario, pyramid, intendedYaw, intendedMag, mario.action == ACT_DIVE_SLIDE))
            return false;
        if (!mario.floorIsTop || (band && !mario.onPlatform))
            return false;
        if (!mario.landed || mario.action == ACT_DIVE_SLIDE)
            continue;
        if (!LandedInReach(mario.x, mario.z, mario.forwardVel, pyramid.ToFace(), boost, insideMax))
            return false;
        // When the run after this landing is at the squish edge, at the landing's speed: the
        // flight's frames and the run's.
        flight.arrival = float(frame + 1) + SquishEdgeDistance(mario.x, mario.z, pyramid.ToFace()) / std::max(mario.forwardVel, 1.0f);
        // Whether a second dive recover has room from a boost's landing: the shortest one,
        // a dive straight ahead on the landing's frame, which the game takes as a walk's,
        // and a rollout with the stick held ahead, lands on the platform before the squish
        // edge. A rollout lands soonest with the stick ahead (docs/tasing.md).
        flight.diveRoom = false;
        if (boost && !(mario.forwardVel < 29.0f))
        {
            AirStep::Mario dived = mario;
            AirStep::Pyramid under = pyramid;
            dived.action = ACT_WALKING;
            HeldFlight shortest;
            flight.diveRoom = AirStep::Frame(dived, under, dived.yaw, 32.0f, true) && dived.floorIsTop
                && HeldLanding(dived, under, dived.yaw, 32.0f, false, std::numeric_limits<float>::max(), 0.0f, false, RolloutFrames, shortest);
        }
        // Where the squish edge will stand at the catch, at the landing's place along it:
        // the model's face at the landing, stepped by the leave's frames on the platform
        // and the fall's off it, and by the frames the catch is taken to wait (AimFrames).
        float outX, outZ, alongX, alongZ;
        SquishDirections(outX, outZ, alongX, alongZ);
        const float along = alongX * (mario.x - pyramid.homeX) + alongZ * (mario.z - pyramid.homeZ);
        const auto catchFace = ExpectedCatchFace(mario.x, mario.z, pyramid.ToFace(), AimFrames(pyramid.ToFace(), 0.0f, wait));
        float edgeX, edgeZ;
        EdgePoint(catchFace, along, edgeX, edgeZ);
        flight.catchHeight = catchFace.TopHeight(edgeX, edgeZ) - BitfsScEndingMetrics::LavaHeight;
        return true;
    }
    return false;
}

bool Scattershot_BitfsScEnding::RecoverReachable(const BitfsScEndingMetrics::AirStep::Mario& mario, const BitfsScEndingMetrics::AirStep::Pyramid& pyramid, bool boost, bool band, int framesLeft) const
{
    HeldFlight flight;
    if (HeldLanding(mario, pyramid, mario.yaw, 0.0f, boost, DrLandingReach, 0.0f, band, framesLeft, flight))
        return true;
    for (int i = 0; i < RecoverYaws; i++)
    {
        for (float magnitude : RecoverMagnitudes)
        {
            if (HeldLanding(mario, pyramid, int16_t(i * (65536 / RecoverYaws)), magnitude, boost, DrLandingReach, 0.0f, band, framesLeft, flight))
                return true;
        }
    }
    return false;
}

bool Scattershot_BitfsScEnding::LandedInReach(float x, float z, float speed, const BitfsScEndingMetrics::Face& face, bool boost, float insideMax) const
{
    // Within the zone inside the squish edge. Where the edge stands at the landing is the
    // fall's business (the maintainer's third example, 2026-10-21): a landing at the edge's
    // low end reaches the catch window by a dive in the air along the rising edge.
    //
    // A boost's zone is wherever the landing has room to slow down in: as far inside the
    // squish edge as a crouch slide from the landing's speed covers before a leave may
    // have its speed (SlideRoom), or further.
    const float inside = SquishEdgeDistance(x, z, face);
    if (boost)
        return inside >= SlideRoom(speed);
    return inside >= -1.0f && inside <= insideMax;
}

bool Scattershot_BitfsScEnding::LandedInReach(bool boost, float insideMax)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    if (marioState->action != ACT_FREEFALL_LAND_STOP)
        return false;
    return LandedInReach(marioState->pos[0], marioState->pos[2], marioState->forwardVel, BitfsScEndingMetrics::Face::Of(pyramid), boost, insideMax);
}

float Scattershot_BitfsScEnding::LatestCatchFrames(const BitfsScEndingMetrics::Face& face) const
{
    const float across = _args.squishEdgeX != 0 ? face.nx : face.nz;
    return std::max(0.0f, (std::fabs(across) - std::fabs(CatchAcross(face))) / 0.01f);
}

float Scattershot_BitfsScEnding::AimFrames(const BitfsScEndingMetrics::Face& face, float framesToEdge, float wait) const
{
    // The catch as soon as it can come: the way to the edge, the leave and the fall. And
    // as late as the tilt allows: the last frame the side under the squish edge is steep.
    // `wait` is how far between the two the catch is taken to be.
    const float soonest = framesToEdge + float(LeaveFrames) + float(FallFrames);
    return soonest + wait * std::max(0.0f, LatestCatchFrames(face) - soonest);
}

float Scattershot_BitfsScEnding::SlideRoom(float speed) const
{
    // The distance a crouch slide up the top covers from this speed while it is still faster
    // than a leave may be. Each frame the slope takes SlideSlope off the slide's speed and
    // the slide keeps SlideKeep of the rest (update_sliding).
    const float leaveSpeed = _args.maxLeaveSpeed > 0.0f ? _args.maxLeaveSpeed : WalkOffSpeed;
    float room = 0.0f;
    for (int frame = 0; frame < SlideFrames; frame++)
    {
        speed = (speed - SlideSlope) * SlideKeep;
        if (speed <= leaveSpeed)
            break;
        room += speed;
    }
    return room;
}

bool Scattershot_BitfsScEnding::DiveSlide()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();

    if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND)
        return false;
    if (marioState->forwardVel < 29.0f)
        return false;

    // The slide to the edge's first move, reverted unless it dives: the turn and the dive.
    // The slide is the next move (Slide), a block of its own with a CSV row, as the dive
    // recover's moves are.
    return ModifyAdhoc([&]()
        {
            // The turn toward the aim first, a full stick at it each frame, as the dive
            // recover turns (Dive). The aim is drawn across the catch's window and as far
            // again past its high end: the slide curves down the slope, which is toward the
            // edge's low end, so it leaves the edge lower than where it was aimed. The
            // catch's face counts no flight, since a slide stays on the platform.
            const float aimFraction = float(GetTempRng() % 201) / 100.0f;
            for (int frame = 0; frame < 24; frame++)
            {
                if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND)
                    return false;
                if (marioState->forwardVel < 29.0f)
                    return false;
                float aimX, aimZ;
                AimPoint(ExpectedCatchFace(marioState, pyramid), Pushes(marioState), aimX, aimZ, aimFraction);
                const int16_t aimYaw = atan2s(aimZ - marioState->pos[2], aimX - marioState->pos[0]);
                const bool turned = std::abs(int(int16_t(aimYaw - marioState->faceAngle[1]))) <= 2048;
                const float edgeDistance = SquishEdgeDistance(marioState, pyramid);
                // The dive: on the first frame, the turn done, from which a slide leaves the
                // edge. A dive from further out stops short of the edge, and a dive a frame
                // later arrives faster, so the first frame that leaves has the slowest leave
                // this line has. How far a slide carries depends on the slope under it, so
                // the dive and its slide are played in the game to find out (SlideFromDive),
                // from SlideDiveFrom of the edge in. The dive goes the way he faces, the
                // stick full: a dive needs over 48 of raw magnitude.
                if (turned && marioState->action == ACT_WALKING && edgeDistance <= SlideDiveFrom)
                {
                    const auto stick = Inputs::GetClosestInputByYawHau(marioState->faceAngle[1], 32, camera->yaw);
                    const SlideEnd end = SlideFromDive(stick);
                    if (end == SlideEnd::LOST)
                        return false;
                    if (end == SlideEnd::LEAVES)
                    {
                        AdvanceFrameWrite(Inputs(Buttons::B, stick.first, stick.second));
                        return marioState->action == ACT_DIVE || marioState->action == ACT_DIVE_SLIDE;
                    }
                }
                // Too near for a slide to slow down in.
                if (edgeDistance < SlideDiveNear)
                    return false;
                // The stick at the aim, or as far toward it as the game turns without a
                // turnaround (Dive has the same frame).
                int16_t turnYaw = aimYaw;
                const int away = int(int16_t(aimYaw - marioState->faceAngle[1]));
                if (std::abs(away) > 0x4000)
                    turnYaw = int16_t(marioState->faceAngle[1] + (away > 0 ? 0x4000 : -0x4000));
                if (!StepFrame(turnYaw, 32))
                    return false;
            }
            return false;
        }).executed;
}

bool Scattershot_BitfsScEnding::Slide()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_DIVE && marioState->action != ACT_DIVE_SLIDE && marioState->action != ACT_CROUCH_SLIDE)
        return false;

    // The slide to the edge's second move, and the crouch slide's, which is the same slide
    // without the dive: the slide to the departure, one stick held. The
    // sticks are tried in their order from a drawn one on, each played in the game, and the
    // first whose slide leaves the squish edge is kept. The dive was taken where one does
    // (DiveSlide), so the draw decides which of those that leave this pellet takes.
    struct Kept {};
    std::array<std::pair<int8_t, int8_t>, 1 + SlideYaws> sticks;
    for (int index = 0; index <= SlideYaws; index++)
        sticks[index] = SlideStick(index);
    const int first = int(GetTempRng() % (1 + SlideYaws));
    return ModifyCompareAdhoc<Kept, std::tuple<int8_t, int8_t>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            if (iteration > SlideYaws)
                return false;
            params = std::tuple(sticks[(first + int(iteration)) % (1 + SlideYaws)]);
            return true;
        },
        [&](auto, int8_t stickX, int8_t stickY) //script
        {
            return PlaySlide({ stickX, stickY }) == SlideEnd::LEAVES;
        },
        [&](auto incumbent, auto) //comparator
        {
            return incumbent;
        },
        [&](auto) { return true; } //terminator: the first slide that leaves is the one
    ).executed;
}

std::pair<int8_t, int8_t> Scattershot_BitfsScEnding::SlideStick(int index)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    // Eighths of a turn from the facing, the sticks toward the facing first; 5 is neutral.
    static constexpr int Eighths[1 + SlideYaws] = { 0, 1, -1, 2, -2, 0, 3, -3, 4 };
    if (index == 5)
        return { int8_t(0), int8_t(0) };
    return Inputs::GetClosestInputByYawHau(int16_t(marioState->faceAngle[1] + Eighths[index] * 0x2000), 32, camera->yaw);
}

Scattershot_BitfsScEnding::SlideEnd Scattershot_BitfsScEnding::PlaySlide(std::pair<int8_t, int8_t> stick)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    for (int frame = 0; frame <= SlideFrames; frame++)
    {
        // A dying Mario is the lava's where he stepped down onto it (MarioDeath.hpp). And the
        // pyramid's next tilt must be a full step on both axes, on the slide as on the run:
        // the validation holds the error exact on every frame, and would refuse the slide a
        // move later.
        if (MarioDeath::IsDying(*marioState) || !Steps(marioState, pyramid))
            return SlideEnd::LOST;
        // The speed off the squish edge, as the validation reads a leave's.
        const float offEdge = outX * marioState->vel[0] + outZ * marioState->vel[2];
        if (marioState->action == ACT_FREEFALL)
        {
            // The slide left the platform into a fall: over the squish edge, and no faster off
            // it than a leave may be.
            const bool slow = _args.maxLeaveSpeed <= 0.0f || offEdge <= _args.maxLeaveSpeed;
            return slow && SquishEdgeDistance(marioState, pyramid) < 1.0f ? SlideEnd::LEAVES : SlideEnd::LOST;
        }
        // On the dive or its slide, or on a crouch slide, the top under him: anything else
        // is a step down onto the lava, where the edge stands under 100 above it, or a dive
        // that flew past the edge.
        const bool sliding = marioState->action == ACT_DIVE_SLIDE || marioState->action == ACT_CROUCH_SLIDE;
        if (marioState->action != ACT_DIVE && !sliding)
            return SlideEnd::LOST;
        if (marioState->floor == nullptr || marioState->floor->object != pyramid)
            return SlideEnd::LOST;
        // Stopped before the edge, or sliding back down from it.
        if (sliding && offEdge <= 0.0f)
            return SlideEnd::SHORT;
        if (frame < SlideFrames)
            AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
    }
    return SlideEnd::SHORT;
}

Scattershot_BitfsScEnding::SlideEnd Scattershot_BitfsScEnding::SlideFromDive(std::pair<int8_t, int8_t> diveStick)
{
    int stoppedShort = 0;
    for (int index = 0; index <= SlideYaws; index++)
    {
        const auto stick = SlideStick(index);
        SlideEnd end = SlideEnd::LOST;
        ExecuteAdhoc([&]()
            {
                AdvanceFrameWrite(Inputs(Buttons::B, diveStick.first, diveStick.second));
                end = PlaySlide(stick);
                return true;
            });
        if (end == SlideEnd::LEAVES)
            return SlideEnd::LEAVES;
        stoppedShort += end == SlideEnd::SHORT ? 1 : 0;
        // The three sticks toward the facing carry the slide furthest: where all of them stop
        // short, the others do too, and are not played.
        if (index == 2 && stoppedShort == 3)
            return SlideEnd::SHORT;
    }
    return stoppedShort > 0 ? SlideEnd::SHORT : SlideEnd::LOST;
}

bool Scattershot_BitfsScEnding::CrouchSlide()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    // From a run, or from a landing stop on its first frame: the landing's speed is still
    // there, and a stick turns the stop into a run at that speed on the same frame, which
    // Z then turns into a crouch slide (the boost).
    auto runs = [&]()
    {
        return marioState->action == ACT_WALKING || (marioState->action == ACT_FREEFALL_LAND_STOP && marioState->forwardVel != 0.0f);
    };
    if (!runs())
        return false;

    // The crouch slide's first move, reverted unless it slides: frames of the run and Z.
    // The slide is the next move (Slide), a block of its own with a CSV row.
    return ModifyAdhoc([&]()
        {
            // Z on the first frame from which a crouch slide leaves the squish edge
            // (SlideFromCrouch), tried on every frame from SlideDiveFrom of the edge in. A
            // slide begun further out stops short of the edge, and one begun a frame later
            // arrives faster, so the first frame that leaves has the slowest leave this line
            // has. It does not wait for a turn: the landing's first frame is the first it
            // tries. Until a frame leaves, the run goes on toward an aim on the squish edge,
            // drawn as the slide to the edge draws its own (DiveSlide).
            const float aimFraction = float(GetTempRng() % 201) / 100.0f;
            for (int frame = 0; frame < 24; frame++)
            {
                if (!runs())
                    return false;
                if (SquishEdgeDistance(marioState, pyramid) <= SlideDiveFrom)
                {
                    std::pair<int8_t, int8_t> press;
                    const SlideEnd end = SlideFromCrouch(press);
                    if (end == SlideEnd::LOST)
                        return false;
                    if (end == SlideEnd::LEAVES)
                    {
                        AdvanceFrameWrite(Inputs(Buttons::Z, press.first, press.second));
                        return marioState->action == ACT_CROUCH_SLIDE;
                    }
                }
                // A frame of the run: the stick at the aim, or as far toward it as the game
                // turns without a turnaround (Dive has the same frame).
                float aimX, aimZ;
                AimPoint(ExpectedCatchFace(marioState, pyramid), Pushes(marioState), aimX, aimZ, aimFraction);
                const int16_t aimYaw = atan2s(aimZ - marioState->pos[2], aimX - marioState->pos[0]);
                int16_t turnYaw = aimYaw;
                const int away = int(int16_t(aimYaw - marioState->faceAngle[1]));
                if (std::abs(away) > 0x4000)
                    turnYaw = int16_t(marioState->faceAngle[1] + (away > 0 ? 0x4000 : -0x4000));
                if (!StepFrame(turnYaw, 32))
                    return false;
            }
            return false;
        }).executed;
}

Scattershot_BitfsScEnding::SlideEnd Scattershot_BitfsScEnding::SlideFromCrouch(std::pair<int8_t, int8_t>& press)
{
    int stoppedShort = 0;
    for (int index = 0; index <= SlideYaws; index++)
    {
        // The Z frame is the slide's first, so its stick is the held one where Z takes it:
        // the facing and up to a quarter turn either side of it (the slide's sticks 0 to 4).
        // A neutral stick on a run is the brake and a stick further back the turnaround
        // (act_walking reads both before Z), so for those the Z frame has the facing's stick.
        const auto held = SlideStick(index);
        const auto first = index <= 4 ? held : SlideStick(0);
        SlideEnd end = SlideEnd::LOST;
        ExecuteAdhoc([&]()
            {
                AdvanceFrameWrite(Inputs(Buttons::Z, first.first, first.second));
                end = PlaySlide(held);
                return true;
            });
        if (end == SlideEnd::LEAVES)
        {
            press = first;
            return SlideEnd::LEAVES;
        }
        stoppedShort += end == SlideEnd::SHORT ? 1 : 0;
        // The three sticks toward the facing carry the slide furthest (SlideFromDive).
        if (index == 2 && stoppedShort == 3)
            return SlideEnd::SHORT;
    }
    return stoppedShort > 0 ? SlideEnd::SHORT : SlideEnd::LOST;
}

float Scattershot_BitfsScEnding::BoostBrakeReach(float speed) const
{
    // The frames a turnaround takes from this speed down to the speed a leave may have, at
    // the mean of the two speeds; never nearer than the plain run's brake is offered.
    const float leaveSpeed = _args.maxLeaveSpeed > 0.0f ? _args.maxLeaveSpeed : WalkOffSpeed;
    const float frames = std::max(speed - leaveSpeed, 0.0f) / BrakeDecel;
    return std::max(BrakeReach, frames * 0.5f * (speed + leaveSpeed));
}

bool Scattershot_BitfsScEnding::PunchCancel()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    if (marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_IDLE)
        return false;

    // B cancels the stop, or idle, into the standing punch, whose first frame steps the
    // punch's own 10 in the facing (sPunchingForwardVelocities; a landing stop's first
    // frame gives up the landing's speed to it). Then a full stick at the facing each frame:
    // the stick cancels the punch into a walk that keeps the 10 (check_common_action_exits)
    // and gains about 0.9 a frame, the facing kept, and the walk's step off the edge is
    // the fall. A punch whose own step crossed the edge is still on it by the next frame,
    // the edge having swept under him; the walk from there falls the same.
    AdvanceFrameWrite(Inputs(Buttons::B, 0, 0));
    if (marioState->action != ACT_PUNCHING)
        return false;
    const int16_t facing = marioState->faceAngle[1];
    auto stick = Inputs::GetClosestInputByYawHau(facing, 32, camera->yaw);
    for (int frame = 0; frame < 3; frame++)
    {
        AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
        if (marioState->action & ACT_FLAG_AIR)
            return true;
        if (marioState->action != ACT_WALKING)
            return false;
    }
    return false;
}

bool Scattershot_BitfsScEnding::HoldBack()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));

    // The stick against the facing: the turnaround from 16 speed, a walk back under it.
    auto stick = Inputs::GetClosestInputByYawHau(int16_t(marioState->faceAngle[1] + 0x8000), 32, camera->yaw);
    AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
    return true;
}

bool Scattershot_BitfsScEnding::LeaveAlong()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));

    // From a stop the quickturn first: a walk from idle starts the way the stick points.
    if (marioState->action != ACT_IDLE && !Quickturn())
        return false;

    // One leave: a stick drawn from LeaveAlongFirst off straight off the squish edge to the
    // edge's own line, toward either end of the edge, each end as likely as the other (the
    // maintainer, 2026-12-05: dives both ways along the edge), held until Mario is in the
    // air. Its magnitude is drawn too. A walk from idle starts at the stick's magnitude, 8
    // at the most, and the dive adds 15 to that. Of the dive recover's lineages that ended
    // in a dive in three runs (2026-12-06), 72 of 74 left at 5 of speed or under, either
    // way along the edge, and none off a full stick up the edge.
    const int fromStraight = LeaveAlongFirst + int(GetTempRng() % uint64_t(0x4000 - LeaveAlongFirst + 1));
    const int end = GetTempRng() % 2 == 0 ? 1 : -1;
    const float magnitude = LeaveAlongMagnitudes[GetTempRng() % std::size(LeaveAlongMagnitudes)];
    const auto stick = Inputs::GetClosestInputByYawHau(int16_t(SquishEdgeYaw() + end * fromStraight), magnitude, camera->yaw);
    if (!PlayLeaveAlong(stick))
        return false;

    // Kept where its fall has a catch ahead. The fall may dive from its first frame: no
    // frame of the leave has B down. The fall's move comes next, and plays one of the falls
    // the metric script found on this frame.
    return FallFrom(GetMetrics(GetCurrentFrame())) != nullptr;
}

bool Scattershot_BitfsScEnding::PlayLeaveAlong(std::pair<int8_t, int8_t> stick)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    for (int frame = 0; frame < LeaveAlongFrames; frame++)
    {
        // On the top still, and the pyramid's next tilt a full step on both axes, as on the
        // run off (PlayRunOff).
        if (MarioDeath::IsDying(*marioState) || !Steps(marioState, pyramid))
            return false;
        if (marioState->floor == nullptr || marioState->floor->object != pyramid)
            return false;
        AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
        if (!(marioState->action & ACT_FLAG_AIR))
        {
            if (marioState->action != ACT_WALKING)
                return false;
            continue;
        }

        // In the air: a fall off the squish edge, no faster off the edge than a leave may
        // be, as the validation reads a leave's speed.
        if (marioState->action != ACT_FREEFALL || MarioDeath::IsDying(*marioState))
            return false;
        if (marioState->marioObj->platform == pyramid || SquishEdgeDistance(marioState, pyramid) >= 1.0f)
            return false;
        const float offEdge = outX * marioState->vel[0] + outZ * marioState->vel[2];
        return _args.maxLeaveSpeed <= 0.0f || offEdge <= _args.maxLeaveSpeed;
    }
    return false;
}

bool Scattershot_BitfsScEnding::LeaveSlow()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    if (marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_BRAKING_STOP && marioState->action != ACT_IDLE)
        return false;
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    // The low-speed departure (the maintainer, 2026-11-22): a hover needs Mario to leave the
    // edge no faster than the edge sweeps after him, about 3 a frame, give or take what the
    // strain adds, and a stop at the edge is where such a leave is to be had: a walk from a
    // stop starts at the stick's magnitude. The search's other leaves from a stop take three
    // frames or more, and by then the tilt across the edge is spent; this one takes the
    // first frame it can.
    return ModifyAdhoc([&]()
        {
            // A landing stop's first frame still carries the landing's speed, and a stick on it
            // is a walk at that speed (Quickturn has the frame): the stop gets it first.
            if (marioState->forwardVel != 0.0f)
            {
                AdvanceFrameWrite(Inputs(0, 0, 0));
                if ((marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_BRAKING_STOP) || marioState->forwardVel != 0.0f)
                    return false;
            }

            // One frame of a walk off: the sticks from straight off the edge to 60 degrees
            // either side, at each magnitude a walk can start at
            // (BitfsScEndingMetrics::LeaveSlowStick), played in the game. The slowest that
            // leaves the platform is kept, by its speed off the edge.
            //
            // From idle the metric script has played them on this frame already, and has
            // the stick of the slowest: that one walk is played here. Tried here, each
            // would be a frame the metric script reads, and from idle the widest of them
            // leave facing along the edge, where it searches the falls: 14 of the 35
            // sticks, 22 ms a search, for falls nobody asks for (slowLeaveTried).
            const auto state = GetMetrics(GetCurrentFrame());
            if (state.slowLeaveTried)
            {
                if (!state.slowLeaveFound)
                    return false;
                AdvanceFrameWrite(Inputs(0, state.slowLeaveX, state.slowLeaveY));
                return true;
            }

            // From a stop they are tried here: a leave straight from a stop does not have
            // the fall next, whichever way it faces, so no fall is searched for a trial.
            struct Leave
            {
                float speed = 0; // off the squish edge, after the frame
            };
            const int16_t outYaw = atan2s(outZ, outX);
            auto step = ModifyCompareAdhoc<Leave, std::tuple<int8_t, int8_t>>(
                [&](auto iteration, auto& params) //paramsGenerator
                {
                    if (iteration >= BitfsScEndingMetrics::LeaveSlowSticks)
                        return false;
                    params = std::tuple(BitfsScEndingMetrics::LeaveSlowStick(int(iteration), outYaw, camera->yaw));
                    return true;
                },
                [&](auto status, int8_t stickX, int8_t stickY) //script
                {
                    AdvanceFrameWrite(Inputs(0, stickX, stickY));
                    if (MarioDeath::IsDying(*marioState) || !(marioState->action & ACT_FLAG_AIR))
                        return false;
                    status->speed = outX * marioState->vel[0] + outZ * marioState->vel[2];
                    return true;
                },
                [&](auto incumbent, auto challenger) //comparator
                {
                    return challenger->speed < incumbent->speed ? challenger : incumbent;
                },
                [&](auto) { return false; } //terminator
            );
            return step.executed;
        }).executed;
}

bool Scattershot_BitfsScEnding::WalkOff()
{
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    // A small stick off the squish edge, anywhere from straight off to the edge's own line
    // either way; the magnitude is the walk's target speed. From idle the walk starts the
    // way the stick points (the game sets the facing to it), so a leave near the edge's
    // line drifts little outward while it falls, which is what the sweep then catches: the
    // squish cancels of 2026-10-11 left along the edge, and the dive recover's leaves of
    // 2026-10-12, within 45 degrees of straight off, drifted out of the sweep's reach.
    static constexpr float Magnitudes[4] = { 2.0f, 4.0f, 8.0f, 16.0f };
    int16_t intendedYaw = int16_t(atan2s(outZ, outX) + int(GetTempRng() % 32769) - 16384);
    float magnitude = Magnitudes[GetTempRng() % 4];
    auto stick = Inputs::GetClosestInputByYawHau(intendedYaw, magnitude, camera->yaw);
    AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
    return true;
}

bool Scattershot_BitfsScEnding::Parallel()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    // A full stick along the squish edge, either way, within 15 degrees of it, held for one
    // to six frames or until Mario is in the air.
    //
    // Why held (2026-12-01): a run turns 2048 a frame, so a run that has braked for one frame
    // near the edge needs three to five frames of this stick to leave facing 55 to 80 degrees
    // up the edge, still at about 21 of speed. The fall from that leave moves Mario 90 units
    // and more up the rising edge, so the top is far enough above him after five air frames,
    // where a slow leave's fall needs six. The squish then comes a frame sooner, or from a
    // leave two frames later than a slow leave's can be, further up the edge than any other
    // leave reaches. Drawn a frame at a time the same stick seldom came three times in a
    // row: a 500,000-shot run had falls of five frames from 3 lineages, and has them from
    // 13 to 15 with the stick held (ROADMAP 4.34).
    int16_t along = atan2s(alongZ, alongX);
    if (GetTempRng() % 2 == 0)
        along = int16_t(along + 0x8000);
    int16_t intendedYaw = int16_t(along + int(GetTempRng() % 5462) - 2731);
    auto stick = Inputs::GetClosestInputByYawHau(intendedYaw, 32, camera->yaw);
    const int frames = 1 + int(GetTempRng() % 6);
    for (int i = 0; i < frames; i++)
    {
        AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
        if (marioState->action & ACT_FLAG_AIR)
            break;
    }
    return true;
}

bool Scattershot_BitfsScEnding::RunOff()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    if ((marioState->action & ACT_FLAG_AIR) || marioState->forwardVel <= BitfsScEndingMetrics::RunOffSpeed)
        return false;

    // Up the edge: the way along the squish edge in which it rises, and which way that
    // turns a stick from straight off the edge. The fall has to move up the edge to be
    // deep enough under the top in time, and the push that cancels the squish lands Mario
    // back down it.
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);
    if (BitfsScEndingMetrics::Face::Of(pyramid).Rise(alongX, alongZ) < 0.0f)
    {
        alongX = -alongX;
        alongZ = -alongZ;
    }
    const int16_t offYaw = SquishEdgeYaw();
    const int turn = int16_t(atan2s(alongZ, alongX) - offYaw) > 0 ? 1 : -1;

    // The leaves: each number of braking frames with each stick up the edge, played in the
    // game and reverted. A leave's departure is a frame the fall is the next move from, so
    // the metric script has searched its falls there (fallNext), and whether it found one
    // is kept with the leave. A run turns 2048 a frame, so the sticks further round than it
    // can turn in the frames it has all end in one leave: that leave is kept once, told by
    // Mario and the pyramid's normal at the departure.
    struct Leave
    {
        int brakeFrames = 0;
        std::pair<int8_t, int8_t> stick;
        float x = 0, y = 0, z = 0, speed = 0;
        int16_t yaw = 0;
        float normalX = 0, normalY = 0, normalZ = 0;
        bool hasCatch = false;
    };
    std::array<Leave, (1 + RunOffBrakes) * RunOffSticks> leaves;
    int count = 0;
    for (int brakeFrames = 0; brakeFrames <= RunOffBrakes; brakeFrames++)
    {
        for (int index = 0; index < RunOffSticks; index++)
        {
            Leave leave;
            leave.brakeFrames = brakeFrames;
            leave.stick = Inputs::GetClosestInputByYawHau(int16_t(offYaw + turn * (RunOffFirst + index * RunOffStep)), 32, camera->yaw);
            bool left = false;
            ExecuteAdhoc([&]()
                {
                    left = PlayRunOff(brakeFrames, leave.stick);
                    if (left)
                    {
                        leave.x = marioState->pos[0];
                        leave.y = marioState->pos[1];
                        leave.z = marioState->pos[2];
                        leave.speed = marioState->forwardVel;
                        leave.yaw = marioState->faceAngle[1];
                        leave.normalX = pyramid->oTiltingPyramidNormalX;
                        leave.normalY = pyramid->oTiltingPyramidNormalY;
                        leave.normalZ = pyramid->oTiltingPyramidNormalZ;
                        leave.hasCatch = FallFrom(GetMetrics(GetCurrentFrame())) != nullptr;
                    }
                    return true;
                });
            if (!left)
                continue;
            bool known = false;
            for (int i = 0; i < count; i++)
            {
                const Leave& other = leaves[size_t(i)];
                known = known || (other.x == leave.x && other.y == leave.y && other.z == leave.z
                    && other.speed == leave.speed && other.yaw == leave.yaw
                    && other.normalX == leave.normalX && other.normalY == leave.normalY && other.normalZ == leave.normalZ);
            }
            if (!known)
                leaves[size_t(count++)] = leave;
        }
    }

    // One of the leaves whose fall has a catch ahead, each as likely as another: they are
    // taken in a drawn order, and the first that has one is kept. The fall may dive from
    // its first frame, as the fall's move lets it: no frame of a leave has B down. The
    // leave is played again to keep it, and the fall's move, which comes next, plays one
    // of the falls the metric script finds on its departure then.
    for (int left = count; left > 0; left--)
    {
        const size_t pick = size_t(GetTempRng() % uint64_t(left));
        std::swap(leaves[pick], leaves[size_t(left) - 1]);
        const Leave& leave = leaves[size_t(left) - 1];
        if (!leave.hasCatch)
            continue;
        return ModifyAdhoc([&]()
            {
                return PlayRunOff(leave.brakeFrames, leave.stick);
            }).executed;
    }
    return false;
}

bool Scattershot_BitfsScEnding::PlayRunOff(int brakeFrames, std::pair<int8_t, int8_t> stick)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    for (int frame = 0; frame < brakeFrames + RunOffFrames; frame++)
    {
        // On the top still. A dying Mario is the lava's where he stepped down onto it
        // (MarioDeath.hpp), and the pyramid's next tilt must be a full step on both axes,
        // as on the slide (PlaySlide).
        if (MarioDeath::IsDying(*marioState) || !Steps(marioState, pyramid))
            return false;
        if (marioState->floor == nullptr || marioState->floor->object != pyramid)
            return false;
        // Whether a departure on this frame is a run off: a run at over 16 before it.
        const bool running = (marioState->action == ACT_WALKING || marioState->action == ACT_FINISH_TURNING_AROUND)
            && marioState->forwardVel > BitfsScEndingMetrics::RunOffSpeed;
        const bool braking = frame < brakeFrames;
        if (braking)
        {
            // The stick against the facing: from 16 of speed a turnaround's frame, which
            // slows the run and keeps its facing. Under 16 it would be a walk back.
            if (marioState->forwardVel < 16.0f)
                return false;
            const auto back = Inputs::GetClosestInputByYawHau(int16_t(marioState->faceAngle[1] + 0x8000), 32, camera->yaw);
            AdvanceFrameWrite(Inputs(0, back.first, back.second));
        }
        else
            AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
        if (!(marioState->action & ACT_FLAG_AIR))
            continue;

        // In the air: a fall off the squish edge, from a run on a frame of the stick up
        // the edge, and no faster off the edge than a leave may be, as the validation
        // reads a leave's speed.
        if (braking || !running || marioState->action != ACT_FREEFALL || MarioDeath::IsDying(*marioState))
            return false;
        if (marioState->marioObj->platform == pyramid || SquishEdgeDistance(marioState, pyramid) >= 1.0f)
            return false;
        const float offEdge = outX * marioState->vel[0] + outZ * marioState->vel[2];
        return _args.maxLeaveSpeed <= 0.0f || offEdge <= _args.maxLeaveSpeed;
    }
    return false;
}

std::shared_ptr<const BitfsScEndingMetrics::Fall> Scattershot_BitfsScEnding::FallFrom(const BitfsScEndingMetrics::CustomScriptStatus& state)
{
    // A frame the fall is the next move from: the metric script searched it, and the
    // framework keeps what it found with the frame.
    if (state.fallNext)
        return state.fall;

    // Any other frame is searched here, for this one call. Nothing of the search is kept:
    // it is the same search every time, since it depends on the frame's state alone.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    // B is a press only when it was up on the frame before (the game compares the two).
    const bool bDown = (GetInputs(GetCurrentFrame() - 1).buttons & Buttons::B) != 0;
    return BitfsScEndingMetrics::SearchFall(_args, state, marioState, Pyramid(), Pushes(marioState), camera->yaw, bDown);
}

bool Scattershot_BitfsScEnding::Quickturn()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));

    if (marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_BRAKING_STOP)
        return false;

    // A landing stop's first frame still carries the landing's speed: the stop zeroes it on
    // that frame (stationary_ground_step), after the game has read the stick
    // (check_common_landing_cancels), so a stick there cancels the stop into a walk at the
    // landing's speed, in the landing's facing (the maintainer, 2026-10-21: the dive recover's
    // leaves faced outward and never came through here; bitfs-turn --test pins the frame).
    // The stop gets that frame first. A braking stop is already at zero.
    if (marioState->forwardVel != 0.0f)
    {
        AdvanceFrameWrite(Inputs(0, 0, 0));
        if ((marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_BRAKING_STOP) || marioState->forwardVel != 0.0f)
            return false;
    }

    // One frame of the smallest stick the game reads (a cardinal of the camera: the other rays
    // have no small magnitude) takes the stop into walking at zero speed and turns the facing
    // by up to 2048 toward it; the released stick then goes straight to idle.
    int16_t cardinal = int16_t(camera->yaw + 0x4000 * int(GetTempRng() % 4));
    auto stick = Inputs::GetClosestInputByYawHau(cardinal, std::nextafter(0.0f, 1.0f), camera->yaw);
    AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
    if (marioState->action != ACT_WALKING)
        return false;
    AdvanceFrameWrite(Inputs(0, 0, 0));
    return marioState->action == ACT_IDLE;
}

bool Scattershot_BitfsScEnding::CUpDecel()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    const int16_t* cameraFlags = static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
    Object* pyramid = Pyramid();

    // The C-up NUT spot trick (the glossary; the maintainer, 2026-12-16). A C-up press turns
    // the camera's C-up mode on, and Mario's update reads the mode a frame later: from the
    // next frame he is in first person, where a walk is a slowdown of 1 a frame that no
    // stick ends. Where he begins a frame of it at 1 of speed or under, the slowdown stops
    // him, and a stopped Mario who is off his floor falls at once (act_walking,
    // act_decelerating, check_common_idle_cancels). So on a NUT spot that one frame goes
    // from the walk to the fall with no step of his on the ground, and the fall's own step
    // is that frame's, under that frame's stick. Without first person the stick would end
    // the slowdown, and he would step off the edge as any walk does.
    //
    // From a stop, from idle, or from a walk or a slowdown that is slow already, on the
    // platform. With the C-up mode on already a C-up is no press that turns it on.
    const bool stopped = marioState->action == ACT_FREEFALL_LAND_STOP || marioState->action == ACT_BRAKING_STOP;
    const bool walking = marioState->action == ACT_WALKING || marioState->action == ACT_DECELERATING;
    if (!stopped && marioState->action != ACT_IDLE && !(walking && marioState->forwardVel >= 0.0f && marioState->forwardVel <= CUpSpeed))
        return false;
    if (marioState->marioObj->platform != pyramid || (*cameraFlags & CamMoveCUpMode))
        return false;

    // A landing stop's first frame still has the landing's speed, and a stick on it is a
    // walk at that speed (Quickturn has the frame): the stop gets it first.
    if (stopped && marioState->forwardVel != 0.0f)
    {
        AdvanceFrameWrite(Inputs(0, 0, 0));
        if ((marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_BRAKING_STOP) || marioState->forwardVel != 0.0f
            || marioState->marioObj->platform != pyramid)
            return false;
    }

    // The presses from where he is. From a stop a walk keeps the stop's facing, to within
    // a sixteenth of a turn, and a fall from a NUT spot is seldom caught unless he faces
    // along the edge (the header has the numbers). So where none of the stop's own
    // presses is kept, the quickturn comes first: two frames to idle, and from idle a walk
    // faces the way its stick points.
    if (PressCUp())
        return true;
    if (!stopped)
        return false;
    if (!Quickturn() || marioState->marioObj->platform != pyramid || (*cameraFlags & CamMoveCUpMode))
        return false;
    return PressCUp();
}

bool Scattershot_BitfsScEnding::PressCUp()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    const int16_t* cameraFlags = static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
    Object* pyramid = Pyramid();

    // The presses that end on a NUT spot, found with no frame played. Most calls end here:
    // no frame ahead has a NUT spot that a press's walk ends on.
    std::vector<CUpPress> presses = CUpPresses(marioState, pyramid, camera->yaw);
    if (presses.empty())
        return false;

    // While the camera is zoomed out a C-up press only zooms it back in, and Mario stays out
    // of first person. The source movies zoom out before the pyramids, so every lineage starts
    // zoomed out. A C-up held on the frame before is no press at all. In either case the two
    // frames before this one are rewritten first: C-up on the first, a press that zooms the
    // camera in, and none on the second, so that the press's C-up is a press again. The zoom
    // moves nothing of Mario's, and it is kept out until a lineage needs the C-up mode (the
    // maintainer, 2026-12-09). The frames before the stage's start are not the search's to
    // rewrite.
    const int16_t cameraYaw = camera->yaw;
    const int64_t frame = int64_t(GetCurrentFrame());
    const bool cUpHeld = (GetInputs(frame - 1).buttons & Buttons::C_UP) != 0;
    if ((*cameraFlags & CamMoveZoomedOut) || cUpHeld)
    {
        if (frame - 2 <= int64_t(config.StartFrame))
            return false;
        Inputs zoomIn = GetInputs(frame - 2);
        Inputs release = GetInputs(frame - 1);
        zoomIn.buttons |= Buttons::C_UP;
        release.buttons &= uint16_t(~Buttons::C_UP);
        M64Diff rewrite;
        rewrite.frames[uint64_t(frame - 2)] = zoomIn;
        rewrite.frames[uint64_t(frame - 1)] = release;
        Apply(rewrite);
        // The zoom and nothing else: zoomed in, and not in the C-up mode yet, which would
        // have put Mario in first person a frame early.
        if (*cameraFlags & (CamMoveZoomedOut | CamMoveCUpMode))
            return false;
        // The presses' sticks were worked out under the camera's yaw, which a zoom leaves
        // as it was. Should it not have, they are worked out again.
        if (camera->yaw != cameraYaw)
        {
            presses = CUpPresses(marioState, pyramid, camera->yaw);
            if (presses.empty())
                return false;
        }
    }

    // The order the presses are played in, by facing: one press of each facing they have,
    // then a second of each, and so on, the facings counted from straight off the squish
    // edge in CUpFacings equal parts of a turn. The facing the order begins at is drawn,
    // and so is the press it begins at within each facing, so that a press is as likely to
    // be played as another of its facing.
    static constexpr size_t Stride = 1000003; // a prime over any number of presses: each press of a facing comes up once
    std::array<std::vector<int>, CUpFacings> byFacing;
    const int16_t offYaw = SquishEdgeYaw();
    for (size_t i = 0; i < presses.size(); i++)
        byFacing[size_t(uint16_t(presses[i].facing - offYaw)) * CUpFacings / 65536].push_back(int(i));
    const size_t firstFacing = size_t(GetTempRng() % uint64_t(CUpFacings));
    const size_t firstPress = size_t(GetTempRng() % uint64_t(presses.size()));
    std::vector<int> order;
    const size_t tries = std::min(size_t(CUpTries), presses.size());
    for (size_t round = 0; order.size() < tries; round++)
    {
        for (size_t i = 0; i < size_t(CUpFacings) && order.size() < tries; i++)
        {
            const std::vector<int>& facing = byFacing[(firstFacing + i) % size_t(CUpFacings)];
            if (round < facing.size())
                order.push_back(facing[(firstPress + round * Stride) % facing.size()]);
        }
    }

    // The presses are played in the game, and the first that is kept ends the move.
    struct Trick
    {
        int press = -1; // the press kept, its index
    };
    auto trick = ModifyCompareAdhoc<Trick, std::tuple<int>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            if (size_t(iteration) >= order.size())
                return false;
            params = std::tuple(order[size_t(iteration)]);
            return true;
        },
        [&](auto status, int index) //script
        {
            status->press = index;
            return PlayCUpPress(presses[size_t(index)]);
        },
        [&](auto incumbent, auto) { return incumbent; }, //comparator
        [&](auto) { return true; } //terminator: the first press that is kept
    );
    return trick.executed;
}

std::vector<Scattershot_BitfsScEnding::CUpPress> Scattershot_BitfsScEnding::CUpPresses(const MarioState* marioState, const Object* pyramid, int16_t cameraYaw) const
{
    using Model = BitfsScEndingMetrics::AirStep::Pyramid;
    std::vector<CUpPress> presses;
    const uint32_t action = marioState->action;
    const bool moving = action == ACT_WALKING || action == ACT_DECELERATING;
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    // The frames ahead as they are for a Mario who stands where he is: the pyramid after
    // each tilt, where it has carried him, and the top's triangle under him there. They
    // are his own frames while he waits in idle, which he can while every tilt is a full
    // step and the top stays his floor (`stands`). For a Mario who walks a few units they
    // are near enough to say which frames have a NUT spot near him.
    struct Ahead
    {
        Model pyramid;
        float x = 0, y = 0, z = 0;
        const Model::Triangle* floor = nullptr;
        bool stands = true;
    };
    static constexpr int Tilts = CUpWaits + CUpFrames + 1;
    std::array<Ahead, Tilts + 1> ahead;
    ahead[0].pyramid = Model::Of(pyramid);
    ahead[0].x = marioState->pos[0];
    ahead[0].y = marioState->pos[1];
    ahead[0].z = marioState->pos[2];
    for (size_t tilts = 1; tilts < ahead.size(); tilts++)
    {
        Ahead& now = ahead[tilts];
        now = ahead[tilts - 1];
        const bool full = CUpTilt(now.pyramid, now.x, now.y, now.z);
        // A Mario who stands is put on his floor's height every frame (stationary_ground_step).
        float height = 0.0f;
        now.floor = now.pyramid.TopAt(now.x, now.y, now.z, height);
        if (now.floor != nullptr)
            now.y = height;
        now.stands = now.stands && full && now.floor != nullptr;
    }

    // The frames that can be the trick's last on the platform. A press that stands `waits`
    // frames and slows down for `frames` more ends its last frame after waits + frames + 1
    // tilts. It can be a press only where the tilt after that makes a NUT spot near him.
    const int maxWaits = action == ACT_IDLE ? CUpWaits : 0;
    std::array<bool, Tilts + 1> spot{};
    bool anySpot = false;
    for (int tilts = 1; tilts <= maxWaits + CUpFrames + 1; tilts++)
    {
        const Ahead& last = ahead[size_t(tilts)];
        spot[size_t(tilts)] = CUpSpotAhead(last.pyramid, last.x, last.y, last.z, outX, outZ, alongX, alongZ);
        anySpot = anySpot || spot[size_t(tilts)];
    }
    if (!anySpot)
        return presses;

    // The sticks, as the game reads them under the camera's yaw. It reads a stick under 8
    // on an axis as none on that axis. No stick is a press only from a walk or a
    // slowdown, which it slows by 1.
    struct Stick
    {
        int16_t yaw = 0;
        float mag = 0;
        int8_t x = 0;
        int8_t y = 0;
    };
    std::vector<Stick> sticks;
    sticks.reserve(size_t(2 * CUpStick + 1) * size_t(2 * CUpStick + 1));
    for (int stickX = -CUpStick; stickX <= CUpStick; stickX++)
    {
        if (stickX != 0 && std::abs(stickX) < 8)
            continue;
        for (int stickY = -CUpStick; stickY <= CUpStick; stickY++)
        {
            if (stickY != 0 && std::abs(stickY) < 8)
                continue;
            if (stickX == 0 && stickY == 0 && !moving)
                continue;
            const auto intended = Inputs::GetIntendedYawMagFromInput(int8_t(stickX), int8_t(stickY), cameraYaw);
            sticks.push_back(Stick{ intended.first, intended.second, int8_t(stickX), int8_t(stickY) });
        }
    }

    for (int waits = 0; waits <= maxWaits; waits++)
    {
        // He can stand this many frames, and the top is his floor as the press's frame begins.
        const Ahead& from = ahead[size_t(waits)];
        const Ahead& pressed = ahead[size_t(waits) + 1];
        if (!from.stands || pressed.floor == nullptr)
            break;
        for (const Stick& stick : sticks)
        {
            // The walk's speed says how many frames of slowdown follow it, and so which
            // frame is the last on the platform: one with a NUT spot after it, or the
            // stick is no press. Then the press is played in the model.
            float speed = marioState->forwardVel;
            int16_t facing = marioState->faceAngle[1];
            CUpWalk(action, speed, facing, stick.yaw, stick.mag, pressed.floor->nx, pressed.floor->ny, pressed.floor->nz);
            if (!(speed > 0.0f) || speed > CUpSpeed)
                continue;
            const int frames = int(std::ceil(speed)) - 1;
            if (!spot[size_t(waits + frames + 1)])
                continue;
            int16_t walked = marioState->faceAngle[1];
            if (CUpPressLands(from.pyramid, from.x, from.y, from.z, action, marioState->forwardVel, walked, stick.yaw, stick.mag))
                presses.push_back(CUpPress{ waits, stick.x, stick.y, walked });
        }
    }
    return presses;
}

bool Scattershot_BitfsScEnding::CUpSpotAhead(const BitfsScEndingMetrics::AirStep::Pyramid& model, float x, float y, float z, float outX, float outZ, float alongX, float alongZ)
{
    // The game's floor test is on the position cut to whole numbers, and the top's corners
    // are whole numbers too, so where the top ends can differ by a unit from one place
    // along the edge to another. Three lines out toward the edge are looked at: his own,
    // and one CUpReach to either side, as far as a press's walk takes him.
    for (const float side : { 0.0f, -CUpReach, CUpReach })
    {
        const float lineX = x + side * alongX;
        const float lineZ = z + side * alongZ;
        // Whether the top is the floor `travel` out along the line, and its height there.
        auto onTop = [&](float travel, float& height)
        {
            bool isTop;
            height = model.FindFloor(lineX + travel * outX, y, lineZ + travel * outZ, isTop);
            return isTop;
        };
        float height = 0.0f;
        if (!onTop(0.0f, height) || onTop(2.0f * CUpReach, height))
            continue;
        // Where the top ends on the line, to a few ten-thousandths of a unit. A place
        // further out than another is further out after the tilt as well, so a NUT spot,
        // where the tilt makes one, ends there.
        float inside = 0.0f;
        float outside = 2.0f * CUpReach;
        for (int i = 0; i < 16; i++)
        {
            const float middle = 0.5f * (inside + outside);
            (onTop(middle, height) ? inside : outside) = middle;
        }
        if (!onTop(inside, height))
            continue;
        // A Mario who stands there, after the next tilt has carried him: off the top, with
        // his floor over 100 below him (update_mario_geometry_inputs, INPUT_OFF_FLOOR).
        BitfsScEndingMetrics::AirStep::Pyramid tilted = model;
        float nextX = lineX + inside * outX;
        float nextY = height;
        float nextZ = lineZ + inside * outZ;
        tilted.Tilt(nextX, nextY, nextZ, true);
        bool isTop;
        const float floorHeight = tilted.FindFloor(nextX, nextY, nextZ, isTop);
        if (!isTop && nextY > floorHeight + 100.0f)
            return true;
    }
    return false;
}

bool Scattershot_BitfsScEnding::CUpPressLands(BitfsScEndingMetrics::AirStep::Pyramid model, float x, float y, float z, uint32_t action, float speed, int16_t& facing, int16_t intendedYaw, float intendedMag)
{
    // A frame on the ground begins with the pyramid's tilt, which carries him, and with the
    // floor the game then finds under him (update_mario_geometry_inputs). False where the
    // tilt is short of a full step or the top is not his floor.
    const BitfsScEndingMetrics::AirStep::Pyramid::Triangle* floor = nullptr;
    auto begin = [&]()
    {
        if (!CUpTilt(model, x, y, z))
            return false;
        float height = 0.0f;
        floor = model.TopAt(x, y, z, height);
        return floor != nullptr;
    };
    // His step on the ground: four quarter steps, each as long as a quarter of his velocity
    // times the normal's y of the floor he is on, and each onto the floor the game finds
    // where it ends (perform_ground_step). False where a quarter step ends off the top:
    // that is a step off the edge, or down onto the lava.
    auto step = [&]()
    {
        const float velX = speed * sins(uint16_t(facing));
        const float velZ = speed * coss(uint16_t(facing));
        for (int i = 0; i < 4; i++)
        {
            const float nextX = x + floor->ny * (velX / 4.0f);
            const float nextZ = z + floor->ny * (velZ / 4.0f);
            float height = 0.0f;
            floor = model.TopAt(nextX, y, nextZ, height);
            if (floor == nullptr)
                return false;
            x = nextX;
            y = height;
            z = nextZ;
        }
        return true;
    };

    // The press's frame: a walk like any, since first person begins a frame later.
    if (!begin())
        return false;
    CUpWalk(action, speed, facing, intendedYaw, intendedMag, floor->nx, floor->ny, floor->nz);
    if (!(speed > 0.0f) || speed > CUpSpeed || !step())
        return false;
    // The slowdown's frames, while he is faster than the trick allows: 1 less, and a step.
    while (speed > BitfsScEndingMetrics::CUpNutSpeed)
    {
        if (!begin())
            return false;
        speed -= 1.0f;
        if (!step())
            return false;
    }
    // The NUT spot: the next tilt carries him off the top, with his floor over 100 below
    // him (update_mario_geometry_inputs, INPUT_OFF_FLOOR).
    if (!CUpTilt(model, x, y, z))
        return false;
    bool isTop;
    const float floorHeight = model.FindFloor(x, y, z, isTop);
    return !isTop && y > floorHeight + 100.0f;
}

bool Scattershot_BitfsScEnding::CUpTilt(BitfsScEndingMetrics::AirStep::Pyramid& model, float& x, float& y, float& z)
{
    // A full step leaves the normal's part 0.01 more or less than it was, to the bit
    // (approach_by_increment). A shorter one puts it on the goal.
    const float normalX = model.nx;
    const float normalZ = model.nz;
    model.Tilt(x, y, z, true);
    return (model.nx == normalX + 0.01f || model.nx == normalX - 0.01f) && (model.nz == normalZ + 0.01f || model.nz == normalZ - 0.01f);
}

void Scattershot_BitfsScEnding::CUpWalk(uint32_t action, float& speed, int16_t& facing, int16_t intendedYaw, float intendedMag, float normalX, float normalY, float normalZ)
{
    // No stick: a stop and idle stay as they are, and a walk becomes the slowdown, which
    // takes 1 off the speed (act_walking, update_decelerating_speed).
    if (!(intendedMag > 0.0f))
    {
        if (action == ACT_WALKING || action == ACT_DECELERATING)
            speed = speed > 1.0f ? speed - 1.0f : speed < -1.0f ? speed + 1.0f : 0.0f;
        return;
    }

    // From idle the walk starts the way the stick points (check_common_idle_cancels). A walk
    // that begins is at the stick's magnitude, 8 at the most, where it was slower
    // (set_mario_action_moving).
    if (action == ACT_IDLE)
        facing = intendedYaw;
    if (action != ACT_WALKING)
    {
        const float start = std::min(intendedMag, 8.0f);
        if (0.0f <= speed && speed < start)
            speed = start;
    }

    // update_walking_speed: toward the stick's magnitude, and the facing 0x800 toward the
    // stick's yaw.
    if (speed <= 0.0f)
        speed += 1.1f;
    else if (speed <= std::min(intendedMag, 32.0f))
        speed += 1.1f - speed / 43.0f;
    else if (normalY >= 0.95f)
        speed -= 1.0f;
    const int turn = int16_t(intendedYaw - facing);
    facing = int16_t(intendedYaw - (turn > 0x800 ? turn - 0x800 : turn < -0x800 ? turn + 0x800 : 0));

    // apply_slope_accel: on a slope, 1.7 times its steepness more with the facing within a
    // quarter turn of downhill, and as much less with it uphill.
    if (normalY <= 0.9659258f)
    {
        const float steepness = std::sqrt(normalX * normalX + normalZ * normalZ);
        const int16_t floorDYaw = int16_t(atan2s(normalZ, normalX) - facing);
        speed += floorDYaw > -0x4000 && floorDYaw < 0x4000 ? 1.7f * steepness : -1.7f * steepness;
    }
}

bool Scattershot_BitfsScEnding::PlayCUpPress(const CUpPress& press)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    const int16_t* cameraFlags = static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
    Object* pyramid = Pyramid();

    // The frames stood first: idle, on the platform.
    for (int wait = 0; wait < press.waits; wait++)
    {
        AdvanceFrameWrite(Inputs(0, 0, 0));
        if (marioState->action != ACT_IDLE || marioState->marioObj->platform != pyramid)
            return false;
    }

    // The press: C-up with the stick, a frame of walking like any, since first person
    // begins a frame later. Then no stick, which first person would not read anyway, while
    // he is faster than the trick allows.
    AdvanceFrameWrite(Inputs(Buttons::C_UP, press.stickX, press.stickY));
    if (!(*cameraFlags & CamMoveCUpMode))
        return false;
    for (int frame = 0; ; frame++)
    {
        if (MarioDeath::IsDying(*marioState) || marioState->marioObj->platform != pyramid)
            return false;
        if (marioState->action != ACT_WALKING && marioState->action != ACT_DECELERATING)
            return false;
        if (std::fabs(marioState->forwardVel) <= BitfsScEndingMetrics::CUpNutSpeed)
            break;
        if (frame >= CUpFrames)
            return false;
        AdvanceFrameWrite(Inputs(0, 0, 0));
    }

    // Kept where the game has him on the last frame before the trick's fall, and a fall
    // from there has a catch. The metric script searched the falls on this frame.
    const auto state = GetMetrics(GetCurrentFrame());
    return state.cUpNutNext && FallFrom(state) != nullptr;
}

bool Scattershot_BitfsScEnding::WaitForTilt()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    // The frames the budget has left for the leave, as ValidateState counts them: the steps
    // across the edge down to the catch's, less the fall's.
    auto framesLeft = [&]()
    {
        const float across = _args.squishEdgeX != 0 ? pyramid->oTiltingPyramidNormalX : pyramid->oTiltingPyramidNormalZ;
        return (std::fabs(across) - std::fabs(CatchAcross(BitfsScEndingMetrics::Face::Of(pyramid)))) / 0.01f - float(FallFrames);
    };
    if (framesLeft() <= float(LeaveFrames))
        return false;
    for (int frame = 0; frame < 16; frame++)
    {
        if (!(marioState->action & ACT_FLAG_STATIONARY))
            return false;
        AdvanceFrameWrite(Inputs(0, 0, 0));
        if (marioState->marioObj->platform != pyramid)
            return false;
        if (framesLeft() <= float(LeaveFrames))
            return true;
    }
    return true;
}

bool Scattershot_BitfsScEnding::AirDive()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_FREEFALL)
        return false;
    // B on a fall is the dive (act_freefall): the speed along the facing up by 15, the fall's
    // vertical speed kept, then the dive's own air step with the strain's stick.
    if (!StrainBack(Buttons::B))
        return false;
    return marioState->action == ACT_DIVE;
}

bool Scattershot_BitfsScEnding::StrainBack(uint16_t buttons)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    // In the air past the squish edge: the stick on the line in and out of the platform, from
    // a full stick back to a full stick out, at the one that holds Mario where the sweep can
    // catch him (the
    // maintainer, 2026-10-13: he manages the drift off the edge with the stick by hand).
    // The edge sweeps outward about 3.3 a frame; a Mario it covers while the top is within
    // FloorReach above him lands on the top (the game's floor search reaches that far up),
    // and one it covers deeper is squished. So while he is not yet deep enough the stick
    // keeps him a sweep clear of the edge as it will stand a frame on, and once he is, just
    // StrainTarget outside it, for the next sweep to cover him. A stick back takes 1.5 a
    // frame off the speed at full magnitude and a stick out adds it, so a leave slower than
    // the sweep is pushed out ahead of it and one faster than the sweep by more than that
    // is beyond the hold for a frame or two (a full stick back every frame pulled slow
    // leaves back over the platform; no stick let a walk off at 3 to 7 a frame drift past
    // the sweep; a hold just outside the edge at every depth landed them on the top,
    // 2026-10-13).
    const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
    const auto next = BitfsScEndingMetrics::NextFace(pyramid);
    const float sweep = next.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2])
        - face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2]);
    const int16_t inYaw = atan2s(-outZ, -outX);
    const int16_t outYaw = atan2s(outZ, outX);
    static constexpr float Magnitudes[7] = { -32.0f, -16.0f, -8.0f, 0.0f, 8.0f, 16.0f, 32.0f }; // negative: back in
    struct Strain
    {
        float outside = 0; // past the edge as it stands after the frame
        float depth = 0;   // the top at his position above him, after the frame
    };
    auto error = [&](const Strain* strain)
    {
        const float target = strain->depth > BitfsScEndingMetrics::FloorReach + BitfsScEndingMetrics::CatchSlack ? StrainTarget : sweep + StrainTarget;
        return std::fabs(strain->outside - target);
    };
    auto step = ModifyCompareAdhoc<Strain, std::tuple<int8_t, int8_t>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            if (iteration >= 7)
                return false;
            const float magnitude = Magnitudes[iteration];
            params = std::tuple(Inputs::GetClosestInputByYawHau(magnitude < 0.0f ? inYaw : outYaw, std::fabs(magnitude), camera->yaw));
            return true;
        },
        [&](auto status, int8_t stickX, int8_t stickY) //script
        {
            AdvanceFrameWrite(Inputs(buttons, stickX, stickY));
            status->outside = next.Out(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2])
                - next.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2]);
            status->depth = next.TopHeight(marioState->pos[0], marioState->pos[2]) - marioState->pos[1];
            return true;
        },
        [&](auto incumbent, auto challenger) //comparator
        {
            return error(challenger) < error(incumbent) ? challenger : incumbent;
        },
        [&](auto) { return false; } //terminator
    );
    return step.executed;
}

bool Scattershot_BitfsScEnding::NutStop()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    if (marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_BRAKING_STOP && marioState->action != ACT_IDLE)
        return false;

    // A NUT spot (the glossary): a spot at the edge from which the next frame's carry leaves
    // Mario off the platform, by the game's floor test on his position and the face's
    // vertices truncated to shorts, so that an action which cancels to freefall falls with no
    // step of his own. Measured 2026-10-17 (ROADMAP 4.11): on corner 1's half of the edge the
    // carry takes a stopped Mario inward, so the spot is a band under a unit wide at the edge
    // that acts on the frame right after he stops in it, and some tilts have none. The search
    // for one is played in the game: a one-frame stick toward the edge, neutral frames to the
    // stop (the walk starts at the stick's magnitude and the deceleration takes a unit a
    // frame, so where he stops moves continuously with the magnitude), and one frame more,
    // reverted, to see whether the carry takes him off. The magnitude is bisected between a
    // stop that stays and a walk that steps off, then the stops just short of the edge are
    // tried, about a fifth of a unit apart. The first stop that falls is kept, and its fall's
    // first frame is StrainBack's stick: a NUT spot is only worth taking with the strain on
    // that frame (the maintainer, 2026-10-17). False, nothing written, when no stop falls.
    //
    // Two drops come sooner than that, and until 2026-12-16 the move threw both away: it
    // took every try that ended a frame in the air for a walk off the edge. A drop is told
    // by Mario's vertical speed, not by the air (the maintainer's proof for the C-up NUT
    // spot trick, that day): the frame took a fall's 4 off it, where a step on the ground
    // leaves it as it is or sets it to 0.
    // - He stands on a NUT spot as the move begins: the first try's frame drops him,
    //   whatever its stick. The search ends there, and that frame takes StrainBack's stick.
    // - The slowdown's last frame begins on a NUT spot: the game stops him and drops him on
    //   that same frame, before he stands at all. That frame took no stick, so its fall has
    //   no strain, and the move ends there with the fall begun.
    // Both are rare. In three runs 84 tries ended in one, 78 of them on the first frame,
    // where one call's tries are all counted. In four later runs one call did.
    const int16_t yaw = int16_t(SquishEdgeYaw() + int(GetTempRng() % 21846) - 10923); // within 60 degrees of straight off
    float stays = 0.0f;  // the largest magnitude whose stop stayed on the platform
    float leaves = 8.0f; // the smallest whose walk stepped off
    bool stands = false; // he stands on a NUT spot as the move begins
    struct Stop
    {
        float outside = 0;    // past the edge at the stop, by the face
        bool dropped = false; // the slowdown's last frame dropped him from a NUT spot: the fall has begun
    };
    auto dropped = [&](float ySpeed) //the frame just played dropped him from a NUT spot: `ySpeed` is his vertical speed before it
    {
        return marioState->vel[1] < 0.0f && marioState->vel[1] < ySpeed && !MarioDeath::IsDying(*marioState);
    };
    auto stop = ModifyCompareAdhoc<Stop, std::tuple<float>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            static constexpr int Bisections = 6;
            static constexpr int Probes = 5;
            if (stands || iteration >= Bisections + Probes)
                return false;
            const float magnitude = iteration < Bisections ? 0.5f * (stays + leaves)
                : stays - float(iteration - Bisections + 1) * 0.2f / std::ceil(std::max(stays, 1.0f));
            if (magnitude <= 0.0f)
                return false;
            params = std::tuple(magnitude);
            return true;
        },
        [&](auto status, float magnitude) //script
        {
            auto stick = Inputs::GetClosestInputByYawHau(yaw, magnitude, camera->yaw);
            float ySpeed = marioState->vel[1];
            AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
            if (dropped(ySpeed))
            {
                stands = true;
                return false;
            }
            for (int frame = 0; frame < 10 && marioState->action != ACT_IDLE; frame++)
            {
                if ((marioState->action & ACT_FLAG_AIR) || marioState->marioObj->platform != pyramid || MarioDeath::IsDying(*marioState))
                {
                    leaves = std::min(leaves, magnitude);
                    return false;
                }
                ySpeed = marioState->vel[1];
                AdvanceFrameWrite(Inputs(0, 0, 0));
                if (dropped(ySpeed))
                {
                    status->dropped = true;
                    return true;
                }
            }
            if (marioState->action != ACT_IDLE || marioState->marioObj->platform != pyramid)
                return false;
            stays = std::max(stays, magnitude);
            status->outside = -SquishEdgeDistance(marioState, pyramid);
            // The frame after the stop, reverted: the carry alone.
            return ExecuteAdhoc([&]()
                {
                    AdvanceFrameWrite(Inputs(0, 0, 0));
                    return (marioState->action & ACT_FLAG_AIR) != 0 && !MarioDeath::IsDying(*marioState);
                }).executed;
        },
        [&](auto incumbent, auto) { return incumbent; }, //comparator
        [&](auto) { return true; } //terminator: the first stop that falls
    );
    if (stands)
        return StrainBack();
    if (!stop.executed)
        return false;
    return stop.dropped || StrainBack();
}

bool Scattershot_BitfsScEnding::NutLand()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    if (!(marioState->action & ACT_FLAG_AIR) || marioState->marioObj->platform == pyramid)
        return false;
    float outX, outZ, alongX, alongZ;
    SquishDirections(outX, outZ, alongX, alongZ);

    // A frame with the pyramid Mario's platform while he is in the air beside the edge (the
    // maintainer, 2026-10-17): over the top within the band of 4 above it the game makes the
    // pyramid his platform for the frame without a landing, and it tilts toward him on the
    // next (the strain-back frame of the metrics), which works only at a low vertical speed;
    // or a touch down on a NUT spot, from which the next frame drops him with no step of
    // his own. A touch that his own speed steps off again is a landing like any, and the
    // stage refuses those (the maintainer, 2026-11-22; until then this move took them:
    // 480,000 a run, none ever caught). Either steps the run's axis toward him instead of
    // toward flat for its frames. Among the sticks on the line in and out of the platform,
    // from none to full, the gentlest that gives one: a hover first, a touch second; the
    // frames are the stick's and, for a touch, the neutral one that drops him.
    const int16_t inYaw = atan2s(-outZ, -outX);
    const int16_t outYaw = atan2s(outZ, outX);
    static constexpr float Magnitudes[7] = { 0.0f, -8.0f, 8.0f, -16.0f, 16.0f, -32.0f, 32.0f }; // negative: back in
    struct Platform
    {
        int frames = 0; // 1 a hover, 2 a touch and the step off it
    };
    auto step = ModifyCompareAdhoc<Platform, std::tuple<int8_t, int8_t>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            if (iteration >= 7)
                return false;
            const float magnitude = Magnitudes[iteration];
            params = magnitude == 0.0f ? std::tuple<int8_t, int8_t>(0, 0)
                : std::tuple(Inputs::GetClosestInputByYawHau(magnitude < 0.0f ? inYaw : outYaw, std::fabs(magnitude), camera->yaw));
            return true;
        },
        [&](auto status, int8_t stickX, int8_t stickY) //script
        {
            AdvanceFrameWrite(Inputs(0, stickX, stickY));
            if (MarioDeath::IsDying(*marioState) || marioState->marioObj->platform != pyramid)
                return false;
            if (marioState->action & ACT_FLAG_AIR)
            {
                status->frames = 1;
                return true;
            }
            // The neutral frame after the touch must drop him as a NUT spot does: in the air
            // with the fall's own step already taken (OnNutSpot has why).
            AdvanceFrameWrite(Inputs(0, 0, 0));
            if (MarioDeath::IsDying(*marioState) || !(marioState->action & ACT_FLAG_AIR) || marioState->vel[1] >= 0.0f)
                return false;
            status->frames = 2;
            return true;
        },
        [&](auto incumbent, auto challenger) //comparator
        {
            return challenger->frames < incumbent->frames ? challenger : incumbent;
        },
        [&](auto status) { return status->frames == 1; } //terminator: a hover is the best there is
    );
    return step.executed;
}

bool Scattershot_BitfsScEnding::OnNutSpot()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    // A neutral frame, played and reverted. The game reads Mario's floor before his action.
    // Where the frame's displacement has left him off the platform, a ground action is
    // cancelled to freefall at once and the fall's own step runs on that same frame, so the
    // frame ends with gravity on him: a vertical speed below zero, and a fall's 4 under
    // the speed he had, which a landing keeps (the glossary, "VSC"). A step off the edge
    // by his own speed also ends the frame in freefall, but the ground step was the
    // frame's step and set that speed to 0, and the fall's first step is the next frame's
    // (the maintainer's fourth example at its leave, frame 4443). Where the fall's step
    // left him is not asked. It may land him on the top again, and the spot dropped him
    // all the same (the maintainer, 2026-12-16, of the C-up NUT spot trick: the speed is
    // the proof, not the air). Until that day the frame had to end in the air.
    const float ySpeed = marioState->vel[1];
    return ExecuteAdhoc([&]()
        {
            AdvanceFrameWrite(Inputs(0, 0, 0));
            return marioState->vel[1] < 0.0f && marioState->vel[1] < ySpeed && !MarioDeath::IsDying(*marioState);
        }).executed;
}

bool Scattershot_BitfsScEnding::FallToCatch()
{
    using Fall = BitfsScEndingMetrics::Fall;
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    const auto state = GetMetrics(GetCurrentFrame());
    // From a fall after the departure, off the platform. Or from the last frame before the
    // C-up NUT spot trick's fall (the metric script's cUpNutNext), where the next frame is
    // the fall's first whatever is written on it.
    const bool falling = state.departed && (marioState->action & ACT_FLAG_AIR) != 0 && marioState->marioObj->platform != pyramid;
    if (!falling && !state.cUpNutNext)
        return false;

    // The squish comes on the frame whose face covers Mario with the top more than FloorReach
    // above him. A fall from the edge drops 60 in six air frames and 84 in seven, and the tilt
    // across the edge flattens a step every one of them. So a fall from a brake's leave has to
    // move up the rising edge to be deep enough in time (the maintainer's fourth example,
    // 2026-11-20: 54 units up the edge in six air frames), while the same stick has to slow
    // him to the sweeping edge, and a fall from a dive recover's slow leave needs its hover
    // frames. No one-frame move does this: the frames have to follow each other from the
    // first.
    //
    // So the fall is one move, and it is searched (ROADMAP 4.27, 2026-11-30). Every fall from
    // here is played in the air model on the fall's sticks, and those that end in a catch are
    // collected (BitfsScEndingMetrics::FallSearch has what it keeps and what it drops). Most
    // states have no catch ahead of them, and most of those are refused before any stick is
    // played: seven calls in ten on a run's own calls.
    //
    // The dive in the air is searched with it (ROADMAP 4.27, 2026-12-05). B on a fall is a
    // dive: 15 more speed along his facing, the fall's vertical speed kept. A dive up the
    // rising edge brings Mario under the top sooner, and one down the edge takes him toward
    // the low end, where the edge is the right height sooner. Until that day only a move of
    // one frame pressed B, with a stick on the line in and out of the platform, and a catch
    // after it needed the right stick on every later frame from moves of one frame each: no
    // squish cancel of a run ended in a dive. Now the search plays every stick with B as
    // well, on every frame of a fall, the first and the last alike, so a dive's frame and
    // the sticks before and after it are found together.
    //
    // The landing on a NUT spot is searched with it too (ROADMAP 4.56, 2026-12-16), where
    // its weight asks for it. A fall that lands back on the top is over, but for a landing
    // on a NUT spot: the next frame drops Mario with his falling speed kept, and the fall
    // goes on. The landing's frame is one more on which the pyramid tilts toward him. Until
    // that day such a landing came about by chance alone, 27 squish cancels in twelve runs,
    // since the search dropped every landing.
    //
    // The falls from this frame that end in a catch (BitfsScEndingMetrics::SearchFall has
    // what the search is given). Its sticks are neutral and FallYaws directions from his
    // facing at each of FallMagnitudes, as the game reads them, turned together by an angle
    // taken from where the fall begins, so that two departures do not play the same sticks
    // and no place is left out for lying between two of them. Every search of one frame is
    // then the same search.
    //
    // A shot fires its pellets from one block, so the fall of a departure is asked for
    // again by pellet after pellet. On a departure the fall is the next move from, every
    // pellet asks. There the falls are the metric script's: it searched the frame once,
    // when the shot came to it, and the framework keeps a frame's status for all the
    // shot's pellets (fallNext). On any other frame they are searched here, for this call
    // alone (FallFrom). This script keeps nothing from one call to the next.
    const std::shared_ptr<const Fall> fall = FallFrom(state);
    if (fall == nullptr)
        return false;

    // One of the catches is played, drawn with no place preferred. First whether the fall
    // lands on a NUT spot, where it has catches of both kinds: a landing as often as that
    // landing's weight says, one fall in two at a weight of 1. Then, of the falls with a
    // landing, the frames they land on: every set of frames that has a catch is as likely
    // as any other. Then whether the fall
    // dives, where it has catches of both kinds: a dive as often as the dive's weight says,
    // one fall in two at a weight of 1. Then the frame the dive begins on: every frame that
    // has a catch is as likely as any other, the last as likely as the first (the maintainer,
    // 2026-11-24 and 2026-12-05: a late dive keeps Mario within the squish cancel's stretch
    // of the edge for longer). Then a place along the squish edge: every stretch of
    // FallDrawAlong that has a catch is as likely as any other, the ends of what this fall
    // reaches as likely as its middle, and a dive's catches up the edge as likely as those
    // down it. Then a speed among those the catches at that place have, in steps of
    // FallDrawSpeed. Then one of the catches left. The catches come in that order (Fall),
    // so that each of these is a run of them within the one before.
    const std::vector<Fall::Catch>* catches = &fall->catches;
    // The catches less those the game has refused: a copy, made at the first refusal.
    std::vector<Fall::Catch> left;
    // What a catch is drawn by, level by level: the frames it lands on a NUT spot on, the
    // dive's frame, the place, the speed.
    enum Level { LANDINGS, DIVE_FRAME, PLACE, SPEED, LEVELS };
    auto part = [](const Fall::Catch& found, int level)
    {
        return level == LANDINGS ? int(found.landings) : level == DIVE_FRAME ? found.diveFrame : level == PLACE ? found.place : found.speed;
    };
    // Of the catches from first to last, one of the runs that are equal at a level: each run
    // as likely as another.
    auto drawRun = [&](size_t& first, size_t& last, int level)
    {
        auto same = [&](size_t i, size_t j) { return part((*catches)[i], level) == part((*catches)[j], level); };
        int runs = 0;
        for (size_t i = first; i < last; i++)
            runs += i == first || !same(i, i - 1) ? 1 : 0;
        int wanted = int(GetTempRng() % uint64_t(runs));
        size_t begin = first;
        for (size_t i = first + 1; i <= last; i++)
        {
            if (i < last && same(i, i - 1))
                continue;
            if (wanted-- == 0)
            {
                first = begin;
                last = i;
                return;
            }
            begin = i;
        }
    };

    // The catch is played, and the game is asked whether the next frame squishes him, a
    // neutral frame played and reverted. The search's squish is the game's own test on the
    // model's pyramid, and the game agreed on every catch of the runs measured (ROADMAP
    // 4.27). Should it refuse one, that one is dropped and the next is drawn at the same
    // place while that place has one, of the falls that land on the same frames and dive
    // on the same frame, so that a place with few catches, as the ends of the stretch are,
    // is not passed over for it.
    bool refused = false;
    uint32_t refusedLandings = 0;
    int refusedDive = 0;
    int refusedPlace = 0;
    for (int attempt = 0; attempt < FallAttempts && !catches->empty(); attempt++)
    {
        size_t first = 0;
        size_t last = catches->size();
        if (refused)
        {
            auto there = [&](size_t i)
            {
                return (*catches)[i].landings == refusedLandings && (*catches)[i].diveFrame == refusedDive && (*catches)[i].place == refusedPlace;
            };
            while (first < last && !there(first))
                first++;
            size_t end = first;
            while (end < last && there(end))
                end++;
            if (first < end)
                last = end;
            else
            {
                first = 0;
                refused = false;
            }
        }
        if (!refused)
        {
            // The falls that do not land on a NUT spot come first in the order. Where both
            // kinds have a catch, that landing's weight says how often a fall with one is
            // drawn. Then the frames it lands on, each set of them as likely as another.
            size_t lands = 0;
            while (lands < last && (*catches)[lands].landings == 0)
                lands++;
            if (lands > 0 && lands < last)
            {
                const double share = _args.weightAirNutSpot / (1.0 + _args.weightAirNutSpot);
                if (double(GetTempRng() % 1000000) < share * 1000000.0)
                    first = lands;
                else
                    last = lands;
            }
            if ((*catches)[first].landings != 0)
                drawRun(first, last, LANDINGS);
            // The falls that do not dive come first among those left. Where both kinds have
            // a catch, the dive's weight says how often the dive is drawn.
            size_t dives = first;
            while (dives < last && (*catches)[dives].diveFrame == 0)
                dives++;
            if (dives > first && dives < last)
            {
                const double share = _args.weightAirDive / (1.0 + _args.weightAirDive);
                if (double(GetTempRng() % 1000000) < share * 1000000.0)
                    first = dives;
                else
                    last = dives;
            }
            drawRun(first, last, DIVE_FRAME);
            drawRun(first, last, PLACE);
        }
        drawRun(first, last, SPEED);
        const size_t index = first + size_t(GetTempRng() % uint64_t(last - first));
        const Fall::Catch found = (*catches)[index];
        const bool caught = ModifyAdhoc([&]()
            {
                for (int frame = 0; frame < found.frames; frame++)
                {
                    // B on the dive's frame and on no other: a dive reads no button.
                    const std::pair<int8_t, int8_t>& input = fall->inputs[fall->paths[found.path][size_t(frame)]];
                    const uint16_t buttons = frame + 1 == found.diveFrame ? Buttons::B : 0;
                    const float ySpeed = marioState->vel[1];
                    AdvanceFrameWrite(Inputs(buttons, input.first, input.second));
                    if (MarioDeath::IsDying(*marioState))
                        return false;
                    // The frame after a landing on a NUT spot: the fall went on, so a fall's
                    // step took its 4 off the vertical speed he landed with (the glossary,
                    // "VSC"). That holds where the frame lands him on a NUT spot again, a
                    // chain, as where it ends in the air. A Mario who stays landed has that
                    // speed set to 0. So has one whom the landing's own speed steps off the
                    // edge, though his frame ends in the air as well: no NUT spot, and no
                    // fall of this search's.
                    if (frame > 0 && ((found.landings >> (frame - 1)) & 1) != 0 && !(marioState->vel[1] < ySpeed))
                        return false;
                    // A frame the search has landing on a NUT spot: he is on the top, in the
                    // fall's landing, and the next frame is to drop him.
                    if ((found.landings >> frame) & 1)
                    {
                        if (marioState->action != ACT_FREEFALL_LAND || marioState->marioObj->platform != pyramid)
                            return false;
                        continue;
                    }
                    if (!(marioState->action & ACT_FLAG_AIR))
                        return false;
                }
                // The catch's Mario is one the bully knocks back, as the search asked of it.
                if (BitfsScEndingMetrics::Attacks(marioState->action, marioState->forwardVel))
                    return false;
                return ExecuteAdhoc([&]()
                    {
                        AdvanceFrameWrite(Inputs(0, 0, 0));
                        return marioState->action == ACT_SQUISHED;
                    }).executed;
            }).executed;
        if (caught)
            return true;
        refused = true;
        refusedLandings = found.landings;
        refusedDive = found.diveFrame;
        refusedPlace = found.place;
        if (catches != &left)
        {
            left = fall->catches;
            catches = &left;
        }
        left.erase(left.begin() + std::ptrdiff_t(index));
    }
    return false;
}
