#include <Scattershot_BitfsDr.hpp>
#include <BitFsObjects.hpp>
#include <MarioDeath.hpp>
#include <MarioXzVelocity.hpp>
#include <Sm64ActionNames.hpp>
#include <ScriptMath.hpp>
#include <limits>

void Scattershot_BitfsDr::SelectMovementOptions()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    AddRandomMovementOption(
        {
            {BasicMoves::MAX_MAGNITUDE, 4},
            {BasicMoves::ZERO_MAGNITUDE, 0},
            {BasicMoves::SAME_MAGNITUDE, 0},
            {BasicMoves::RANDOM_MAGNITUDE, 1}
        });

    AddRandomMovementOption(
        {
            {BasicMoves::MATCH_FACING_YAW, 1},
            {BasicMoves::ANTI_FACING_YAW, 2},
            {BasicMoves::SAME_YAW, 4},
            {BasicMoves::RANDOM_YAW, 16}
        });

    AddRandomMovementOption(
        {
            {BasicMoves::SAME_BUTTONS, 0},
            {BasicMoves::NO_BUTTONS, 0},
            {BasicMoves::RANDOM_BUTTONS, 10}
        });

    auto state = GetMetrics(GetCurrentFrame());
    switch (state.phase)
    {
        case BitfsDrMetrics::Phase::INITIAL:
            // From the rest, only a frame that keeps the pyramid stepping on both axes
            // conserves the adjusted remainder error; a random stick does so about one frame
            // in three, so the first leg is a scripted move with random deviations. With a
            // handover above the rest's tilt, the frames after the first run into the corner
            // by the leads (LeadRun_1f toward the corner) until the tilt is there.
            if (Handover())
                AddRandomMovementOption(
                    {
                        {CustomMoves::NO_SCRIPT, 6},
                        {CustomMoves::FIRST_LEG, 2},
                        {CustomMoves::LEAD_RUN, 2}
                    });
            else
                AddRandomMovementOption(
                    {
                        {CustomMoves::NO_SCRIPT, 1},
                        {CustomMoves::FIRST_LEG, 9}
                    });
            break;

        case BitfsDrMetrics::Phase::RUN_DOWNHILL:
            // The swings are steered by the leads, not the downhill angle (LeadRun_1f; ROADMAP
            // 4.6): the downhill-angle moves run one lead dry and the swing dies at its turn,
            // from the rest and in every later oscillation alike (the per-pass census). The
            // uphill turn stays as the frame that drops the speed and moves the phase on; a
            // handover's own first swing keeps the old moves it was measured with.
            // A turnaround is offered straight from the run when the last frame ran uphill,
            // the one frame the validation lets a turnaround begin from, and on the first
            // swing from any frame (the validation's exemption, below).
            {
                bool canTurnAround = marioState->action == ACT_WALKING && marioState->forwardVel > 16.0f
                    && (state.ranUphill || state.currentCrossing == 1);
                // The first swing's reversal is its needle (the census of 2026-10-04, ROADMAP 4.6):
                // it must come within a frame or two of the leg's end, an uphill frame then the
                // turnaround while the speed is still over the turnaround's 16, before the lead
                // steering carries Mario out to the +x side, where no crossing comes before the
                // sinking end is under him. So the first swing draws the uphill turn and the
                // turnaround as often as the run, where the later swings keep the run's weight
                // (three times in four against the run was measured no better: 16 plain runs
                // 7 full first oscillations against 9).
                bool firstSwing = state.currentCrossing == 1;
                // After a crossing the run the metric's probe measured, downhill at the
                // minimum angle from the facing, is a move beside the lead run (the
                // maintainer, 2026-10-19: the roots are ranked by that probed run, so the
                // search should be able to make it). The later swings' weights are the
                // config's (BitfsDrMoveWeights); the first swing keeps its measured own.
                // The targeted swing (TargetCrossing) from any walking frame over the
                // turnaround's 16, the later swings only.
                bool canTarget = !firstSwing && marioState->action == ACT_WALKING && marioState->forwardVel > 16.0f;
                // The run out up the axis (RunUpAxis_1f; the maintainer, 2026-11-21): from
                // the crossing's own frame on, as the example movies turn uphill at once.
                // Its first frame takes speed, which moves the phase on to the uphill one.
                // The first oscillation draws it as often as the lead run (ROADMAP 4.45). The
                // two set up different way backs. The lead run keeps the two leads alike,
                // and on the way back the axis that is flattening reverses first, which
                // raises the tilt for a frame or two. The run up the axis makes that axis's
                // lead the longer one, so the other axis reverses first or with it, and the
                // tilt holds or drops. From a hand-over at a tilt of 0.52 to 0.60 the first
                // kind gives the most crossings. From the committed 0.68 a crossing at a
                // higher tilt is too low over the lava for the end clearance rule, and
                // nearly every crossing the pass keeps comes from the second kind.
                // The dive recover turn (DiveRecoverTurn; the maintainer, 2026-12-02) from any
                // walking frame at the dive's speed or more, the later oscillations only.
                if (state.currentCrossing > 1 || !Handover())
                    AddRandomMovementOption(
                        {
                            {CustomMoves::LEAD_RUN, firstSwing ? 4 : _moves.leadRun},
                            {CustomMoves::PROBE_RUN, firstSwing ? 0 : _moves.probeRun},
                            {CustomMoves::TURN_UPHILL, marioState->forwardVel <= 16.0f ? 0 : (firstSwing ? 4 : _moves.turnUphill)},
                            {CustomMoves::TURN_AROUND, canTurnAround ? (firstSwing ? 4 : _moves.turnAround) : 0},
                            {CustomMoves::TARGET_CROSSING, canTarget ? _moves.targetCrossing : 0},
                            {CustomMoves::RUN_UP_AXIS, firstSwing ? 4 : _moves.runUpAxis},
                            {CustomMoves::DIVE_RECOVER, canTarget && marioState->forwardVel >= DiveSpeed ? _moves.diveRecover : 0.0}
                        });
                else
                    AddRandomMovementOption(
                        {
                            {CustomMoves::NO_SCRIPT, 0},
                            {CustomMoves::RUN_DOWNHILL_MIN, 5},
                            {CustomMoves::TURN_UPHILL, marioState->forwardVel <= 16.0f ? 0 : 1},
                            {CustomMoves::TURN_AROUND, canTurnAround ? 1 : 0}
                        });
            }
            break;

        case BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING:
        {
            // The way back. The frame the turnaround stops on may face Mario down the slope
            // (FaceDownSlope_1f), and a frame after it may keep his facing (KeepFacing_1f),
            // beside the two runs toward the chord's far end; the later swings only (the
            // maintainer, 2026-11-21). At weight 0 neither is in the draw.
            // The first oscillation's way back ends on the planned crossing (PlanCrossing;
            // ROADMAP 4.45): once both leads are within its reach it is drawn as often as
            // the two runs together.
            bool laterSwing = state.currentCrossing > 1;
            bool stopping = marioState->action == ACT_TURNING_AROUND;
            bool running = marioState->action == ACT_FINISH_TURNING_AROUND || marioState->action == ACT_WALKING;
            bool canPlanCrossing = state.currentCrossing == 1 && running && CrossingInReach(PlanCrossingFrames);
            AddRandomMovementOption(
                {
                    {CustomMoves::RUN_DOWNHILL_MIN, 1},
                    {CustomMoves::RUN_DOWNHILL, 1},
                    {CustomMoves::FACE_DOWN_SLOPE, laterSwing && stopping ? _moves.faceDownSlope : 0.0},
                    {CustomMoves::KEEP_FACING, laterSwing && running ? _moves.keepFacing : 0.0},
                    {CustomMoves::PLAN_CROSSING, canPlanCrossing ? 2.0 : 0.0}
                });
            break;
        }

        case BitfsDrMetrics::Phase::TURN_UPHILL:
        {
            auto prevState = GetMetrics(GetCurrentFrame() - 1);
            bool avoidDoubleTurnaround = prevState.marioAction == ACT_FINISH_TURNING_AROUND && state.marioAction == ACT_WALKING;
            bool firstSwing = state.currentCrossing == 1; // the first swing's turnaround as often as the run (see RUN_DOWNHILL)

            // With the run up the axis on, the later swings draw the uphill-turn phase by the
            // config's weights, as the run phase does: the lead run, the frame up the axis,
            // the turnaround and the targeted move. The run out is then as long as the search
            // makes it, a state saved after every frame and the turnaround drawn from any of
            // them. The turnaround only after a frame that ran uphill, so that it takes speed
            // at the game's full 4.9 a frame from its first frame (the maintainer,
            // 2026-11-21); after a frame that gained speed it takes 3.1.
            // The running loop (RunningLoop; the maintainer, 2026-12-02) is drawn where the
            // turnaround is, on the later oscillations: its first frames are a turnaround's.
            // The dive recover turn is drawn here too, as in the run's first phase.
            if (!firstSwing && _moves.runUpAxis > 0)
            {
                bool canTurnAround = state.marioAction == ACT_WALKING && !avoidDoubleTurnaround && marioState->forwardVel > 16.0f && state.ranUphill;
                bool canTarget = state.marioAction == ACT_WALKING && !avoidDoubleTurnaround && marioState->forwardVel > 16.0f;
                AddRandomMovementOption(
                    {
                        {CustomMoves::LEAD_RUN, _moves.leadRun},
                        {CustomMoves::TURN_AROUND, canTurnAround ? _moves.turnAround : 0},
                        {CustomMoves::TARGET_CROSSING, canTarget ? _moves.targetCrossing : 0},
                        {CustomMoves::RUN_UP_AXIS, _moves.runUpAxis},
                        {CustomMoves::RUNNING_LOOP, canTurnAround ? _moves.runningLoop : 0.0},
                        {CustomMoves::DIVE_RECOVER, canTarget && marioState->forwardVel >= DiveSpeed ? _moves.diveRecover : 0.0}
                    });
                break;
            }

            // A later oscillation's turnaround is drawn only after a frame that ran uphill
            // here too, the frame the validation lets it begin from (ROADMAP 4.26); the
            // first oscillation's from any frame.
            if (state.currentCrossing > 1 || !Handover())
            {
                bool canTurnAround = state.marioAction == ACT_WALKING && !avoidDoubleTurnaround && (firstSwing || state.ranUphill);
                AddRandomMovementOption(
                    {
                        {CustomMoves::LEAD_RUN, firstSwing ? 5 : 10},
                        {CustomMoves::RUN_UP_AXIS, firstSwing ? 5 : 0}, // the first oscillation's run out up the axis, as often as its lead run (see RUN_DOWNHILL)
                        {CustomMoves::TURN_AROUND, canTurnAround ? (firstSwing ? 5 : 1) : 0},
                        {CustomMoves::TARGET_CROSSING, !firstSwing && state.marioAction == ACT_WALKING && marioState->forwardVel > 16.0f && !avoidDoubleTurnaround ? _moves.targetCrossing : 0},
                        {CustomMoves::RUNNING_LOOP, !firstSwing && canTurnAround && marioState->forwardVel > 16.0f ? _moves.runningLoop : 0.0},
                        {CustomMoves::DIVE_RECOVER, !firstSwing && state.marioAction == ACT_WALKING && !avoidDoubleTurnaround && marioState->forwardVel >= DiveSpeed ? _moves.diveRecover : 0.0}
                    });
            }
            else
                AddRandomMovementOption(
                    {
                        {CustomMoves::NO_SCRIPT, 0},
                        {CustomMoves::TURN_UPHILL, 10},
                        {CustomMoves::RUN_FORWARD, 0},
                        {CustomMoves::TURN_AROUND, state.marioAction != ACT_WALKING || avoidDoubleTurnaround ? 0 : 1},
                        {CustomMoves::PBD, 0}
                    });
            break;
        }

        case BitfsDrMetrics::Phase::TURN_AROUND:
            AddMovementOption(CustomMoves::TURN_AROUND);
            break;

        case BitfsDrMetrics::Phase::ATTEMPT_DR:
            AddMovementOption(CustomMoves::NO_SCRIPT);
            break;

        case BitfsDrMetrics::Phase::QUICKTURN:
            AddMovementOption(CustomMoves::QUICKTURN);
            break;

        default:
            AddMovementOption(CustomMoves::NO_SCRIPT);
    }
}

bool Scattershot_BitfsDr::ApplyMovement()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    auto state = GetMetrics(GetCurrentFrame());

    // Scripts
    if (!CheckMovementOptions(CustomMoves::NO_SCRIPT))
    {
        if (CheckMovementOptions(CustomMoves::REWIND))
        {
            int64_t currentFrame = GetCurrentFrame();
            int maxRewind = int((currentFrame - config.StartFrame) / 2);
            int rewindFrames = (GetTempRng() % 100) * maxRewind / 100;
            Load(currentFrame - rewindFrames);
        }

        // A one-frame move that finds no frame keeping the pyramid stepping (StepFrame) ends
        // the pellet: the state has no continuation that conserves the error.
        if (CheckMovementOptions(CustomMoves::RUN_DOWNHILL_MIN))
            return RunDownhill_1f();
        else if (CheckMovementOptions(CustomMoves::RUN_DOWNHILL))
            return RunDownhill_1f(false);
        else if (CheckMovementOptions(CustomMoves::PBD) && Pbd())
            return true;
        else if (CheckMovementOptions(CustomMoves::TURN_UPHILL))
        {
            if (state.phase == BitfsDrMetrics::Phase::TURN_UPHILL && (GetTempRng() % 4) == 0)
            {
                int64_t intendedYaw = marioState->faceAngle[1] + ((GetTempRng() % 2048) - 1024);
                return StepFrame(int16_t(intendedYaw), 32);
            }
            return TurnUphill_1f();
        }
        else if (CheckMovementOptions(CustomMoves::RUN_FORWARD) && RunForwardThenTurnAround())
            return true;
        else if (CheckMovementOptions(CustomMoves::TARGET_CROSSING))
            return TargetCrossing();
        else if (CheckMovementOptions(CustomMoves::RUNNING_LOOP))
            return RunningLoop();
        else if (CheckMovementOptions(CustomMoves::DIVE_RECOVER))
            return DiveRecoverTurn();
        else if (CheckMovementOptions(CustomMoves::TURN_AROUND))
        {
            TurnAround();
            if (marioState->action == ACT_FINISH_TURNING_AROUND)
                Rollback(GetCurrentFrame() - 1);
            return true;
        }
        else if (CheckMovementOptions(CustomMoves::QUICKTURN) && Quickturn())
            return true;
        else if (CheckMovementOptions(CustomMoves::FIRST_LEG))
            return FirstLeg_1f(); // no random frame when no stick leads: the pellet ends
        else if (CheckMovementOptions(CustomMoves::PROBE_RUN))
            return ProbeRun_1f();
        else if (CheckMovementOptions(CustomMoves::LEAD_RUN))
            return LeadRun_1f(state.phase == BitfsDrMetrics::Phase::INITIAL);
        else if (CheckMovementOptions(CustomMoves::RUN_UP_AXIS))
            return RunUpAxis_1f();
        else if (CheckMovementOptions(CustomMoves::FACE_DOWN_SLOPE))
            return FaceDownSlope_1f();
        else if (CheckMovementOptions(CustomMoves::KEEP_FACING))
            return KeepFacing_1f();
        else if (CheckMovementOptions(CustomMoves::PLAN_CROSSING))
            return PlanCrossing();
    }

    /*
    if (marioState->action != ACT_FINISH_TURNING_AROUND && GetTempRng() % 2 == 0)
    {
        int64_t intendedYaw = marioState->faceAngle[1] + 0x8000;
        auto stick = Inputs::GetClosestInputByYawHau(intendedYaw, 32, camera->yaw);
        AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
        return true;
    }
    */

    // Random input
    return StepInputs(RandomInputs(
        {
            {Buttons::A, 0},
            {Buttons::B, marioState->action == ACT_DIVE_SLIDE ? 1 : 0},
            {Buttons::Z, 0},
            {Buttons::C_UP, 0}
        }));
}

BinaryStateBin<16> Scattershot_BitfsDr::GetStateBin()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    auto metrics = GetMetrics(GetCurrentFrame());

    int actionValue;
    switch (marioState->action)
    {
        case ACT_BRAKING: actionValue = 0; break;
        case ACT_DIVE: actionValue = 1; break;
        case ACT_DIVE_SLIDE: actionValue = 2; break;
        case ACT_FORWARD_ROLLOUT: actionValue = 3; break;
        case ACT_FREEFALL_LAND_STOP: actionValue = 4; break;
        case ACT_FREEFALL: actionValue = 5; break;
        case ACT_FREEFALL_LAND: actionValue = 6; break;
        case ACT_TURNING_AROUND: actionValue = 7; break;
        case ACT_FINISH_TURNING_AROUND: actionValue = 8; break;
        case ACT_WALKING: actionValue = 9; break;
        case ACT_DECELERATING: actionValue = 10; break;
        case ACT_IDLE: actionValue = 11; break;
        default: actionValue = 12;
    }

    int phaseValue;
    switch (metrics.phase)
    {
        case BitfsDrMetrics::Phase::INITIAL: phaseValue = 0; break;
        case BitfsDrMetrics::Phase::ATTEMPT_DR: phaseValue = 1; break;
        case BitfsDrMetrics::Phase::QUICKTURN: phaseValue = 2; break;
        case BitfsDrMetrics::Phase::RUN_DOWNHILL: phaseValue = 3; break;
        case BitfsDrMetrics::Phase::TURN_AROUND: phaseValue = 4; break;
        case BitfsDrMetrics::Phase::TURN_UPHILL: phaseValue = 5; break;
        case BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING: phaseValue = 6; break;
        default: phaseValue = 7;
    }
        
    Object* pyramid = Pyramid();
    float xMin = pyramid->oPosX - SearchHalfExtent;
    float xMax = pyramid->oPosX + SearchHalfExtent;
    float zMin = pyramid->oPosZ - SearchHalfExtent;
    float zMax = pyramid->oPosZ + SearchHalfExtent;

    float xPosValue = std::clamp(marioState->pos[0], xMin, xMax);
    float zPosValue = std::clamp(marioState->pos[2], zMin, zMax);
        
    uint8_t bitCursor = 0;
    BinaryStateBin<16> state;

    if (metrics.initialized && metrics.reachedNormRegime && metrics.phase > BitfsDrMetrics::Phase::INITIAL)
    {
        state.AddValueBits(bitCursor, 2, 0);
        state.AddValueBits(bitCursor, 4, actionValue);
        state.AddValueBits(bitCursor, 3, phaseValue);
        state.AddValueBits(bitCursor, 4, std::clamp(metrics.currentCrossing, 0, 15));
        state.AddRegionBitsByRegionSize(bitCursor, 10, xPosValue, xMin, xMax, 5.0f);
        state.AddRegionBitsByRegionSize(bitCursor, 10, zPosValue, zMin, zMax, 5.0f);
        //state.AddValueBits(bitCursor, 13, std::abs(marioState->faceAngle[1]) >> 4);
        state.AddRegionBitsByNRegions(bitCursor, 7, int(marioState->faceAngle[1]), -32768, 32767, 32);

        if (metrics.currentCrossing > 0)
        {
            // The last crossing's normal, to half a step an axis. The zero bit before it is
            // where a second layout was once switched in (the window check that the one-cell
            // rule replaced, 2026-11-23); it stays so that a seed's run bins as it did.
            state.AddValueBits(bitCursor, 1, 0);
            state.AddRegionBitsByRegionSize(bitCursor, 8, metrics.crossingData.rbegin()->nZ, -0.7f, 0.7f, 0.005f);
            state.AddRegionBitsByRegionSize(bitCursor, 8, metrics.crossingData.rbegin()->nX, -0.7f, 0.7f, 0.005f);

            int framesSinceCrossing = std::clamp(int(GetCurrentFrame() - metrics.crossingData.rbegin()->frame), 0, 63);
            if (metrics.phase == BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING)
                state.AddValueBits(bitCursor, 6, framesSinceCrossing);
        }
    }
    else
    {
        // Below the regime, the first swing from the rest. Its state is the two leads (the goal
        // past the normal on each axis, which the crossing spends to the frame) and the tilt's
        // progress as much as Mario's cell, and a bin of the cell, four yaw quarters, the action
        // and the phase kept one owner, the fastest, for lineages whose crossing differs by a
        // frame: the first oscillation came one run in two under any weights, speed floor,
        // root set, budget or thread count, the table saturating near 3,400 blocks with
        // 10,000 shots unspent (2026-10-04, ROADMAP 4.6). So the bin also holds the yaw in 32
        // regions, the speed in 2-unit regions, the z normal (a step a frame) and both leads in
        // 0.005 regions.
        state.AddValueBits(bitCursor, 2, 1);
        state.AddValueBits(bitCursor, 4, actionValue);
        state.AddValueBits(bitCursor, 3, phaseValue);
        state.AddRegionBitsByRegionSize(bitCursor, 8, xPosValue, xMin, xMax, 5.0f);
        state.AddRegionBitsByRegionSize(bitCursor, 8, zPosValue, zMin, zMax, 5.0f);
        state.AddRegionBitsByNRegions(bitCursor, 7, int(marioState->faceAngle[1]), -32768, 32767, 32);
        state.AddRegionBitsByRegionSize(bitCursor, 5, std::clamp(marioState->forwardVel, 0.0f, 63.9f), 0.0f, 64.0f, 2.0f);
        state.AddRegionBitsByRegionSize(bitCursor, 8, std::clamp(pyramid->oTiltingPyramidNormalZ, -0.68f, 0.599f), -0.68f, 0.6f, 0.005f);
        float leadX, leadZ;
        Leads(marioState, pyramid, 0, 0, leadX, leadZ);
        state.AddRegionBitsByRegionSize(bitCursor, 5, std::clamp(leadX, 0.0f, 0.159f), 0.0f, 0.16f, 0.005f);
        state.AddRegionBitsByRegionSize(bitCursor, 5, std::clamp(leadZ, 0.0f, 0.159f), 0.0f, 0.16f, 0.005f);
    }

    return state;
}

bool Scattershot_BitfsDr::ValidateState()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    // A dying Mario is a failed lineage (MarioDeath.hpp): the death is never played out.
    if (MarioDeath::IsDying(*marioState))
        return false;

    // Position sanity check: near the platform, and not above where it could carry him
    if (std::fabs(marioState->pos[0] - pyramid->oPosX) > SearchHalfExtent)
        return false;

    if (std::fabs(marioState->pos[2] - pyramid->oPosZ) > SearchHalfExtent)
        return false;

    if (marioState->pos[1] > pyramid->oPosY + 465.0f)
        return false;

    // Quadrant check
    //if (pyramid->oTiltingPyramidNormalZ < -.15 || pyramid->oTiltingPyramidNormalX > 0.15)
    //    return false;

    // Action check
    if (marioState->action != ACT_BRAKING && marioState->action != ACT_DIVE && marioState->action != ACT_DIVE_SLIDE &&
        marioState->action != ACT_FORWARD_ROLLOUT && marioState->action != ACT_FREEFALL_LAND_STOP && marioState->action != ACT_FREEFALL &&
        marioState->action != ACT_FREEFALL_LAND && marioState->action != ACT_TURNING_AROUND &&
        marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
    {
        return false;
    }

    if (marioState->action == ACT_FREEFALL && marioState->vel[1] > -20.0)
        return false; //freefall without having done nut spot chain

    if (marioState->floorHeight > LavaHeight && marioState->pos[1] > marioState->floorHeight + 4 && marioState->vel[1] != 22.0)
        return false; //above pyra by over 4 units

    if (marioState->floorHeight == LavaHeight && marioState->action != ACT_FREEFALL)
        return false; //diving/dring above lava

    // Over the lava by at least minLavaClearance: lower, on a sinking end, the surface is under
    // Mario before the swing can leave it (the first swing's trap: the leg's populations run
    // downhill to the +z end and drown there about one run in two, 2026-10-03).
    if (marioState->pos[1] - LavaHeight < _normalSpecsDto.minLavaClearance)
        return false;

    // Double turnaround (ideally should prevent this in movement choices)
    if (marioState->action == ACT_WALKING && marioState->forwardVel < 0)
        return false;

    // Check custom metrics
    float xNorm = pyramid->oTiltingPyramidNormalX;
    float zNorm = pyramid->oTiltingPyramidNormalZ;
    auto state = GetMetrics(GetCurrentFrame());
    auto lastFrameState = GetMetrics(GetCurrentFrame() - 1);

    // The first swing leaves the end the leg ran to: Mario's progress toward the swing's
    // target, the chord's far end, may not fall more than maxRetreat below the leg's end. The
    // leg ends on the sinking end and downhill is toward it; the search shoots every block
    // alike, so a population that runs on there fills the table, drowns at the lava, and
    // starves the lineage that turned (the first oscillation's one run in two, 2026-10-03).
    if (state.phase != BitfsDrMetrics::Phase::INITIAL && state.currentCrossing == 1 && _normalSpecsDto.maxRetreat != INFINITY)
    {
        float toTargetX = gSineTable[uint16_t(state.roughTargetAngle) >> 4];
        float toTargetZ = gCosineTable[uint16_t(state.roughTargetAngle) >> 4];
        float progress = (marioState->pos[0] - state.legEndX) * toTargetX + (marioState->pos[2] - state.legEndZ) * toTargetZ;
        if (progress < -_normalSpecsDto.maxRetreat)
            return false;
    }

    //Herd to correct quadrant initially
    //if (!state.reachedNormRegime && marioState->pos[0] >= -2000.0f)
    //    return false;

    // The stage's rule for the tilt (TiltPasses; the config's tiltRule): the three floors,
    // which are the regime's, the one below the rest's own tilt and, below the regime, the
    // climb; or the window rule, as the final oscillation stage has it (the maintainer,
    // 2026-12-01 and 02).
    auto rest = GetMetrics(state.initialFrame);
    if (state.phase != BitfsDrMetrics::Phase::INITIAL
        && !TiltPasses(state, fabs(rest.pyraNormX) + fabs(rest.pyraNormZ), _normalSpecsDto))
        return false;

    // One direction per oscillation (the maintainer, 2026-10-17): the first crossing's is
    // the leg's, which the rest's normal fixes (FirstCrossingAngle), and the crossings
    // alternate from it. A crossing the count skipped, within minOscillationFrames of the
    // one before, would turn every crossing after it the other way, so it ends the lineage;
    // and a counted crossing must head its oscillation's way. So no pass explores the other
    // direction: the stage settles the last pass's direction at its start and the rewind's
    // parity holds. (The leg's end raises the crossing count from the initial phase and is
    // not a crossing.)
    if (state.phase != BitfsDrMetrics::Phase::INITIAL && lastFrameState.phase != BitfsDrMetrics::Phase::INITIAL
        && state.currentCrossing > lastFrameState.currentCrossing)
    {
        if (state.currentOscillation == lastFrameState.currentOscillation)
            return false;
        const int16_t first = FirstCrossingAngle(rest.pyraNormX, rest.pyraNormZ, _quadrant);
        if (state.roughTargetAngle != CrossingAngle(first, state.currentOscillation, _quadrant))
            return false;
    }

    // A pass explores up to the crossing that reaches its oscillation, its solution; the
    // frames after it are the next pass's: the run to the chord's end, the turnaround and
    // the swing back, which heads the other way (the maintainer, 2026-10-17: no pass explores
    // both directions). The leg's pass runs its first swing up to the first crossing. A
    // root filled in from an earlier aligned pool crosses once too, to its own next
    // oscillation (PassCrossing).
    if (_targetOscillation >= 0 && state.phase != BitfsDrMetrics::Phase::INITIAL
        && (state.currentOscillation > _targetOscillation
            || (_targetOscillation > 0 && PassCrossing(state.currentOscillation, _targetOscillation)
                && lastFrameState.currentOscillation == state.currentOscillation)))
        return false;

    // The tilt stays in the corner's quadrant, each axis at least minAxis (the fixer
    // guarantees the rest's lattice steps reversibly from its minNormal on, and short of it
    // the search roams the platform instead of swinging across the corner)
    if (state.phase != BitfsDrMetrics::Phase::INITIAL
        && (xNorm * float(_cornerSignX) < _normalSpecsDto.minAxis || zNorm * float(_cornerSignZ) < _normalSpecsDto.minAxis))
        return false;

    // A turnaround is uphill throughout (the maintainer, 2026-09-26 and 2026-11-21; ROADMAP
    // 4.26): the frame before it ran uphill, and so does every frame Mario slows on. While
    // he faces uphill a turnaround takes 4.9 of speed a frame, the most the game takes;
    // while he faces downhill it takes 3.1 and lasts up to three frames longer. His
    // facing is fixed while he slows and the pyramid keeps tilting under him, so a
    // turnaround that began uphill can come to face downhill. The turnaround's move plays
    // all of its frames, and a state is checked only where a move ends, so the rule reads
    // a metric that carries the answer from frame to frame (turnaroundUphill). Until
    // 2026-11-22 it read the one frame before the state, which is the frame the
    // turnaround began from only when the move ended on its first frame. The chord's ends
    // are uphill for a swing that starts at a crossing, the lagging normal keeping the
    // platform tilted toward the end just left, so the oscillation's own turnarounds can
    // pass; a lineup's, from a downhill run, does not (ROADMAP 4.6). Not the first
    // swing's: it starts at the rest's equilibrium, where the normal has no lag and the
    // chord ahead is level and then downhill, so no frame on it ran uphill, and under the
    // rule the lineages left the chord to find one and ran into the lava or the quadrant
    // floor (the census of 2026-10-04). Free to turn from any frame, the first swing
    // crosses like the later ones: 16 plain runs of 16 full against 6 (the maintainer,
    // 2026-10-04).
    if (marioState->action == ACT_TURNING_AROUND && state.phase != BitfsDrMetrics::Phase::INITIAL
        && !state.turnaroundUphill && state.currentCrossing > 1)
        return false;

    // (Not on the first swing, which may reverse by walking at any speed; the maintainer,
    // 2026-09-25.)
    if (state.phase == BitfsDrMetrics::Phase::TURN_UPHILL && marioState->forwardVel <= 16.0f && state.currentCrossing > 1)
        return false;

    // Gain speed each crossing where speedRule compares (in the regime, in the committed
    // config), and the crossing's normal at least minCrossingAxisDiff further along one axis
    // than the other (the maintainer, 2026-10-10; ROADMAP 4.12): on the crossings this pass
    // makes (PassCrossing); an input's crossings passed their own stage's rules (the
    // maintainer, 2026-10-18). A lineage's last crossing is its oscillation's, the count
    // rising once a crossing.
    if (PassCrossing(state.currentOscillation, _targetOscillation)
        && !BitfsDrMetrics::ValidateCrossingData(state, _normalSpecsDto.minMajor, _normalSpecsDto.minCrossingAxisDiff, _normalSpecsDto.speedRule, _normalSpecsDto.speedGates))
        return false;

    // The first crossing at least the speed asked for (the leg's end is crossingData[0], the
    // first crossing [1]): the ratchet above climbs from it.
    if (_minFirstCrossingSpeed > 0.0f && state.crossingData.size() >= 2 && state.crossingData[1].speed < _minFirstCrossingSpeed)
        return false;

    // Conserve the adjusted remainder error exactly, on both axes, from the equilibrium frame
    // on: the oscillations must hand the setup the error the fixer set. A tilt short of a full
    // step snaps the normal to the goal and moves it by thousands of ULPs; a full step keeps
    // it only when 0.01f added to the normal takes away exactly, which across a float binade
    // (0.25, 0.5) holds for half of the values a rest can take, so the fixer rests on one whose
    // lattice steps reversibly over the range the oscillations use (BitFsAreFixer::StepsReversibly).
    if (GetCurrentFrame() - state.initialFrame >= 2)
    {
        auto initialState = GetMetrics(state.initialFrame + 1);
        if (state.adjustedRemainderError[0] != initialState.adjustedRemainderError[0])
            return false;

        if (state.adjustedRemainderError[2] != initialState.adjustedRemainderError[2])
            return false;
    }

    return true;
}

float Scattershot_BitfsDr::GetStateFitness()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    auto state = GetMetrics(GetCurrentFrame());
    if (state.initialized)
    {
        switch (state.phase)
        {
        case BitfsDrMetrics::Phase::INITIAL:
            // The tilt toward the corner: of two lineups in one bin, the one further along.
            return state.pyraNormX * float(_cornerSignX) + state.pyraNormZ * float(_cornerSignZ);

        case BitfsDrMetrics::Phase::RUN_DOWNHILL:
            return marioState->forwardVel;

        case BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING:
            if (marioState->action == ACT_TURNING_AROUND)
                return 0;
            else
                return marioState->forwardVel;

        case BitfsDrMetrics::Phase::TURN_UPHILL:
        default:
            if (state.crossingData.empty())
                return -float(GetCurrentFrame());

            return float(state.crossingData.rbegin()->frame) - float(GetCurrentFrame());
        }
    }

    return -std::numeric_limits<float>::infinity();
}

std::string Scattershot_BitfsDr::GetCsvLabels()
{
    return std::string("MarioX,MarioY,MarioZ,MarioFYaw,MarioFSpd,MarioXVel,MarioZVel,MarioXzSpd,MarioXzYaw,MarioAction,PlatNormX,PlatNormY,PlatNormZ,Oscillation,Crossing,Phase,XzSum");
}

bool Scattershot_BitfsDr::ForceAddToCsv()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    if (marioState->action == ACT_FORWARD_ROLLOUT || marioState->action == ACT_FREEFALL_LAND_STOP)
        return true;

    return false;
}

std::string Scattershot_BitfsDr::GetCsvRow()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    auto state = GetMetrics(GetCurrentFrame());

    // The action in hex with its name and the phase by name, as the viewer shows them (the
    // maintainer, 2026-10-06).
    char line[400];
    snprintf(line, sizeof(line), "%f,%f,%f,%d,%f,%f,%f,%f,%d,0x%08X (%s),%f,%f,%f,%d,%d,%s,%f",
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
        state.currentOscillation,
        state.currentCrossing,
        BitfsDrMetrics::PhaseName(state.phase),
        state.xzSum); // the tilt, |nX| + |nZ| of the normal above, so a run can be filtered on it

    return std::string(line);
}

bool Scattershot_BitfsDr::IsSolution()
{
    const auto& state = GetMetrics(GetCurrentFrame());
    if (!state.initialized)
        return false;

    if (_targetOscillation == 0)
    {
        // The leg hands over only what the first swing can cross from: the first crossing
        // comes about eleven frames after the leg's end and the sinking end loses about four
        // units a frame meanwhile (the census of 2026-10-04, ROADMAP 4.6).
        return state.phase > BitfsDrMetrics::Phase::INITIAL && state.legEndY - LavaHeight >= _normalSpecsDto.legMinClearance;
    }

    if (!PassCrossing(state.currentOscillation, _targetOscillation))
        return false;

    // A pass's solution is the crossing that reached its oscillation: the frame on which the
    // count rose to the target (or, for a root filled in from an earlier aligned pool, to
    // that root's next oscillation; PassCrossing), persisted as it is, the run it can make
    // from there probed in a sandbox and rolled back (BitfsDrMetrics, maxDownhillSpeed, the
    // solution's downhillPeak: the maintainer's original design, restored 2026-10-19 after
    // a day of persisting the run-out's frames, which the viewer showed as blocks past the
    // crossing). The solution's direction (roughTargetAngle: the chord end the normal steps
    // toward after the crossing, Mario running toward the other) is what the stage's pass
    // parity and the ending read as his heading at the hand-over, and the crossing frame
    // has it (before 2026-10-17 every later block of the lineage was a solution, and the
    // final pass's tilt window, first met some 25 frames after a crossing below it, handed
    // the ending states past the next turnaround, running the other way; ROADMAP 4.12). A
    // crossing comes on a one-frame move (the turnaround is over before the normal
    // reverses), so the block's frame is the crossing's.
    if (GetMetrics(GetCurrentFrame() - 1).currentOscillation >= state.currentOscillation)
        return false;

    // A solution of a pass with a pass after it is a root that pass can continue from: not
    // one at the tilt ceiling, where the swing's ends sink under the lava (the maintainer,
    // 2026-10-03). The last pass's solutions go to the next stage, which judges them itself;
    // the sum climbs about 0.02 an oscillation, so a ceiling on them ends the stage a pass
    // short (measured: every run at the ceiling died at its fourth or fifth oscillation).
    if (!_finalPass && state.xzSum > _normalSpecsDto.maxXzSum)
        return false;

    // Nor one from which a turnaround, begun at once, would end under the lava: the pyramid
    // keeps tilting toward him on the way to the end and the end sinks about 3.6 a frame, so a
    // later turn ends lower still (the maintainer's run of 2026-10-06: every lineage of its
    // third pass ended at the -x end 0 to 10 above the lava, from roots the fastest at the
    // crossing and the most tilted toward it; ROADMAP 4.6).
    if (!_finalPass && _normalSpecsDto.minEndClearance > 0.0f)
    {
        MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
        Object* pyramid = Pyramid();
        const float clearance = BitfsDrMetrics::TurnaroundClearance(
            pyramid->oTiltingPyramidNormalX, pyramid->oTiltingPyramidNormalY, pyramid->oTiltingPyramidNormalZ,
            marioState->pos[0], marioState->pos[2], marioState->faceAngle[1], marioState->forwardVel,
            pyramid->oPosX, pyramid->oPosY, pyramid->oPosZ);
        if (clearance < _normalSpecsDto.minEndClearance)
            return false;
    }

    // The last pass hands its solutions on: the crossing must have the regime's tilt, which
    // the swings build up from the tilt the oscillation started at, and no more than the
    // hand-over's ceiling (maxExitXzSum; 2 asks none). With oneCell it must also be in the
    // first cell of the normal at or above minCrossingAxisDiff, so that every hand-over
    // crosses at the same normal and nothing picks which by hand (the maintainer,
    // 2026-11-23): the tilt window holds the sum of the two axes, the difference the rest.
    if (!_finalPass)
        return true;
    if (state.xzSum < _normalSpecsDto.minXzSum || state.xzSum > _normalSpecsDto.maxExitXzSum)
        return false;
    return !_normalSpecsDto.oneCell
        || BitfsDrMetrics::InFirstCell(state.crossingData.rbegin()->nX, state.crossingData.rbegin()->nZ, _normalSpecsDto.minCrossingAxisDiff);
}

Scattershot_BitfsDr_Solution Scattershot_BitfsDr::GetSolutionState()
{
    const auto& state = GetMetrics(GetCurrentFrame());

    auto solution = Scattershot_BitfsDr_Solution();
    solution.fSpd = state.fSpd;
    solution.pyraNormX = state.pyraNormX;
    solution.pyraNormY = state.pyraNormY;
    solution.pyraNormZ = state.pyraNormZ;
    solution.xzSum = state.xzSum;
    solution.currentOscillation = state.currentOscillation;
    solution.roughTargetAngle = state.roughTargetAngle;
    solution.incrementFrames = state.incrementFrames;
    solution.downhillPeak = state.crossingData.empty() ? 0.0f : state.crossingData.back().maxDownhillSpeed;

    return solution;
}

bool Scattershot_BitfsDr::Pbd()
{
    return ModifyAdhoc([&]()
        {
            MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
            Camera* camera = *(Camera**)(ReadState("gCamera"));

            // Validate conditions for dive
            if (marioState->action != ACT_WALKING || marioState->forwardVel < 29.0f)
                return false;

            int16_t intendedYaw = marioState->faceAngle[1] + GetTempRng() % 32768 - 16384;
            auto stick = Inputs::GetClosestInputByYawHau(intendedYaw, 32, camera->yaw);
            AdvanceFrameWrite(Inputs(Buttons::B | Buttons::START, stick.first, stick.second));

            if (marioState->action != ACT_DIVE_SLIDE)
                return false;

            AdvanceFrameWrite(Inputs(0, 0, 0));
            AdvanceFrameWrite(Inputs(Buttons::START, 0, 0));
            AdvanceFrameWrite(Inputs(0, 0, 0));

            return true;
        }).executed;
}

bool Scattershot_BitfsDr::TurnUphill()
{
    return ModifyAdhoc([&]()
        {

            for (int i = 0; i < 10 && GetTempRng() % 4 < 3; i++)
            {
                if (!TurnUphill_1f())
                    return true;
            }

            return RunForwardThenTurnAround();
        }).executed;
}

bool Scattershot_BitfsDr::RunForwardThenTurnAround()
{
    return ModifyAdhoc([&]()
        {
            MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

            for (int i = 0; marioState->action == ACT_FINISH_TURNING_AROUND || (i < 15 && GetTempRng() % 10 < 9); i++)
            {
                if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
                    return true;

                if (!StepFrame(marioState->faceAngle[1], 32))
                    return true;
            }

            // May need an extra walking frame to avoid double turnaround glitch
            if (marioState->action == ACT_WALKING && marioState->prevAction == ACT_FINISH_TURNING_AROUND)
            {
                if (!StepFrame(marioState->faceAngle[1], 32))
                    return true;
            }

            return TurnAroundThenRunDownhill();
        }).executed;
}

bool Scattershot_BitfsDr::RunDownhillThenTurnUphill()
{
    return ModifyAdhoc([&]()
        {
            for (int i = 0; i < 15 && GetTempRng() % 20 < 19; i++)
            {
                if (!RunDownhill_1f())
                    return true;
            }

            return TurnUphill();
        }).executed;
}

bool Scattershot_BitfsDr::TurnAroundThenRunDownhill()
{
    return ModifyAdhoc([&]()
        {
            TurnAround();

            // Run downhill until past equilibrium point
            for (int i = 0; i < 30; i++)
            {
                auto state = GetMetrics(GetCurrentFrame());

                if (!RunDownhill_1f())
                    return true;

                auto nextState = GetMetrics(GetCurrentFrame());
                if (nextState.currentCrossing > state.currentCrossing)
                    break;
            }

            return true;
        }).executed;
}

bool Scattershot_BitfsDr::TurnAround()
{
    return ModifyAdhoc([&]()
        {
            MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

            if (marioState->action != ACT_WALKING || marioState->forwardVel <= 16.0f)
                return true;

            for (int i = 0; i < 30; i++)
            {
                auto state = GetMetrics(GetCurrentFrame());

                // Turn 2048 towrds uphill
                auto status = Test<GetMinimumDownhillWalkingAngle>(state.roughTargetAngle, marioState->faceAngle[1]);
                if (!status.asserted)
                    return true;

                // Attempt to run downhill with minimum angle
                int16_t intendedYaw = status.angleFacingAnalogBack;
                if (!StepFrame(intendedYaw, 32, 0, status.downhillRotation))
                    return true;

                if (marioState->action == ACT_FINISH_TURNING_AROUND)
                    break;

                if (marioState->action != ACT_TURNING_AROUND)
                    return true;
            }

            return true; // turnaround finished (break) or frame budget exhausted
        }).executed;
}

bool Scattershot_BitfsDr::CrossingTarget(int16_t roughTargetAngle, const Object* pyramid, float& targetX, float& targetZ, int16_t& uphillYaw, bool& majorX) const
{
    const NormalSpecsDto& specs = _normalSpecsDto;
    if (specs.minXzSum <= 0.0f)
        return false;
    float tilt = specs.minXzSum + TargetTiltAbove;
    if (specs.maxExitXzSum < 2.0f)
        tilt = std::min(tilt, specs.maxExitXzSum - 0.005f);
    const float diff = std::max(specs.minCrossingAxisDiff, 0.0f) + TargetDiffAbove;
    const float major = (tilt + diff) / 2.0f;
    const float minor = (tilt - diff) / 2.0f;
    if (minor <= 0.0f)
        return false;

    if (!RunOutYaw(roughTargetAngle, _quadrant, uphillYaw, majorX))
        return false;
    const int cornerX = BitfsDrMetrics::CornerSignX(_quadrant);
    const int cornerZ = BitfsDrMetrics::CornerSignZ(_quadrant);
    const float nx = float(cornerX) * (majorX ? major : minor);
    const float nz = float(cornerZ) * (majorX ? minor : major);
    const float ny = std::sqrt(std::max(1.0f - nx * nx - nz * nz, 0.01f));
    targetX = pyramid->oPosX + 500.0f * nx / ny;
    targetZ = pyramid->oPosZ + 500.0f * nz / ny;
    return true;
}

bool Scattershot_BitfsDr::RunOutYaw(int16_t roughTargetAngle, int quadrant, int16_t& yaw, bool& majorX)
{
    // The crossing's steps head to the chord end roughTargetAngle names; the axis they reduce,
    // where the step's sign is against the corner's, is the major one, the normal's larger
    // component at the crossing (the hand-over of 2026-10-21: -0.49 on x, 0.22 on z, the
    // crossing stepping +x +z in the -x +z corner).
    const int stepX = ScriptMath::Sign(gSineTable[uint16_t(roughTargetAngle) >> 4]);
    const int stepZ = ScriptMath::Sign(gCosineTable[uint16_t(roughTargetAngle) >> 4]);
    const int cornerX = BitfsDrMetrics::CornerSignX(quadrant);
    const int cornerZ = BitfsDrMetrics::CornerSignZ(quadrant);
    majorX = stepX != cornerX;
    if (majorX == (stepZ != cornerZ))
        return false;
    // Uphill along the minor axis: toward the center, against the corner's sign there.
    if (majorX)
        yaw = cornerZ > 0 ? int16_t(-0x8000) : int16_t(0);
    else
        yaw = cornerX > 0 ? int16_t(-0x4000) : int16_t(0x4000);
    return true;
}

bool Scattershot_BitfsDr::TargetCrossing()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    if (marioState->action != ACT_WALKING || marioState->forwardVel <= 16.0f)
        return false;
    auto state = GetMetrics(GetCurrentFrame());
    float targetX, targetZ;
    int16_t uphillYaw;
    bool majorX;
    if (!CrossingTarget(state.roughTargetAngle, pyramid, targetX, targetZ, uphillYaw, majorX))
        return false;
    const int crossing = state.currentCrossing;
    const int16_t chordEnd = state.roughTargetAngle;
    const int cornerX = BitfsDrMetrics::CornerSignX(_quadrant);
    const int cornerZ = BitfsDrMetrics::CornerSignZ(_quadrant);
    // The tilt-raising run (the maintainer, 2026-10-21): the sum rises only on frames Mario
    // is beyond the equilibrium point on both axes at once, toward the corner, and an
    // oscillation that keeps him beyond on one axis and inside on the other holds its sum,
    // so from a hand-over under the window no aim reaches it. The run heads toward the
    // corner with raiseMajorShare of the speed on the major axis, the steeper one (half, so
    // that the equilibrium point's six a frame does not overtake him on it while he is still
    // slow after the turnaround), and the rest on the minor, while the sum is under the target tilt and the top under Mario is
    // raiseClearance above the lava (the corner's quadrant dips under it; the equilibrium
    // point stands about 40 above the lava at a sum of 0.67 and 5 at 0.717), raiseFrames at
    // most. The target tilt is CrossingTarget's. (These belong in the header beside the
    // other Target constants; the editor held it when they were written.)
    constexpr float raiseMajorShare = 0.5f;
    constexpr float raiseClearance = 35.0f;
    constexpr int raiseFrames = 8;
    float targetTilt = _normalSpecsDto.minXzSum + TargetTiltAbove;
    if (_normalSpecsDto.maxExitXzSum < 2.0f)
        targetTilt = std::min(targetTilt, _normalSpecsDto.maxExitXzSum - 0.005f);
    const int16_t raiseYaw = atan2s(float(cornerZ) * (majorX ? 1.0f : raiseMajorShare), float(cornerX) * (majorX ? raiseMajorShare : 1.0f));
    auto sum = [&]() { return std::fabs(pyramid->oTiltingPyramidNormalX) + std::fabs(pyramid->oTiltingPyramidNormalZ); };
    // Mario's coordinate along the minor axis from the pyramid's position, positive toward
    // the corner's side; and whether he is past the equilibrium point on that axis,
    // toward the chord end (the crossing's step there is against the corner's sign).
    auto minorCoordinate = [&]()
    {
        return majorX ? float(BitfsDrMetrics::CornerSignZ(_quadrant)) * (marioState->pos[2] - pyramid->oPosZ)
            : float(BitfsDrMetrics::CornerSignX(_quadrant)) * (marioState->pos[0] - pyramid->oPosX);
    };
    auto pastNormalOnMinor = [&]()
    {
        const float normalMinor = majorX ? float(BitfsDrMetrics::CornerSignZ(_quadrant)) * 500.0f * pyramid->oTiltingPyramidNormalZ / pyramid->oTiltingPyramidNormalY
            : float(BitfsDrMetrics::CornerSignX(_quadrant)) * 500.0f * pyramid->oTiltingPyramidNormalX / pyramid->oTiltingPyramidNormalY;
        return minorCoordinate() > normalMinor + 6.0f;
    };

    return ModifyAdhoc([&]()
        {
            // The equilibrium point as it will stand when Mario arrives: the point now, moved
            // toward him on each axis by six units a frame for the frames the distance takes
            // (the window's fixed point, aimed at to the end, had him arrive before the normal
            // did, where the point stands 4 above the lava, and 65% of such runs died there on
            // frames 10 to 14; the census of 2026-10-21).
            auto aimYaw = [&]()
            {
                const float ny = pyramid->oTiltingPyramidNormalY;
                float px = pyramid->oPosX + 500.0f * pyramid->oTiltingPyramidNormalX / ny;
                float pz = pyramid->oPosZ + 500.0f * pyramid->oTiltingPyramidNormalZ / ny;
                const float dx = marioState->pos[0] - px;
                const float dz = marioState->pos[2] - pz;
                const float frames = std::sqrt(dx * dx + dz * dz) / std::max(marioState->forwardVel, 8.0f);
                px += (dx > 0.0f ? 6.0f : -6.0f) * frames;
                pz += (dz > 0.0f ? 6.0f : -6.0f) * frames;
                return atan2s(pz - marioState->pos[2], px - marioState->pos[0]);
            };

            // Uphill along the minor axis toward the center, the normal falling behind on it.
            for (int i = 0; i < TargetUphillFrames; i++)
            {
                if (marioState->action != ACT_WALKING || MarioDeath::IsDying(*marioState))
                    return true;
                if (minorCoordinate() <= TargetCenterBand || marioState->forwardVel < TargetTurnSpeed)
                    break;
                if (!StepFrame(uphillYaw, 32))
                    return true;
            }
            if (marioState->action != ACT_WALKING || marioState->forwardVel < 16.0f || MarioDeath::IsDying(*marioState))
                return true;

            // The turnaround with the stick at the point: it takes only while the stick is held
            // back from the facing (analog_stick_held_back), and ends at the stop, which faces
            // the stick (begin_walking_action).
            for (int i = 0; i < 12; i++)
            {
                if (!StepFrame(aimYaw(), 32))
                    return true;
                if (MarioDeath::IsDying(*marioState) || marioState->action == ACT_FINISH_TURNING_AROUND)
                    break;
                if (marioState->action != ACT_TURNING_AROUND)
                    return true;
            }
            if (marioState->action != ACT_FINISH_TURNING_AROUND || MarioDeath::IsDying(*marioState))
                return true;
            // A turnaround that was not uphill throughout is refused, as the validation
            // refuses one where a move ends in it (ROADMAP 4.26): this move goes on past its
            // turnaround, so the validation would not see it. The frame before the stop is
            // the last Mario slowed on.
            if (!GetMetrics(GetCurrentFrame() - 1).turnaroundUphill)
                return false;

            // The tilt-raising run toward the corner, at the start of the run back, where Mario
            // already heads the corner's way: while the sum is under the target and the top under
            // him is above the lava by the clearance. (In front of the uphill run, at a drawn
            // frame of the run toward the chord's far end, it turned him around or had no room:
            // 58% and 32% of 61,109 draws, and no frame raised the sum; the census of 2026-10-21.)
            for (int i = 0; i < raiseFrames; i++)
            {
                if ((marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING) || MarioDeath::IsDying(*marioState))
                    return true;
                if (sum() >= targetTilt - 0.005f || marioState->pos[1] - LavaHeight < raiseClearance)
                    break;
                if (!StepFrame(raiseYaw, 32))
                    return true;
            }

            // The run back, to the crossing: at the point, then at the chord end once Mario is
            // past the equilibrium point on the minor axis.
            bool toEnd = false;
            for (int i = 0; i < TargetRunFrames; i++)
            {
                if ((marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING) || MarioDeath::IsDying(*marioState))
                    return true;
                toEnd = toEnd || pastNormalOnMinor();
                if (!StepFrame(toEnd ? chordEnd : aimYaw(), 32))
                    return true;
                if (GetMetrics(GetCurrentFrame()).currentCrossing > crossing)
                    return true;
            }
            return true;
        }).executed;
}

bool Scattershot_BitfsDr::RunDownhill_1f(bool min)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    bool stepped = false;
    ModifyAdhoc([&]()
        {
            if (marioState->action != ACT_TURNING_AROUND && marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
                return true;

            auto state = GetMetrics(GetCurrentFrame());

            auto status = Test<GetMinimumDownhillWalkingAngle>(state.roughTargetAngle, marioState->faceAngle[1]);
            if (!status.asserted)
                return true;

            int16_t intendedYaw;
            int16_t minAngle = marioState->action == ACT_TURNING_AROUND ? status.angleFacingAnalogBack : status.angleFacing;
            if (min)
                intendedYaw = minAngle;
            else
            {
                // A deviation of up to 45 degrees from the minimum angle, drawn either toward
                // the floor's downhill, the faster run, or, once the turnaround is done, toward
                // the target and no further than it: the crossing needs the goal to move a full
                // step on the reversing axis in one frame, and at the minimum angle toward a
                // target the tilt's cone does not reach (19 degrees from the run's axis when the
                // tilt is 0.5 on one axis and 0.2 on the other) that axis's share of Mario's
                // speed is too small (ROADMAP 4.6).
                int16_t toFloor = ScriptMath::Sign(int16_t(status.floorAngle - minAngle));
                int16_t toTarget = int16_t(state.roughTargetAngle - minAngle);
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

bool Scattershot_BitfsDr::TurnUphill_1f()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));

    bool stepped = false;
    ModifyAdhoc([&]()
        {
            if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
                return true;

            // Turn 2048 towrds uphill
            auto status = Test<GetMinimumDownhillWalkingAngle>(0);
            if (!status.asserted)
                return true;

            int16_t uphillAngle = status.floorAngle + 0x8000;

            //cap intended yaw diff at 2048
            int16_t intendedYaw = uphillAngle;
            if (abs(int16_t(uphillAngle - marioState->faceAngle[1])) >= 16384)
                intendedYaw = marioState->faceAngle[1] + 2048 * ScriptMath::Sign(int16_t(uphillAngle - marioState->faceAngle[1]));

            stepped = StepFrame(intendedYaw, 32);
            return stepped;
        });

    return stepped && (marioState->action == ACT_FINISH_TURNING_AROUND || marioState->action == ACT_WALKING);
}

bool Scattershot_BitfsDr::Quickturn()
{
    return ModifyAdhoc([&]()
        {
            MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
            Camera* camera = *(Camera**)(ReadState("gCamera"));

            if (marioState->action != ACT_FREEFALL_LAND_STOP)
                return false;

            if (!StepInputs(Inputs(0, 0, 0)))
                return false;

            // Turn 2048 towrds uphill
            auto status = Test<GetMinimumDownhillWalkingAngle>(marioState->faceAngle[1]);
            if (!status.asserted)
                return true;

            // Get closest cardinal controller input to uphill angle
            int16_t uphillCardinalYaw = (((uint16_t)(status.floorAngle + 0x8000 - camera->yaw + 0x2000) >> 14) << 14) + camera->yaw;
            auto inputs = Inputs::GetClosestInputByYawHau(
                uphillCardinalYaw, nextafter(0.0f, 1.0f), camera->yaw); // Min mag
            return StepInputs(Inputs(0, inputs.first, inputs.second)) && StepInputs(Inputs(0, 0, 0));
        }).executed;
}

Object* Scattershot_BitfsDr::Pyramid()
{
    Object* objectPool = (Object*)(ReadState("gObjectPool"));
    return &objectPool[_platform];
}

void Scattershot_BitfsDr::PyramidGoal(const MarioState* marioState, const Object* pyramid, float& goalX, float& goalZ)
{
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

bool Scattershot_BitfsDr::Steps(const MarioState* marioState, const Object* pyramid, int signX, int signZ)
{
    float goalX, goalZ;
    PyramidGoal(marioState, pyramid, goalX, goalZ);

    // approach_by_increment(goal, src, 0.01f) moves src the whole increment only when the goal
    // is at least that far away on that side; otherwise src becomes the goal.
    auto fullStep = [](float goal, float normal, int sign)
    {
        bool up = normal <= goal && !(goal - normal < 0.01f);
        bool down = normal > goal && !(goal - normal > -0.01f);
        return sign > 0 ? up : sign < 0 ? down : up || down;
    };
    return fullStep(goalX, pyramid->oTiltingPyramidNormalX, signX) && fullStep(goalZ, pyramid->oTiltingPyramidNormalZ, signZ);
}

bool Scattershot_BitfsDr::StepInputs(Inputs inputs)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    return ModifyAdhoc([&]()
        {
            AdvanceFrameWrite(inputs);
            return Steps(marioState, pyramid);
        }).executed;
}

bool Scattershot_BitfsDr::StepFrame(int16_t intendedYaw, float intendedMag, uint16_t buttons, Rotation bias)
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

bool Scattershot_BitfsDr::FirstLeg_1f()
{
    // One frame of the swing's first leg from the rest: toward the chord's end on the far
    // side of the corner on the tilt's steeper axis (away from the lower edge), so that axis
    // steps away from the corner and the other toward it. From the rest both leads are zero,
    // so the first stick takes both axes a full step at once with no lead to spend, where a
    // lineup that built the tilt by running into the corner arrived at the sinking corner
    // with a reversal still to find (ROADMAP 4.6). A full step needs the goal 0.01 beyond
    // the normal on each axis, five to seven units of position near the center, and Mario
    // covers that from idle at once (a stick sets his speed to 8) only with the slope's
    // push, on the downhill side of the chord's perpendicular and a few degrees past it
    // (ROADMAP 4.6 has the model), so the leg is the chord's direction with a random
    // deviation of up to 45 degrees either way, walked back toward it until the game
    // confirms the frame leads both axes (each try a ModifyAdhoc that keeps the frame or
    // not). A stick aimed at that window from the downhill boundary was tried and is
    // worse on six seeds of seven: the leg curves with the tilt into the far end and the
    // roots lose their variety.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();

    if (marioState->action != ACT_IDLE && marioState->action != ACT_WALKING)
        return false;

    // No leg before the rest: a pellet from the stage's own start frame has no metrics yet.
    if (!GetMetrics(GetCurrentFrame()).initialized)
        return false;
    auto rest = GetMetrics(GetMetrics(GetCurrentFrame()).initialFrame);
    int legSignX, legSignZ;
    LegDirection(rest.pyraNormX, rest.pyraNormZ, _cornerSignX, _cornerSignZ, legSignX, legSignZ);

    auto leads = [&]()
    {
        return marioState->action == ACT_WALKING
            && marioState->marioObj->platform == pyramid
            && Steps(marioState, pyramid, legSignX, legSignZ);
    };
    auto tryInputs = [&](Inputs inputs)
    {
        return ModifyAdhoc([&]()
            {
                AdvanceFrameWrite(inputs);
                return leads();
            }).executed;
    };

    const int16_t chord = FirstCrossingAngle(rest.pyraNormX, rest.pyraNormZ, _quadrant); // the chord's end the leg runs to, exactly the diagonal
    int deviation = int(GetTempRng() % 17) - 8; // steps of 1024 (5.6 degrees) to either side
    int16_t preferred = int16_t(chord + deviation * 1024);
    for (int n = 0; n < 9; n++)
    {
        auto stick = Inputs::GetClosestInputByYawHau(int16_t(chord + deviation * 1024), 32, camera->yaw);
        if (tryInputs(Inputs(0, stick.first, stick.second)))
            return true;
        if (deviation == 0)
            break;
        deviation += deviation > 0 ? -1 : 1;
    }

    // No stick leads both axes along the chord (the tilt has caught up on one): any frame
    // that keeps the pyramid stepping rather than the pellet's end.
    return marioState->action != ACT_IDLE && StepFrame(preferred, 32);
}

bool Scattershot_BitfsDr::LeadRun_1f(bool toCorner)
{
    // toCorner: the lineup's run into the corner, both leads outward, from idle too (its
    // first frame steps both axes outward straight into the corner; the fan is around the
    // corner's direction then, the face yaw once walking).
    // One frame of the first swing from the rest, steered by the leads (the goal past the
    // normal in the direction it steps, on each axis). The swing needs both leads through
    // its turnaround and its return, and from a rest the axis it steps outward starves: the
    // goal is Mario's position over his distance to the point 500 below the home, so a unit
    // of motion buys less goal the further out he is on that axis, and the downhill-angle
    // moves let it run out while the inward axis's lead runs away (ROADMAP 4.6). So the
    // frame's stick is the one of a fan around the face yaw (a quarter turn to either side
    // in steps of 4096) that leaves the thinner lead largest, among those that keep both
    // axes stepping, the second best one time in three for the pellets' variety. The fan
    // reaches sticks that turn Mario by walking, at any speed (the maintainer, 2026-09-25:
    // the swing may reverse without the turnaround action, which the move refuses since it
    // stands Mario still); each candidate is played in a block that reverts and the chosen
    // one played again for keeps.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();

    if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND && !(toCorner && marioState->action == ACT_IDLE))
        return false;
    if (!GetMetrics(GetCurrentFrame()).initialized) // a pellet from the stage's own start frame, before the rest
        return false;

    float goalX, goalZ;
    PyramidGoal(marioState, pyramid, goalX, goalZ);
    const int16_t center = marioState->action == ACT_IDLE ? atan2s(float(_cornerSignZ), float(_cornerSignX)) : marioState->faceAngle[1];
    const int dirX = toCorner ? _cornerSignX : goalX >= pyramid->oTiltingPyramidNormalX ? 1 : -1;
    const int dirZ = toCorner ? _cornerSignZ : goalZ >= pyramid->oTiltingPyramidNormalZ ? 1 : -1;

    auto play = [&](std::pair<int8_t, int8_t> stick, float& thinner)
    {
        AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
        if ((marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND)
            || marioState->marioObj->platform != pyramid || !Steps(marioState, pyramid, dirX, dirZ))
            return false;
        float leadX, leadZ;
        Leads(marioState, pyramid, dirX, dirZ, leadX, leadZ);
        // The score is the thinner lead itself. Taking speed once both leads were past 0.05
        // was tried and costs the passes their reliability (the first oscillation 33, 46 and
        // 0 in 3,000 shots on seeds 6 to 8 against 396, 1,456 and 1,919; ROADMAP 4.6).
        thinner = std::min(leadX, leadZ);
        return true;
    };

    std::pair<int8_t, int8_t> best = { 0, 0 }, second = { 0, 0 };
    float bestLead = -1.0f, secondLead = -1.0f;
    for (int k = -8; k <= 8; k += 2)
    {
        auto stick = Inputs::GetClosestInputByYawHau(int16_t(center + k * 2048), 32, camera->yaw);
        float thinner = -1.0f;
        if (!ExecuteAdhoc([&]() { return play(stick, thinner); }).executed)
            continue;
        if (thinner > bestLead)
        {
            second = best;
            secondLead = bestLead;
            best = stick;
            bestLead = thinner;
        }
        else if (thinner > secondLead)
        {
            second = stick;
            secondLead = thinner;
        }
    }
    if (bestLead < 0.0f)
        return false;
    std::pair<int8_t, int8_t> chosen = secondLead >= 0.0f && GetTempRng() % 3 == 0 ? second : best;
    float thinner = -1.0f;
    return ModifyAdhoc([&]() { return play(chosen, thinner); }).executed;
}

bool Scattershot_BitfsDr::ProbeRun_1f()
{
    // The frame the metric's probe plays from a crossing (BitfsDrMetrics::CalculateOscillations):
    // downhill at the minimum angle from the facing, the facing kept as far as the slope
    // allows, through StepFrame so the pyramid keeps stepping.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND)
        return false;
    auto status = Test<GetMinimumDownhillWalkingAngle>(marioState->faceAngle[1]);
    if (!status.asserted)
        return false;
    return StepFrame(int16_t(status.angleFacing), 32, 0, status.downhillRotation);
}

bool Scattershot_BitfsDr::RunUpAxis_1f()
{
    // One frame of the run out up the slope: the stick along the axis whose tilt this
    // oscillation flattens, toward the pyramid's center line. Mario's facing follows the
    // stick by 2048 a frame, so from a crossing the first frames turn him onto the axis.
    // A frame StepFrame could only play by releasing the stick, which brakes, is refused.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_WALKING && marioState->action != ACT_FINISH_TURNING_AROUND)
        return false;
    int16_t yaw;
    bool majorX;
    if (!RunOutYaw(GetMetrics(GetCurrentFrame()).roughTargetAngle, _quadrant, yaw, majorX))
        return false;
    return StepFrame(yaw, 32) && (marioState->action == ACT_WALKING || marioState->action == ACT_FINISH_TURNING_AROUND);
}

bool Scattershot_BitfsDr::FaceDownSlope_1f()
{
    // The frame a turnaround stops on, with the stick past the held-back angle on the side
    // of the facing the floor's downhill is on. The side is read from the floor angle the
    // game keeps for Mario, a frame old, which is enough for a side. A frame on which the
    // turnaround does not stop (Mario still slowing, or the stick not taken as held back,
    // which cancels the turnaround into a walk) is refused, and the search's own revert
    // takes it back.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_TURNING_AROUND)
        return false;
    const int toDownhill = ScriptMath::Sign(int16_t(marioState->floorAngle - marioState->faceAngle[1]));
    if (toDownhill == 0)
        return false;
    const int past = FaceDownSlopeMargin + int(GetTempRng() % uint64_t(FaceDownSlopeSpread));
    const int16_t yaw = int16_t(marioState->faceAngle[1] + toDownhill * (HeldBackAngle + past));
    return StepFrame(yaw, 32) && marioState->action == ACT_FINISH_TURNING_AROUND;
}

bool Scattershot_BitfsDr::KeepFacing_1f()
{
    // One frame of the way back with the stick at the facing.
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
        return false;
    return StepFrame(marioState->faceAngle[1], 32) && (marioState->action == ACT_FINISH_TURNING_AROUND || marioState->action == ACT_WALKING);
}

bool Scattershot_BitfsDr::PlanCrossing()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
        return false;
    auto state = GetMetrics(GetCurrentFrame());
    if (!state.initialized)
        return false;
    return PlanCrossingFrame(PlanCrossingFrames, state.currentCrossing);
}

bool Scattershot_BitfsDr::PlanCrossingFrame(int framesLeft, int crossing)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();

    // One frame of the plan: the sticks are tried in their order from a drawn one on, each
    // played in the game, and the first whose frame is the crossing, or has the crossing
    // within the frames left after it, is kept with those frames. A stick whose frame the
    // stage would refuse is passed over, and so is one that leaves a lead out of reach of
    // the frames left, which saves trying the frames after it.
    struct Kept {};
    const int16_t faceYaw = marioState->faceAngle[1];
    const int first = int(GetTempRng() % uint64_t(PlanCrossingSticks));
    return ModifyCompareAdhoc<Kept, std::tuple<int>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            if (iteration >= PlanCrossingSticks)
                return false;
            params = std::tuple((first + int(iteration)) % PlanCrossingSticks);
            return true;
        },
        [&](auto, int index) //script
        {
            const int16_t yaw = int16_t(faceYaw + (index - PlanCrossingSticks / 2) * 512);
            auto stick = Inputs::GetClosestInputByYawHau(yaw, 32, camera->yaw);
            AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
            if (marioState->action != ACT_FINISH_TURNING_AROUND && marioState->action != ACT_WALKING)
                return false;
            // The frame keeps the pyramid stepping and passes the stage's rules, as the
            // frame a one-frame move ends on has to.
            if (!Steps(marioState, pyramid) || !ValidateState())
                return false;
            if (GetMetrics(GetCurrentFrame()).currentCrossing > crossing)
                return IsSolution(); // the crossing: kept when the pass counts it
            if (framesLeft <= 1 || !CrossingInReach(framesLeft - 1))
                return false;
            return PlanCrossingFrame(framesLeft - 1, crossing);
        },
        [&](auto incumbent, auto) //comparator
        {
            return incumbent;
        },
        [&](auto) { return true; } //terminator: the first run of frames that ends on a crossing is the one
    ).executed;
}

bool Scattershot_BitfsDr::CrossingInReach(int frames)
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();
    auto state = GetMetrics(GetCurrentFrame());
    if (!state.initialized || marioState->marioObj->platform != pyramid)
        return false;

    // The leads against the crossing's direction: how far the goal still is past the normal
    // the way the normal steps now. An axis that has reversed already has none left.
    const int stepX = ScriptMath::Sign(gSineTable[uint16_t(state.roughTargetAngle) >> 4]);
    const int stepZ = ScriptMath::Sign(gCosineTable[uint16_t(state.roughTargetAngle) >> 4]);
    float leadX, leadZ;
    Leads(marioState, pyramid, -stepX, -stepZ, leadX, leadZ);

    // What one frame can spend of a lead: the normal's own step, and Mario's movement over
    // his distance from the point 500 under the pyramid's home, which is what a unit of
    // his movement changes the goal by at the most (PyramidGoal). He moves his speed a
    // frame, and a walk on the pyramid gains under 2 a frame.
    const float dx = marioState->pos[0] - pyramid->oPosX;
    const float dz = marioState->pos[2] - pyramid->oPosZ;
    const float distance = std::sqrt(dx * dx + 500.0f * 500.0f + dz * dz);
    const float perFrame = 0.01f + (marioState->forwardVel + 2.0f) / distance;
    // The crossing is counted a frame after the leads are spent, and the frame that spends
    // a lead has to take it a full step past.
    const float reach = float(frames - 1) * perFrame - 0.01f;
    return leadX <= reach && leadZ <= reach;
}

bool Scattershot_BitfsDr::RunningLoop()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();
    if (marioState->action != ACT_WALKING || marioState->forwardVel <= 16.0f)
        return false;
    const auto state = GetMetrics(GetCurrentFrame());

    const int fastClimb = int(GetTempRng() % uint64_t(LoopMaxFastClimbFrames + 1));
    const int brakeFrames = LoopMinBrakeFrames + int(GetTempRng() % uint64_t(LoopMaxBrakeFrames - LoopMinBrakeFrames + 1));
    const int slowClimb = int(GetTempRng() % uint64_t(LoopMaxSlowClimbFrames + 1));
    const int cutoff = LoopCutoffMin + int(GetTempRng() % uint64_t(LoopCutoffMax - LoopCutoffMin + 1));

    auto play = [&](int16_t yaw)
    {
        auto stick = Inputs::GetClosestInputByYawHau(yaw, 32, camera->yaw);
        return StepInputs(Inputs(0, stick.first, stick.second)) && !MarioDeath::IsDying(*marioState) && marioState->marioObj->platform == pyramid;
    };

    // One frame straight up the slope, for room (the maintainer, 2026-12-02): the loop
    // runs down the platform, so the higher it starts, the more of it fits. The frame is
    // kept only while the pyramid goes on tilting the oscillation's way. Past the
    // equilibrium point the tilt falls, which the stage's rule for the tilt refuses, and
    // a crossing ends the oscillation. The floor angle is the one the game keeps for
    // Mario, a frame old, here and below.
    auto climb = [&]()
    {
        const float tilt = GetMetrics(GetCurrentFrame()).xzSum;
        return ModifyAdhoc([&]()
            {
                if (!play(int16_t(marioState->floorAngle + 0x8000)) || marioState->action != ACT_WALKING)
                    return false;
                const auto now = GetMetrics(GetCurrentFrame());
                return now.currentCrossing == state.currentCrossing && now.xzSum > tilt - 0.001f;
            }).executed;
    };

    // The heading the way back holds, and how far Mario has still to turn to it, going
    // round to the side given.
    auto heading = [&]() { return DownhillBoundary(marioState->floorAngle, state.roughTargetAngle); };
    auto toHeading = [&](int side) { return int(uint16_t(side * int(int16_t(heading() - marioState->faceAngle[1])))); };

    return ModifyAdhoc([&]()
        {
            for (int i = 0; i < fastClimb && climb(); i++) {}

            // The brake: the stick straight back, which the game takes as held back, so the
            // walk becomes a turnaround and each frame takes speed. Every frame of it has to
            // face uphill (turnaroundUphill), and Mario may not stop.
            for (int i = 0; i < brakeFrames; i++)
            {
                if (!play(int16_t(marioState->faceAngle[1] + 0x8000)))
                    return false;
                if (marioState->action != ACT_TURNING_AROUND || !GetMetrics(GetCurrentFrame()).turnaroundUphill)
                    return false;
            }

            // The first frame after the brake breaks the turnaround off: its stick is not
            // held back, so Mario walks again, at the speed the brake left him.
            for (int i = 0; i < slowClimb && climb(); i++) {}

            // The loop. Mario turns to the side of the downhill that the way back's heading
            // is on, so he comes to it through the downhill, which is where the loop gains
            // its speed. From the run out, and from a climb, that is under three quarters
            // of a turn; more, and he already faces the heading's own side, where no loop
            // leads to it. He has turned far enough when his facing is within the cutoff of
            // the heading. The floor turns a little every frame as well, so a frame can
            // take him just past the heading, and the angle left then comes out as nearly a
            // whole turn: that is far enough too.
            const int side = ScriptMath::Sign(int16_t(heading() - marioState->floorAngle));
            if (side == 0 || toHeading(side) > 0xD000)
                return false;
            auto turned = [&]()
            {
                const int left = toHeading(side);
                return left <= cutoff || left >= 0xF000;
            };
            for (int i = 0; i < LoopMaxFrames && !turned(); i++)
            {
                if (!play(int16_t(marioState->faceAngle[1] + side * LoopStickAngle)) || marioState->action != ACT_WALKING)
                    return false;
                if (GetMetrics(GetCurrentFrame()).currentCrossing > state.currentCrossing)
                    return true; // a crossing ends the pass's lineage here, as after any move
            }
            return turned();
        }).executed;
}

int16_t Scattershot_BitfsDr::DownhillBoundary(int16_t floorAngle, int16_t toward)
{
    // The game runs downhill where the floor's angle less the facing is inside a quarter
    // turn either way (apply_slope_accel), so the two boundaries are 0x3FFF from it.
    const int16_t above = int16_t(floorAngle + 0x3FFF);
    const int16_t below = int16_t(floorAngle - 0x3FFF);
    return std::abs(int(int16_t(above - toward))) <= std::abs(int(int16_t(below - toward))) ? above : below;
}

void Scattershot_BitfsDr::Leads(const MarioState* marioState, const Object* pyramid, int dirX, int dirZ, float& leadX, float& leadZ)
{
    // The goal past the normal on each axis, in the direction given (0: the direction the
    // normal is stepping, so the lead comes out positive).
    float goalX, goalZ;
    PyramidGoal(marioState, pyramid, goalX, goalZ);
    const float dx = goalX - pyramid->oTiltingPyramidNormalX;
    const float dz = goalZ - pyramid->oTiltingPyramidNormalZ;
    leadX = dirX != 0 ? dx * float(dirX) : std::fabs(dx);
    leadZ = dirZ != 0 ? dz * float(dirZ) : std::fabs(dz);
}

void Scattershot_BitfsDr::LegDirection(float restNormalX, float restNormalZ, int cornerSignX, int cornerSignZ, int& signX, int& signZ)
{
    // Toward the chord's end on the far side of the corner on the tilt's steeper axis, away
    // from the lower edge (FirstLeg_1f): that axis steps away from the corner and the other
    // toward it.
    const bool reverseZ = std::fabs(restNormalZ) >= std::fabs(restNormalX);
    signX = reverseZ ? cornerSignX : -cornerSignX;
    signZ = reverseZ ? -cornerSignZ : cornerSignZ;
}

bool Scattershot_BitfsDr::DiveRecoverTurn()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Camera* camera = *(Camera**)(ReadState("gCamera"));
    Object* pyramid = Pyramid();

    if (marioState->action != ACT_WALKING || marioState->forwardVel < DiveSpeed)
        return false;

    // One draw for the whole move: the frames of the turn uphill and its heading, the
    // stick in the rollout's air, the frames Mario stands, and the facing he leaves with.
    const int uphillFrames = int(GetTempRng() % uint64_t(DiveMaxUphillFrames + 1));
    const int aim = int(GetTempRng() % uint64_t(2 * DiveAimSpread + 1)) - DiveAimSpread;
    const bool strainUphill = GetTempRng() % 2 == 0;
    const int waitFrames = int(GetTempRng() % uint64_t(DiveMaxWaitFrames + 1));
    const int leave = int(GetTempRng() % uint64_t(2 * DiveLeaveSpread + 1)) - DiveLeaveSpread;

    using Stick = std::pair<int8_t, int8_t>;
    const Stick none = { int8_t(0), int8_t(0) };
    auto stickAt = [&](int16_t yaw, float magnitude) { return Inputs::GetClosestInputByYawHau(yaw, magnitude, camera->yaw); };
    // A frame of the move keeps the pyramid stepping, as every frame of the stage does. On
    // a paused frame the level does not run, so the answer is the frame before's.
    auto play = [&](uint16_t buttons, Stick stick)
    {
        return StepInputs(Inputs(buttons, stick.first, stick.second)) && !MarioDeath::IsDying(*marioState);
    };

    return ModifyAdhoc([&]()
        {
            // The turn uphill: the dive goes where Mario faces.
            for (int i = 0; i < uphillFrames; i++)
            {
                if (!play(0, stickAt(int16_t(marioState->floorAngle + 0x8000 + aim), 32)) || marioState->action != ACT_WALKING)
                    return false;
            }
            if (marioState->forwardVel < DiveSpeed)
                return false;

            // The dive, with the pause buffer. The dive's own frame pauses the game. The
            // next frame releases B, the next unpauses, and the one after is the unpause's
            // own. The level runs on none of the three, so B is pressed again on the
            // slide's first frame. A dive that has not landed on its own frame has no
            // slide there.
            const int16_t diveYaw = marioState->faceAngle[1];
            if (!play(Buttons::B | Buttons::START, stickAt(diveYaw, 32)) || marioState->action != ACT_DIVE_SLIDE)
                return false;
            if (!play(0, none) || !play(Buttons::START, none) || !play(0, none))
                return false;

            // The rollout and its flight, to the landing stop.
            const int toUphill = ScriptMath::Sign(int16_t(marioState->floorAngle + 0x8000 - diveYaw));
            const Stick air = stickAt(int16_t(diveYaw + (strainUphill ? toUphill * 0x2000 : 0)), 32);
            if (!play(Buttons::B, air))
                return false;
            for (int i = 0; i < DiveMaxFlightFrames && marioState->action == ACT_FORWARD_ROLLOUT; i++)
            {
                if (!play(0, air))
                    return false;
            }
            if (marioState->action != ACT_FREEFALL_LAND_STOP)
                return false;

            // The stop. Its first frame still has the landing's speed, and a stick on it
            // would be a run at that speed. A frame with no stick takes the speed.
            if (!play(0, none) || marioState->action != ACT_FREEFALL_LAND_STOP || marioState->forwardVel != 0.0f)
                return false;

            // The quickturn. The smallest stick the game reads is on a cardinal of the
            // camera; the one nearest uphill keeps Mario facing uphill, so that the frame
            // leaves him under 1 of speed and the next frame, with no stick, is idle.
            const int16_t cardinal = int16_t((((uint16_t)(marioState->floorAngle + 0x8000 - camera->yaw + 0x2000) >> 14) << 14) + camera->yaw);
            if (!play(0, stickAt(cardinal, std::nextafter(0.0f, 1.0f))) || marioState->action != ACT_WALKING)
                return false;

            // The idle frame, and the wait after it.
            for (int i = 0; i <= waitFrames; i++)
            {
                if (!play(0, none) || marioState->action != ACT_IDLE)
                    return false;
            }

            // The leave. From idle a stick faces Mario where it points at once.
            return play(0, stickAt(int16_t(marioState->floorAngle + leave), 32)) && marioState->action == ACT_WALKING
                && marioState->marioObj->platform == pyramid;
        }).executed;
}

bool Scattershot_BitfsDr::PassCrossing(int oscillation, int targetOscillation)
{
    return targetOscillation >= 0 && oscillation <= targetOscillation && (targetOscillation - oscillation) % 2 == 0;
}

int16_t Scattershot_BitfsDr::SquishCornerCrossingAngle(int quadrant, bool squishEdgeAlongX)
{
    // The squish edge's corner: the oscillation corner with the other sign on z for an
    // x-aligned squish edge, on x for a z-aligned one.
    const int cornerX = BitfsDrMetrics::CornerSignX(quadrant);
    const int cornerZ = BitfsDrMetrics::CornerSignZ(quadrant);
    const int targetX = squishEdgeAlongX ? cornerX : -cornerX;
    const int targetZ = squishEdgeAlongX ? -cornerZ : cornerZ;
    // Mario runs toward that corner, so the chord end he came from has the opposite signs.
    const int16_t a = BitfsDrMetrics::RoughTargetAngleA(quadrant);
    const bool isA = ScriptMath::Sign(gSineTable[uint16_t(a) >> 4]) == -targetX && ScriptMath::Sign(gCosineTable[uint16_t(a) >> 4]) == -targetZ;
    return isA ? a : BitfsDrMetrics::RoughTargetAngleB(quadrant);
}

int Scattershot_BitfsDr::FirstOscillationFramesLeft(float normalX, float normalZ, float restNormalX, float restNormalZ, float minAxis)
{
    // The axis the leg runs against is the rest's steeper one (LegDirection).
    const bool againstZ = std::fabs(restNormalZ) >= std::fabs(restNormalX);
    float axis = std::fabs(againstZ ? normalZ : normalX);
    int frames = 0;
    while (frames < 200 && axis - 0.01f >= minAxis) // a normal's axis is under 1, so 100 steps at most; the cap is for a minAxis below any normal
    {
        axis -= 0.01f;
        frames++;
    }
    return frames;
}

float Scattershot_BitfsDr::TiltFloor(float restXzSum, const NormalSpecsDto& specs)
{
    return std::min(restXzSum - specs.maxDropBelowRest, specs.startXzSum);
}

bool Scattershot_BitfsDr::TiltPasses(const BitfsDrMetrics::CustomScriptStatus& state, float restXzSum, const NormalSpecsDto& specs)
{
    // The window rule: no frame of this oscillation went down below the window floor, or
    // from the floor or above it to below it (BitfsDrMetrics::TiltStepAllowed).
    if (specs.tiltRule == TiltRule::WINDOW)
        return !state.windowRuleBroken;

    const float xzSum = state.xzSum;
    const bool reachedRegime = state.reachedNormRegime;
    const bool startedIncreasing = state.xzSumStartedIncreasing;
    const float highestXzSum = state.maxXzSum;

    // Once the tilt has been in the regime it may not fall back below the regime's floor.
    if (reachedRegime && xzSum < specs.startXzSum)
        return false;

    // Nor may it fall far below the rest's own tilt, a swing's amplitude (maxDropBelowRest),
    // from the first frame: from a rest near the regime (ROADMAP 4.6) the search would
    // otherwise wander the tilt down until the regime's floor is first reached, and the
    // fastest of those paths are what the next pass would start from. Where the regime's
    // floor is the lower of the two, it is the floor (TiltFloor; the maintainer, 2026-12-01).
    // A state at the floor's own tilt is not under it. The tilt is a sum of two floats, and
    // at one tilt that sum differs in its last digits from step to step along the chord, by
    // up to 0.0000002 from the rests measured. With maxDropBelowRest at 0 the floor is the
    // rest's own tilt, and without the 0.001 here the states a few steps on were refused
    // (2026-12-02; the tilt moves in steps of 0.02).
    if (xzSum < TiltFloor(restXzSum, specs) - 0.001f)
        return false;

    // Below the regime the tilt climbs, with one shift outstanding at most (the maintainer,
    // 2026-09-26): once it has begun to rise it may be up to one step an axis, the 0.02 of a
    // reversal pair in the inward order, under the highest tilt the lineage has had, and a
    // second such shift waits until a later one has repaid the first. Before, it had to rise
    // on every frame.
    if (!reachedRegime && startedIncreasing && xzSum < highestXzSum - 0.0201f)
        return false;

    return true;
}

int16_t Scattershot_BitfsDr::FirstCrossingAngle(float restNormalX, float restNormalZ, int quadrant)
{
    // The leg runs to one end of the chord, A or B of the quadrant; the first crossing's
    // roughTargetAngle is that end, the one Mario came from.
    int signX, signZ;
    LegDirection(restNormalX, restNormalZ, BitfsDrMetrics::CornerSignX(quadrant), BitfsDrMetrics::CornerSignZ(quadrant), signX, signZ);
    const int16_t a = BitfsDrMetrics::RoughTargetAngleA(quadrant);
    const bool legToA = ScriptMath::Sign(gSineTable[uint16_t(a) >> 4]) == signX && ScriptMath::Sign(gCosineTable[uint16_t(a) >> 4]) == signZ;
    return legToA ? a : BitfsDrMetrics::RoughTargetAngleB(quadrant);
}

int16_t Scattershot_BitfsDr::CrossingAngle(int16_t firstCrossingAngle, int oscillation, int quadrant)
{
    const int16_t a = BitfsDrMetrics::RoughTargetAngleA(quadrant);
    const int16_t b = BitfsDrMetrics::RoughTargetAngleB(quadrant);
    const int16_t other = firstCrossingAngle == a ? b : a;
    return oscillation % 2 == 1 ? firstCrossingAngle : other;
}
