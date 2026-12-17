#include <Scattershot_BitfsScEnding.hpp>
#include <MarioDeath.hpp>
#include <ScriptMath.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

int16_t BitfsScEndingMetrics::RoughTargetAngle(int oscQuadrant, int targetQuadrant)
{
    // The run from the oscillation's corner to the adjacent target corner, along the edge the
    // two share: toward +x (16384), -x (-16384), +z (0) or -z (-32768).
    switch (oscQuadrant)
    {
    case 1:
        if (targetQuadrant == 2) return -32768;
        if (targetQuadrant == 4) return -16384;
        break;
    case 2:
        if (targetQuadrant == 3) return -16384;
        if (targetQuadrant == 1) return 0;
        break;
    case 3:
        if (targetQuadrant == 4) return 0;
        if (targetQuadrant == 2) return 16384;
        break;
    case 4:
        if (targetQuadrant == 1) return 16384;
        if (targetQuadrant == 3) return -32768;
        break;
    default:
        break;
    }
    throw std::runtime_error("Invalid quadrants: the target corner must be adjacent to the oscillation corner");
}

const char* BitfsScEndingMetrics::PhaseName(Phase phase)
{
    switch (phase)
    {
    case Phase::SWING: return "SWING";
    case Phase::DIVE: return "DIVE";
    case Phase::BRAKE: return "BRAKE";
    case Phase::EDGE: return "EDGE";
    case Phase::AIR: return "AIR";
    }
    return "?";
}

const char* BitfsScEndingMetrics::ApproachName(Approach approach, bool boosted)
{
    switch (approach)
    {
    case Approach::NONE: return boosted ? "BOOST" : "NONE";
    case Approach::DIVE_RECOVER: return boosted ? "BOOST_DIVE_RECOVER" : "DIVE_RECOVER";
    case Approach::BRAKE: return boosted ? "BOOST_BRAKE" : "BRAKE";
    case Approach::DIVE_SLIDE: return boosted ? "BOOST_DIVE_SLIDE" : "DIVE_SLIDE";
    case Approach::CROUCH_SLIDE: return boosted ? "BOOST_CROUCH_SLIDE" : "CROUCH_SLIDE";
    case Approach::RUN_OFF: return boosted ? "BOOST_RUN_OFF" : "RUN_OFF";
    }
    return "?";
}

BitfsScEndingMetrics::BitfsScEndingMetrics(const BitfsScEndingArgs& args) : _args(args)
{
    _roughTargetAngle = RoughTargetAngle(args.oscQuadrant, args.targetQuadrant);
    _edgeX = gSineTable[uint16_t(_roughTargetAngle) >> 4];
    _edgeZ = gCosineTable[uint16_t(_roughTargetAngle) >> 4];

    // The edge the run follows lies on the side whose sign the two corners share.
    if (CornerSignZ(args.oscQuadrant) == CornerSignZ(args.targetQuadrant))
    {
        _outX = 0.0f;
        _outZ = float(CornerSignZ(args.oscQuadrant));
    }
    else
    {
        _outX = float(CornerSignX(args.oscQuadrant));
        _outZ = 0.0f;
    }

    _squishOutX = float(args.squishEdgeX);
    _squishOutZ = float(args.squishEdgeZ);
    _squishAlongX = -_squishOutZ;
    _squishAlongZ = _squishOutX;
}

bool BitfsScEndingMetrics::validation() { return int64_t(GetCurrentFrame()) >= _args.initialFrame; }

bool BitfsScEndingMetrics::execution()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* pyramid = Pyramid();

    SetStateVariables(marioState, pyramid);

    int64_t currentFrame = GetCurrentFrame();
    CustomScriptStatus lastFrameState;
    if (currentFrame > _args.initialFrame)
        lastFrameState = GetMetrics(currentFrame - 1);

    // The normal the error is measured against: the config's target, or without one the
    // hand-over's own, the frame after initialFrame (the frame the error is conserved from),
    // carried from there; up to that frame this frame's, so the counts read zero.
    if (_args.targetGiven)
    {
        CustomStatus.targetNx = _args.targetNx;
        CustomStatus.targetNz = _args.targetNz;
    }
    else if (currentFrame > _args.initialFrame + 1 && lastFrameState.initialized)
    {
        CustomStatus.targetNx = lastFrameState.targetNx;
        CustomStatus.targetNz = lastFrameState.targetNz;
    }
    else
    {
        CustomStatus.targetNx = pyramid->oTiltingPyramidNormalX;
        CustomStatus.targetNz = pyramid->oTiltingPyramidNormalZ;
    }
    CalculateARE(pyramid, CustomStatus.targetNx, CustomStatus.targetNz);

    // The first frame: the run, nothing before it.
    if (!lastFrameState.initialized)
        return true;

    CalculatePhase(lastFrameState, marioState, pyramid);

    if ((CustomStatus.phase == Phase::BRAKE || CustomStatus.phase == Phase::EDGE) && CustomStatus.onPlatform)
        CustomStatus.edgeDistance = EdgeDistance(marioState, pyramid);

    SlowLeave(marioState, pyramid);

    // The falls from a departure the fall is the next move from, searched on this frame,
    // once: for the move that made the leave, which keeps it only where its fall has a
    // catch, and for every pellet that begins here and plays one of them (fallNext).
    if (CustomStatus.fallNext)
    {
        const Camera* camera = *(Camera**)(ReadState("gCamera"));
        const PushRange pushes = PushRange::Of((Object*)(ReadState("gObjectPool")), _args.bully, marioState->marioObj);
        const bool bDown = (GetInputs(currentFrame - 1).buttons & Buttons::B) != 0;
        CustomStatus.fall = SearchFall(_args, CustomStatus, marioState, pyramid, pushes, camera->yaw, bDown);
    }

    Probe(marioState, pyramid);

    return true;
}

bool BitfsScEndingMetrics::assertion() { return CustomStatus.initialized; }

Object* BitfsScEndingMetrics::Pyramid()
{
    Object* objectPool = (Object*)(ReadState("gObjectPool"));
    return &objectPool[_args.platform];
}

void BitfsScEndingMetrics::SetStateVariables(MarioState* marioState, Object* pyramid)
{
    CustomStatus.initialized = true;
    CustomStatus.frame = GetCurrentFrame();
    CustomStatus.marioX = marioState->pos[0];
    CustomStatus.marioY = marioState->pos[1];
    CustomStatus.marioZ = marioState->pos[2];
    CustomStatus.marioAction = marioState->action;
    CustomStatus.fSpd = marioState->forwardVel;
    CustomStatus.ySpd = marioState->vel[1];
    CustomStatus.faceYaw = marioState->faceAngle[1];
    CustomStatus.pyraNormX = pyramid->oTiltingPyramidNormalX;
    CustomStatus.pyraNormY = pyramid->oTiltingPyramidNormalY;
    CustomStatus.pyraNormZ = pyramid->oTiltingPyramidNormalZ;
    CustomStatus.xzSum = std::fabs(pyramid->oTiltingPyramidNormalX) + std::fabs(pyramid->oTiltingPyramidNormalZ);
    CustomStatus.onPlatform = marioState->marioObj->platform == pyramid;
}

void BitfsScEndingMetrics::CalculateARE(Object* pyramid, float targetNx, float targetNz)
{
    // The adjusted remainder error on each axis: the distance in ULPs from the target of the
    // normal stepped by 0.01 until within half a step of it, and the steps that took
    // (BitfsDrMetrics::CalculateARE; the glossary in AGENTS.md).
    float errorIncX = std::fabs(std::nextafter(targetNx, INFINITY) - targetNx);
    float errorIncZ = std::fabs(std::nextafter(targetNz, INFINITY) - targetNz);

    float errorX = (targetNx - pyramid->oTiltingPyramidNormalX) / errorIncX;
    float errorZ = (targetNz - pyramid->oTiltingPyramidNormalZ) / errorIncZ;

    float normalX = pyramid->oTiltingPyramidNormalX;
    for (int i = 0; i < 200; i++)
    {
        if (std::fabs(targetNx - normalX) <= 0.005f)
        {
            CustomStatus.adjustedRemainderError[0] = (targetNx - normalX) / errorIncX;
            CustomStatus.incrementFrames[0] = i * ScriptMath::Sign(errorX);
            break;
        }

        normalX += ScriptMath::Sign(errorX) * 0.01f;
    }

    float normalZ = pyramid->oTiltingPyramidNormalZ;
    for (int i = 0; i < 200; i++)
    {
        if (std::fabs(targetNz - normalZ) <= 0.005f)
        {
            CustomStatus.adjustedRemainderError[2] = (targetNz - normalZ) / errorIncZ;
            CustomStatus.incrementFrames[2] = i * ScriptMath::Sign(errorZ);
            break;
        }

        normalZ += ScriptMath::Sign(errorZ) * 0.01f;
    }
}

void BitfsScEndingMetrics::CalculatePhase(const CustomScriptStatus& last, MarioState* marioState, Object* pyramid)
{
    const uint32_t action = marioState->action;

    // What carries from frame to frame.
    CustomStatus.phase = last.phase;
    CustomStatus.approach = last.approach;
    CustomStatus.quickturn = last.quickturn;
    CustomStatus.boosted = last.boosted;
    CustomStatus.departed = last.departed;
    CustomStatus.departureFrame = last.departureFrame;
    CustomStatus.leaveAction = last.leaveAction;
    CustomStatus.leaveSpeed = last.leaveSpeed;
    CustomStatus.leaveYaw = last.leaveYaw;
    CustomStatus.leaveFirstPerson = last.leaveFirstPerson;
    CustomStatus.leaveEdgeDistance = last.leaveEdgeDistance;
    CustomStatus.leaveAtSquishEdge = last.leaveAtSquishEdge;
    CustomStatus.strainBackFrames = last.strainBackFrames;
    CustomStatus.nutLandings = last.nutLandings;

    // The C-up NUT spot trick (the glossary), told by the game's own state. The game keeps
    // the input flags of Mario's update until the next update, so at this frame's end they
    // say what this frame's update found: first person, and no floor within 100 under him.
    // He came into the frame walking or slowing down, at CUpNutSpeed or under, either way.
    // Then the walk became the slowdown, which stopped him, and idle became the fall, all
    // before any step of his on the ground (act_walking, act_decelerating,
    // check_common_idle_cancels), and the fall's own step ran on this frame with this
    // frame's stick. Faster than CUpNutSpeed he is not stopped: he takes his step first,
    // and a step off the edge is a walk off like any, with no such fall.
    //
    // The proof that it worked is his vertical speed as the frame ends (the maintainer,
    // 2026-12-16): CUpNutFallYSpeed, the 4 a fall's step takes off a speed of none. A step
    // off the edge ends its frame at 0. Where the fall's step left him is not asked. He
    // may be in the air past the edge, in a hover over the top, or landed back on the top:
    // a landing on a NUT spot drops him again on the next frame, and the trick has worked
    // all the same. Until that day the frame had to end in the air, which refused such a
    // landing, and with it a NUT spot chained from the trick.
    const bool cameSlow = (last.marioAction == ACT_WALKING || last.marioAction == ACT_DECELERATING)
        && std::fabs(last.fSpd) <= CUpNutSpeed;
    const bool firstPersonOffFloor = (marioState->input & INPUT_FIRST_PERSON) != 0 && (marioState->input & INPUT_OFF_FLOOR) != 0;
    const bool fell = cameSlow && firstPersonOffFloor && marioState->vel[1] == CUpNutFallYSpeed;
    // It is carried while that fall goes on and he has not departed. Every frame of a fall
    // takes 4 more off his vertical speed, and no frame on the ground takes any off: a
    // step on the ground leaves that speed as it is, or sets it to 0. So a frame on which
    // the speed fell is one more frame of the fall. With a stick back over the top the
    // fall's first frame is a hover, and the departure a later frame. After a landing on a
    // NUT spot the next frame drops him with no step of his own, and the speed falls again.
    // A Mario who lands anywhere else stands there, and one who slides or steps off the
    // edge after a landing does it on the ground: the speed does not fall, and the trick's
    // fall is over.
    const bool fallsOn = last.cUpNutFall && marioState->vel[1] < last.ySpd;
    CustomStatus.cUpNutFall = !last.departed && (fell || fallsOn);

    if (last.departed)
    {
        // The air: the pyramid may be his platform again for a frame or two of straining back,
        // or under a landing on the edge; both are counted, neither moves the target rule.
        CustomStatus.phase = Phase::AIR;
        if (CustomStatus.onPlatform && (action & ACT_FLAG_AIR))
            CustomStatus.strainBackFrames++;
        // A landing: from the air, or from another landing, where the frame dropped him from
        // a NUT spot and its fall landed him on the top again (a chain). Such a frame takes
        // a fall's 4 off his vertical speed. A Mario who stays landed has it set to 0.
        const bool chained = marioState->vel[1] < 0.0f && marioState->vel[1] < last.ySpd;
        if (CustomStatus.onPlatform && !(action & ACT_FLAG_AIR) && ((last.marioAction & ACT_FLAG_AIR) || chained))
            CustomStatus.nutLandings++;
        // The ceiling stop: a fall whose quarter step a side face did not let him take ends
        // the frame with no speed at all (common_air_action_step: mario_set_forward_vel
        // with 0, at 16 of speed or under). A frame of air without a stop sets his speed
        // on both axes from his forward speed and the stick's strain across it. So none
        // on either axis and none forward is the stop's own frame, unless he was within
        // the air's drag of no speed already and the stick is neutral; and it stays a
        // stop while he has no speed.
        const bool still = marioState->forwardVel == 0.0f && marioState->vel[0] == 0.0f && marioState->vel[2] == 0.0f;
        CustomStatus.ceilingStop = action == ACT_FREEFALL && still && (last.ceilingStop || std::fabs(last.fSpd) > AirDrag);
        return;
    }

    // The dive recover's flight (the maintainer, 2026-10-12): a rollout that rises over the
    // band of 4 with the pyramid still the floor under him, and lands back on it, is the
    // approach, not a departure; the normal steps toward flat on both axes while he is out
    // of the band, which the catch's rules judge from the normal itself. Past the
    // platform's edge the floor is the lava's, and the flight is a departure like any.
    const bool recoverFlight = (action == ACT_DIVE || action == ACT_DIVE_SLIDE || action == ACT_FORWARD_ROLLOUT)
        && marioState->floor != nullptr && marioState->floor->object == pyramid;
    if (!CustomStatus.onPlatform && !recoverFlight)
    {
        // The departure (the maintainer, 2026-10-05): the pyramid is not Mario's platform at
        // this frame's end, so from here its normal returns toward flat unless he lands back on
        // it. The target is judged on the squish cancel's frame, by the probe.
        CustomStatus.phase = Phase::AIR;
        CustomStatus.departed = true;
        CustomStatus.departureFrame = GetCurrentFrame();
        // An approach that departs on its own frame still names itself: a dive from a run
        // leaves the band at once unless the slope rises under it (the first run recorded
        // 2,689 such dives as no approach at all, 2026-10-06).
        if (CustomStatus.approach == Approach::NONE)
        {
            if (action == ACT_DIVE || action == ACT_DIVE_SLIDE || action == ACT_FORWARD_ROLLOUT)
                CustomStatus.approach = DiveApproach(action);
            else if (action == ACT_TURNING_AROUND || action == ACT_BRAKING || action == ACT_DECELERATING || action == ACT_BRAKING_STOP)
                CustomStatus.approach = Approach::BRAKE;
        }
        // A run off: he was running at over 16 on the frame before, whatever the approach
        // was until then (Approach has why 16).
        if ((last.marioAction == ACT_WALKING || last.marioAction == ACT_FINISH_TURNING_AROUND) && last.fSpd > RunOffSpeed
            && (action & ACT_FLAG_AIR) && action != ACT_DIVE && action != ACT_FORWARD_ROLLOUT)
            CustomStatus.approach = Approach::RUN_OFF;
        CustomStatus.leaveAction = last.marioAction;
        CustomStatus.leaveSpeed = last.fSpd;
        CustomStatus.leaveYaw = last.faceYaw;
        // A leave by the C-up NUT spot trick: the trick's fall is the one that departs. Being
        // in first person on this frame is not enough. A Mario who comes to the edge in
        // first person at over CUpNutSpeed steps off it, and that is a walk off like any.
        // Until 2026-12-16 this value was the first person alone, and every one of the
        // 7,489 squish cancels it marked in the solutions database was such a walk off
        // (ROADMAP 4.11).
        CustomStatus.leaveFirstPerson = CustomStatus.cUpNutFall;
        CustomStatus.leaveEdgeDistance = last.edgeDistance;
        CustomStatus.leaveAtSquishEdge = OverSquishEdge(marioState, pyramid);
        // The fall next: a run off's departure, or a walk off the edge, from idle or from a
        // slower walk than a run off's, that faces LeaveAlongFirst or more from straight
        // off the squish edge, either way. It is told by the game's state, whichever move
        // made the leave: the stage's leave along the edge makes such a leave, and so do
        // its other walks off the edge now and then. Not where the frame before had the
        // fall next already: that was the last frame before the C-up NUT spot trick's
        // fall (cUpNutNext), the fall was searched from there, and this frame is its
        // first.
        const bool walkedOff = action == ACT_FREEFALL && (last.marioAction == ACT_IDLE || last.marioAction == ACT_WALKING)
            && std::abs(int(int16_t(marioState->faceAngle[1] - atan2s(_squishOutZ, _squishOutX)))) >= LeaveAlongFirst;
        // And only a leave the stage keeps: off the squish edge, and no faster off it than
        // a leave may be. The stage refuses any other departure (its ValidateState has the
        // same two rules), so no move ever follows one and no one asks for its falls. A
        // move's trial leaves end on such frames by the thousand, and a search there would
        // be made for nothing.
        const float offEdge = _squishOutX * marioState->vel[0] + _squishOutZ * marioState->vel[2];
        const bool kept = CustomStatus.leaveAtSquishEdge && (_args.maxLeaveSpeed <= 0.0f || offEdge <= _args.maxLeaveSpeed);
        CustomStatus.fallNext = _args.weightFallToCatch > 0 && (action & ACT_FLAG_AIR) != 0
            && (CustomStatus.approach == Approach::RUN_OFF || walkedOff) && kept && !last.fallNext;
        return;
    }

    // The last frame before the C-up NUT spot trick's fall. The next frame falls whatever
    // is written on it, so the fall is the next move, and it is searched from here: its
    // first frame, the trick's own, with the rest of it (fallNext).
    CustomStatus.cUpNutNext = CUpNutNext(marioState, pyramid);
    CustomStatus.fallNext = _args.weightFallToCatch > 0 && CustomStatus.cUpNutNext;

    switch (last.phase)
    {
    case Phase::SWING:
        if (action == ACT_DIVE || action == ACT_DIVE_SLIDE || action == ACT_FORWARD_ROLLOUT)
        {
            CustomStatus.phase = Phase::DIVE;
            CustomStatus.approach = DiveApproach(action);
        }
        else if (action == ACT_TURNING_AROUND || action == ACT_BRAKING || action == ACT_DECELERATING || action == ACT_BRAKING_STOP)
        {
            CustomStatus.phase = Phase::BRAKE;
            CustomStatus.approach = Approach::BRAKE;
        }
        else if (action == ACT_CROUCH_SLIDE)
        {
            // Z on the run: a slide that slows up the slope by itself, a brake of its own kind.
            CustomStatus.phase = Phase::BRAKE;
            CustomStatus.approach = Approach::CROUCH_SLIDE;
        }
        break;

    case Phase::BRAKE:
        if ((action & ACT_FLAG_STATIONARY) || marioState->forwardVel == 0.0f)
            CustomStatus.phase = Phase::EDGE;
        else if ((action == ACT_WALKING || action == ACT_FINISH_TURNING_AROUND) && marioState->forwardVel > last.fSpd)
        {
            // Running again: an oscillation's turnaround, not the ending's brake.
            CustomStatus.phase = Phase::SWING;
            CustomStatus.approach = Approach::NONE;
        }
        break;

    case Phase::DIVE:
        // A rollout, or the landing after one, makes the dive a dive recover's, whichever way
        // it began: with the pause buffer off the recover's dive has no START to name it by.
        if (action == ACT_FORWARD_ROLLOUT || action == ACT_FREEFALL_LAND_STOP || action == ACT_FREEFALL_LAND || action == ACT_IDLE)
            CustomStatus.approach = Approach::DIVE_RECOVER;
        if (action == ACT_FREEFALL_LAND_STOP || action == ACT_FREEFALL_LAND || action == ACT_IDLE)
            CustomStatus.phase = Phase::EDGE;
        break;

    case Phase::EDGE:
        // The boost (the maintainer, 2026-11-30): a landing stop's first frame still has the
        // landing's speed, and a stick on it turns the stop into a run at that speed, on the
        // same frame; with Z as well the run is a crouch slide at once, and with the stick
        // held back a turnaround. The dive recover's speed is carried on, so the run is the
        // run again, or the brake has begun, and what follows names the approach.
        // With B as well the run dives on that same frame: a second dive recover's dive
        // (the maintainer, 2026-12-01), named as any dive is.
        if (last.marioAction == ACT_FREEFALL_LAND_STOP && last.fSpd != 0.0f && last.approach == Approach::DIVE_RECOVER
            && (action == ACT_DIVE || action == ACT_DIVE_SLIDE))
        {
            CustomStatus.boosted = true;
            CustomStatus.phase = Phase::DIVE;
            CustomStatus.approach = DiveApproach(action);
            break;
        }
        if (last.marioAction == ACT_FREEFALL_LAND_STOP && last.fSpd != 0.0f && last.approach == Approach::DIVE_RECOVER
            && (action == ACT_WALKING || action == ACT_CROUCH_SLIDE || action == ACT_TURNING_AROUND))
        {
            CustomStatus.boosted = true;
            CustomStatus.phase = action == ACT_WALKING ? Phase::SWING : Phase::BRAKE;
            CustomStatus.approach = action == ACT_WALKING ? Approach::NONE
                : action == ACT_CROUCH_SLIDE ? Approach::CROUCH_SLIDE : Approach::BRAKE;
            break;
        }

        // Running again: an oscillation's dive recover turn, not the ending's approach
        // (the oscillation stage's DiveRecoverTurn: a landing stop, a quickturn and the way
        // back). The script reads every frame from the fixer's hand-over on, the
        // oscillations among them, as it reads their turnarounds in the brake's phase. A
        // walk at over the run off's speed that is still gaining is a run, wherever the
        // stop before it was.
        if (CustomStatus.onPlatform && action == ACT_WALKING && marioState->forwardVel > RunOffSpeed
            && marioState->forwardVel > last.fSpd)
        {
            CustomStatus.phase = Phase::SWING;
            CustomStatus.approach = Approach::NONE;
            CustomStatus.quickturn = false;
            break;
        }

        // The quickturn: a minimum-magnitude stick for one frame takes a landing or braking
        // stop into walking at zero speed, and a released stick then takes that straight to
        // idle, where the stop's own animation would have held Mario for several frames.
        CustomStatus.walkedFromStop = action == ACT_WALKING && last.fSpd == 0.0f
            && (last.marioAction == ACT_FREEFALL_LAND_STOP || last.marioAction == ACT_BRAKING_STOP);
        if (action == ACT_IDLE && last.walkedFromStop)
            CustomStatus.quickturn = true;
        break;

    case Phase::AIR:
        break;
    }
}

BitfsScEndingMetrics::Approach BitfsScEndingMetrics::DiveApproach(uint32_t action)
{
    // The dive recover pauses on its dive's frame (PBDR), so that its rollout's B is a press;
    // the slide to the edge has no rollout and no pause.
    const bool paused = (GetInputs(GetCurrentFrame() - 1).buttons & Buttons::START) != 0;
    return paused || action == ACT_FORWARD_ROLLOUT ? Approach::DIVE_RECOVER : Approach::DIVE_SLIDE;
}

BitfsScEndingMetrics::Face BitfsScEndingMetrics::Face::Of(float normalX, float normalY, float normalZ, float homeX, float homeY, float homeZ)
{
    Face face;
    const float length = std::sqrt(normalX * normalX + normalY * normalY + normalZ * normalZ);
    face.ux = normalX / length;
    face.uy = normalY / length;
    face.uz = normalZ / length;
    face.s = std::sqrt(face.ux * face.ux + face.uy * face.uy);
    face.nx = normalX;
    face.ny = normalY;
    face.nz = normalZ;
    face.homeX = homeX;
    face.homeY = homeY;
    face.homeZ = homeZ;
    return face;
}

BitfsScEndingMetrics::Face BitfsScEndingMetrics::Face::Of(const Object* pyramid)
{
    return Of(pyramid->oTiltingPyramidNormalX, pyramid->oTiltingPyramidNormalY, pyramid->oTiltingPyramidNormalZ, pyramid->oPosX, pyramid->oPosY, pyramid->oPosZ);
}

// The air model (AirStep): the decomp copies' arithmetic, float by float in their order
// (tilting_inverted_pyramid.inc, math_util.inc, object_helpers.inc, surface_load.inc,
// surface_collision.inc, mario_actions_airborne.inc, mario_step.inc,
// platform_displacement.inc). A double appears only where the decomp writes one.

// The inverted pyramid's collision: the top's square and its two triangles.
static constexpr int16_t TopVertices[4][3] = { { 307, 307, -306 }, { -306, 307, 307 }, { 307, 307, 307 }, { -306, 307, -306 } };
static constexpr int TopTriangles[2][3] = { { 0, 1, 2 }, { 0, 3, 1 } };
// The four sides: two of the top's corners and the apex, 4, in the order and with the
// vertex order of the game's collision data (its triangles 2 1 4, 4 3 2, 0 4 1 and 4 0 3
// of the vertices A, D, B, C and the apex, read from the pyramid's collisionData,
// 2026-11-30).
static constexpr int ApexVertex = 4;
static constexpr int SideTriangles[4][3] = { { 1, 3, 4 }, { 4, 2, 1 }, { 0, 4, 3 }, { 4, 0, 2 } };

float BitfsScEndingMetrics::AirStep::ApproachByIncrement(float goal, float src, float inc)
{
    float newVal;
    if (src <= goal)
    {
        if (goal - src < inc)
            newVal = goal;
        else
            newVal = src + inc;
    }
    else if (goal - src > -inc)
        newVal = goal;
    else
        newVal = src - inc;
    return newVal;
}

float BitfsScEndingMetrics::AirStep::ApproachF32(float current, float target, float inc, float dec)
{
    if (current < target)
    {
        current += inc;
        if (current > target)
            current = target;
    }
    else
    {
        current -= dec;
        if (current < target)
            current = target;
    }
    return current;
}

void BitfsScEndingMetrics::AirStep::Normalize(float v[3])
{
    const float invsqrt = 1.0f / std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] *= invsqrt;
    v[1] *= invsqrt;
    v[2] *= invsqrt;
}

void BitfsScEndingMetrics::AirStep::Cross(float dest[3], const float a[3], const float b[3])
{
    dest[0] = a[1] * b[2] - b[1] * a[2];
    dest[1] = a[2] * b[0] - b[2] * a[0];
    dest[2] = a[0] * b[1] - b[0] * a[1];
}

void BitfsScEndingMetrics::AirStep::LinearMul(const float rows[3][3], float dest[3], const float v[3])
{
    for (int i = 0; i < 3; i++)
        dest[i] = rows[0][i] * v[0] + rows[1][i] * v[1] + rows[2][i] * v[2];
}

BitfsScEndingMetrics::AirStep::Pyramid BitfsScEndingMetrics::AirStep::Pyramid::Of(const Object* pyramid)
{
    Pyramid made = Of(pyramid->oTiltingPyramidNormalX, pyramid->oTiltingPyramidNormalY, pyramid->oTiltingPyramidNormalZ, pyramid->oPosX, pyramid->oPosY, pyramid->oPosZ);
    made.marioOnPlatform = pyramid->oTiltingPyramidMarioOnPlatform == 1;
    return made;
}

BitfsScEndingMetrics::AirStep::Pyramid BitfsScEndingMetrics::AirStep::Pyramid::Of(float nx, float ny, float nz, float homeX, float homeY, float homeZ)
{
    Pyramid pyramid;
    pyramid.homeX = homeX;
    pyramid.homeY = homeY;
    pyramid.homeZ = homeZ;
    pyramid.nx = nx;
    pyramid.ny = ny;
    pyramid.nz = nz;
    pyramid.Place();
    return pyramid;
}

void BitfsScEndingMetrics::AirStep::Pyramid::Place()
{
    // mtxf_align_terrain_normal with yaw 0, then transform_object_vertices (the scale 1) and
    // read_surface_data for each of the top's triangles.
    const float lateral[3] = { gSineTable[0], 0.0f, gCosineTable[0] };
    float up[3] = { nx, ny, nz };
    Normalize(up);
    float left[3];
    Cross(left, up, lateral);
    Normalize(left);
    float forward[3];
    Cross(forward, left, up);
    Normalize(forward);
    for (int i = 0; i < 3; i++)
    {
        rows[0][i] = left[i];
        rows[1][i] = up[i];
        rows[2][i] = forward[i];
    }
    const float home[3] = { homeX, homeY, homeZ };
    int16_t world[4][3];
    for (int v = 0; v < 4; v++)
    {
        const float vx = float(TopVertices[v][0]);
        const float vy = float(TopVertices[v][1]);
        const float vz = float(TopVertices[v][2]);
        for (int i = 0; i < 3; i++)
            world[v][i] = int16_t(vx * rows[0][i] + vy * rows[1][i] + vz * rows[2][i] + home[i]);
    }
    for (int i = 0; i < 3; i++)
    {
        for (int v = 0; v < 4; v++)
            corner[v][i] = world[v][i];
        apex[i] = int16_t(home[i]); // the collision's vertex (0, 0, 0)
    }
    for (int t = 0; t < 2; t++)
    {
        Triangle& triangle = top[t];
        for (int k = 0; k < 3; k++)
        {
            for (int i = 0; i < 3; i++)
                triangle.v[k][i] = world[TopTriangles[t][k]][i];
        }
        const int32_t x1 = triangle.v[0][0], y1 = triangle.v[0][1], z1 = triangle.v[0][2];
        const int32_t x2 = triangle.v[1][0], y2 = triangle.v[1][1], z2 = triangle.v[1][2];
        const int32_t x3 = triangle.v[2][0], y3 = triangle.v[2][1], z3 = triangle.v[2][2];
        float tx = float((y2 - y1) * (z3 - z2) - (z2 - z1) * (y3 - y2));
        float ty = float((z2 - z1) * (x3 - x2) - (x2 - x1) * (z3 - z2));
        float tz = float((x2 - x1) * (y3 - y2) - (y2 - y1) * (x3 - x2));
        float mag = std::sqrt(tx * tx + ty * ty + tz * tz);
        mag = float(1.0 / mag);
        tx *= mag;
        ty *= mag;
        tz *= mag;
        triangle.nx = tx;
        triangle.ny = ty;
        triangle.nz = tz;
        triangle.originOffset = -(tx * float(x1) + ty * float(y1) + tz * float(z1));
    }
}

void BitfsScEndingMetrics::AirStep::Pyramid::Tilt(float& marioX, float& marioY, float& marioZ, bool onPlatform)
{
    float dx, dy, dz;
    float dist[3] = { 0.0f, 0.0f, 0.0f };
    float before[3] = { 0.0f, 0.0f, 0.0f };
    if (onPlatform)
    {
        dist[0] = marioX - homeX;
        dist[1] = marioY - homeY;
        dist[2] = marioZ - homeZ;
        LinearMul(rows, before, dist);
        dx = marioX - homeX;
        dy = 500.0f;
        dz = marioZ - homeZ;
        float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        d = float(1.0 / d);
        dx *= d;
        dy *= d;
        dz *= d;
    }
    else
    {
        dx = 0.0f;
        dy = 1.0f;
        dz = 0.0f;
    }
    nx = ApproachByIncrement(dx, nx, 0.01f);
    ny = ApproachByIncrement(dy, ny, 0.01f);
    nz = ApproachByIncrement(dz, nz, 0.01f);
    Place();
    // The carry is for a Mario who was the platform's at the tilt before as well: the game
    // sets oTiltingPyramidMarioOnPlatform on a frame he is on it and moves him only where it
    // was already set. On his first frame back on it the pyramid tilts toward him and he is
    // not moved. Until 2026-11-30 the model moved him at once, which put the frame after a
    // hover, and a dive recover's frame after Mario had come back onto the platform, a few
    // units off the game's (ROADMAP 4.27).
    if (onPlatform && marioOnPlatform)
    {
        float after[3];
        LinearMul(rows, after, dist);
        marioX += after[0] - before[0];
        marioY += after[1] - before[1];
        marioZ += after[2] - before[2];
    }
    marioOnPlatform = onPlatform;
}

float BitfsScEndingMetrics::AirStep::Pyramid::FindFloor(float x, float y, float z, bool& isTop) const
{
    bool underTop;
    return FindFloor(x, y, z, isTop, underTop);
}

float BitfsScEndingMetrics::AirStep::Pyramid::FindFloor(float x, float y, float z, bool& isTop, bool& underTop) const
{
    // find_floor and find_floor_from_list on the top's triangles, the lava the static floor.
    const int32_t xi = int16_t(x);
    const int32_t yi = int16_t(y);
    const int32_t zi = int16_t(z);
    float height = LavaHeight;
    isTop = false;
    underTop = false;
    for (const Triangle& triangle : top)
    {
        const int32_t x1 = triangle.v[0][0], z1 = triangle.v[0][2];
        const int32_t x2 = triangle.v[1][0], z2 = triangle.v[1][2];
        if ((z1 - zi) * (x2 - x1) - (x1 - xi) * (z2 - z1) < 0)
            continue;
        const int32_t x3 = triangle.v[2][0], z3 = triangle.v[2][2];
        if ((z2 - zi) * (x3 - x2) - (x2 - xi) * (z3 - z2) < 0)
            continue;
        if ((z3 - zi) * (x1 - x3) - (x3 - xi) * (z1 - z3) < 0)
            continue;
        if (triangle.ny == 0.0f)
            continue;
        const float topHeight = -(float(xi) * triangle.nx + triangle.nz * float(zi) + triangle.originOffset) / triangle.ny;
        if (float(yi) - (topHeight + -78.0f) < 0.0f)
        {
            underTop = true;
            continue;
        }
        if (topHeight > height)
        {
            height = topHeight;
            isTop = true;
        }
        break;
    }
    return height;
}

const BitfsScEndingMetrics::AirStep::Pyramid::Triangle* BitfsScEndingMetrics::AirStep::Pyramid::TopAt(float x, float y, float z, float& height) const
{
    // FindFloor's tests, for the triangle itself.
    const int32_t xi = int16_t(x);
    const int32_t yi = int16_t(y);
    const int32_t zi = int16_t(z);
    for (const Triangle& triangle : top)
    {
        const int32_t x1 = triangle.v[0][0], z1 = triangle.v[0][2];
        const int32_t x2 = triangle.v[1][0], z2 = triangle.v[1][2];
        if ((z1 - zi) * (x2 - x1) - (x1 - xi) * (z2 - z1) < 0)
            continue;
        const int32_t x3 = triangle.v[2][0], z3 = triangle.v[2][2];
        if ((z2 - zi) * (x3 - x2) - (x2 - xi) * (z3 - z2) < 0)
            continue;
        if ((z3 - zi) * (x1 - x3) - (x3 - xi) * (z1 - z3) < 0)
            continue;
        if (triangle.ny == 0.0f)
            continue;
        const float topHeight = -(float(xi) * triangle.nx + triangle.nz * float(zi) + triangle.originOffset) / triangle.ny;
        if (float(yi) - (topHeight + -78.0f) < 0.0f)
            continue;
        if (!(topHeight > LavaHeight))
            return nullptr;
        height = topHeight;
        return &triangle;
    }
    return nullptr;
}

float BitfsScEndingMetrics::AirStep::Pyramid::FindCeil(float x, float y, float z) const
{
    // find_ceil and find_ceil_from_list on the four sides. The game keeps a cell's
    // ceilings by the height of their first vertex, the lowest first, and those of one
    // height in the order they were added (add_surface_to_cell); it takes the first that
    // is over the position.
    const int32_t xi = int16_t(x);
    const int32_t yi = int16_t(y);
    const int32_t zi = int16_t(z);
    int order[4] = { 0, 1, 2, 3 };
    auto firstHeight = [&](int side) { return SideTriangles[side][0] == ApexVertex ? apex[1] : corner[SideTriangles[side][0]][1]; };
    for (int i = 1; i < 4; i++)
    {
        for (int j = i; j > 0 && firstHeight(order[j]) < firstHeight(order[j - 1]); j--)
            std::swap(order[j], order[j - 1]);
    }
    for (int side : order)
    {
        const int16_t* v1 = SideTriangles[side][0] == ApexVertex ? apex : corner[SideTriangles[side][0]];
        const int16_t* v2 = SideTriangles[side][1] == ApexVertex ? apex : corner[SideTriangles[side][1]];
        const int16_t* v3 = SideTriangles[side][2] == ApexVertex ? apex : corner[SideTriangles[side][2]];
        const int32_t x1 = v1[0], z1 = v1[2];
        const int32_t x2 = v2[0], z2 = v2[2];
        if ((z1 - zi) * (x2 - x1) - (x1 - xi) * (z2 - z1) > 0)
            continue;
        const int32_t x3 = v3[0], z3 = v3[2];
        if ((z2 - zi) * (x3 - x2) - (x2 - xi) * (z3 - z2) > 0)
            continue;
        if ((z3 - zi) * (x1 - x3) - (x3 - xi) * (z1 - z3) > 0)
            continue;

        // The side's plane, as read_surface_data makes it. A side whose normal's y is not
        // under -0.01 is no ceiling: the game keeps it among the walls or the floors.
        const int32_t y1 = v1[1], y2 = v2[1], y3 = v3[1];
        float nx = float((y2 - y1) * (z3 - z2) - (z2 - z1) * (y3 - y2));
        float ny = float((z2 - z1) * (x3 - x2) - (x2 - x1) * (z3 - z2));
        float nz = float((x2 - x1) * (y3 - y2) - (y2 - y1) * (x3 - x2));
        float mag = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (mag < 0.0001)
            continue;
        mag = float(1.0 / mag);
        nx *= mag;
        ny *= mag;
        nz *= mag;
        if (!(ny < -0.01))
            continue;
        const float originOffset = -(nx * float(x1) + ny * float(y1) + nz * float(z1));
        const float height = -(float(xi) * nx + nz * float(zi) + originOffset) / ny;
        // A ceiling more than 78 under the position is not over it.
        if (float(yi) - (height - -78.0f) > 0.0f)
            continue;
        return height;
    }
    return NoCeiling;
}

bool BitfsScEndingMetrics::AirStep::Pyramid::Squishes(float x, float y, float z) const
{
    // update_mario_geometry_inputs: his floor, the ceiling from 80 over it, and
    // INPUT_SQUISHED where one of them is the pyramid's and they are within SquishSpace.
    // Over the top there is no ceiling; beside it neither; so it is a Mario under the top
    // with a side face over him and the lava his floor.
    bool isTop, underTop;
    const float floorHeight = FindFloor(x, y, z, isTop, underTop);
    if (!underTop)
        return false;
    const float space = FindCeil(x, floorHeight + 80.0f, z) - floorHeight;
    return 0.0f <= space && space <= SquishSpace;
}

bool BitfsScEndingMetrics::AirStep::Pyramid::NutSpot(float x, float y, float z) const
{
    // The next tilt, toward him, which carries him where he was the platform's at the tilt
    // before as well. Then the game's own test of his floor, on the top as that tilt
    // placed it and on his position as it left him, both truncated to whole numbers
    // (update_mario_geometry_inputs, INPUT_OFF_FLOOR).
    Pyramid tilted = *this;
    tilted.Tilt(x, y, z, true);
    bool isTop;
    const float floorHeight = tilted.FindFloor(x, y, z, isTop);
    return !isTop && y > floorHeight + 100.0f;
}

BitfsScEndingMetrics::AirStep::Mario BitfsScEndingMetrics::AirStep::Mario::Of(const MarioState* marioState, const Object* pyramid)
{
    Mario mario;
    mario.x = marioState->pos[0];
    mario.y = marioState->pos[1];
    mario.z = marioState->pos[2];
    mario.vx = marioState->vel[0];
    mario.vy = marioState->vel[1];
    mario.vz = marioState->vel[2];
    mario.forwardVel = marioState->forwardVel;
    mario.yaw = marioState->faceAngle[1];
    mario.action = marioState->action;
    mario.onPlatform = marioState->marioObj->platform == pyramid;
    mario.floorHeight = marioState->floorHeight;
    mario.floorIsTop = marioState->floor != nullptr && marioState->floor->object == pyramid;
    return mario;
}

void BitfsScEndingMetrics::AirStep::UpdateAirWithoutTurn(Mario& mario, int16_t intendedYaw, float intendedMag)
{
    float sidewaysSpeed = 0.0f;
    const float dragThreshold = 32.0f;
    mario.forwardVel = ApproachF32(mario.forwardVel, 0.0f, 0.35f, 0.35f);
    if (intendedMag > 0.0f)
    {
        const int16_t intendedDYaw = int16_t(intendedYaw - mario.yaw);
        const float magnitude = intendedMag / 32.0f;
        mario.forwardVel += magnitude * gCosineTable[uint16_t(intendedDYaw) >> 4] * 1.5f;
        sidewaysSpeed = magnitude * gSineTable[uint16_t(intendedDYaw) >> 4] * 10.0f;
    }
    if (mario.forwardVel > dragThreshold)
        mario.forwardVel -= 1.0f;
    if (mario.forwardVel < -16.0f)
        mario.forwardVel += 2.0f;
    float slideVelX = mario.forwardVel * gSineTable[uint16_t(mario.yaw) >> 4];
    float slideVelZ = mario.forwardVel * gCosineTable[uint16_t(mario.yaw) >> 4];
    slideVelX += sidewaysSpeed * gSineTable[uint16_t(int16_t(mario.yaw + 0x4000)) >> 4];
    slideVelZ += sidewaysSpeed * gCosineTable[uint16_t(int16_t(mario.yaw + 0x4000)) >> 4];
    mario.vx = slideVelX;
    mario.vz = slideVelZ;
}

bool BitfsScEndingMetrics::AirStep::PerformAirStep(Mario& mario, const Pyramid& pyramid)
{
    // The four quarter steps (perform_air_quarter_step, no walls), then gravity. A quarter
    // step to a place under the top, where a side face is a ceiling within 160 over him,
    // is not taken: only his height changes, and the step's result is the wall's
    // (AIR_STEP_HIT_WALL), which the later quarter steps do not take back. So a falling
    // Mario cannot move in under the squish edge. The sweeping edge comes over him, and
    // there he stays until a step takes him out again or the side squishes him.
    bool landed = false;
    bool hitWall = false;
    bool floorKnown = false; // his floor's height is this frame's: a quarter step set it, or it was read
    for (int i = 0; i < 4; i++)
    {
        const float nextX = mario.x + mario.vx / 4.0f;
        const float nextY = mario.y + mario.vy / 4.0f;
        const float nextZ = mario.z + mario.vz / 4.0f;
        bool isTop, underTop;
        const float floorHeight = pyramid.FindFloor(nextX, nextY, nextZ, isTop, underTop);
        const float ceilHeight = underTop ? pyramid.FindCeil(nextX, floorHeight + 80.0f, nextZ) : Pyramid::NoCeiling;
        if (nextY <= floorHeight)
        {
            // A landing under a ceiling within 160 of the floor does not move him.
            if (ceilHeight - floorHeight > 160.0f)
            {
                mario.x = nextX;
                mario.z = nextZ;
                mario.floorHeight = floorHeight;
                mario.floorIsTop = isTop;
            }
            mario.y = floorHeight;
            landed = true;
            break;
        }
        if (nextY + 160.0f > ceilHeight)
        {
            if (mario.vy >= 0.0f)
            {
                // Rising or level: the step is dropped whole and his vertical speed with it.
                mario.vy = 0.0f;
                continue;
            }
            // His floor as the frame began (update_mario_geometry_inputs), where no quarter
            // step has set it since.
            if (!floorKnown)
            {
                mario.floorHeight = pyramid.FindFloor(mario.x, mario.y, mario.z, mario.floorIsTop);
                floorKnown = true;
            }
            if (nextY <= mario.floorHeight)
            {
                mario.y = mario.floorHeight;
                landed = true;
                break;
            }
            mario.y = nextY;
            hitWall = true;
            continue;
        }
        mario.x = nextX;
        mario.y = nextY;
        mario.z = nextZ;
        mario.floorHeight = floorHeight;
        mario.floorIsTop = isTop;
        floorKnown = true;
    }
    mario.vy -= 4.0f;
    if (mario.vy < -75.0f)
        mario.vy = -75.0f;
    mario.hitWall = hitWall && !landed;
    return landed;
}

bool BitfsScEndingMetrics::AirStep::Plays(const Mario& mario, float intendedMag, bool bPressed)
{
    switch (mario.action)
    {
    case ACT_WALKING:
        // check_ground_dive_or_punch: the dive needs B, 29 of speed and a stick over 48 raw,
        // which is an intended magnitude over 18.
        return bPressed && !(mario.forwardVel < 29.0f) && !(intendedMag <= 18.0f);
    case ACT_DIVE_SLIDE:
        // act_dive_slide: B is the rollout's press.
        return bPressed;
    case ACT_FREEFALL:
    case ACT_DIVE:
    case ACT_FORWARD_ROLLOUT:
        return true;
    default:
        return false;
    }
}

bool BitfsScEndingMetrics::AirStep::Frame(Mario& mario, Pyramid& pyramid, int16_t intendedYaw, float intendedMag, bool bPressed)
{
    if (!Plays(mario, intendedMag, bPressed))
        return false;
    pyramid.Tilt(mario.x, mario.y, mario.z, mario.onPlatform);
    return FrameOnTilted(mario, pyramid, intendedYaw, intendedMag, bPressed);
}

bool BitfsScEndingMetrics::AirStep::FrameOnTilted(Mario& mario, const Pyramid& pyramid, int16_t intendedYaw, float intendedMag, bool bPressed)
{
    if (!Plays(mario, intendedMag, bPressed))
        return false;
    uint32_t action = mario.action;
    if (action == ACT_WALKING)
    {
        // set_mario_action_airborne adds 15 of speed to the dive, 48 at most.
        float forwardVel = mario.forwardVel + 15.0f;
        if (forwardVel > 48.0f)
            forwardVel = 48.0f;
        mario.vy = 20.0f;
        mario.forwardVel = forwardVel;
        action = ACT_DIVE;
    }
    else if (action == ACT_DIVE_SLIDE)
    {
        // act_forward_rollout's first frame.
        mario.vy = 30.0f;
        action = ACT_FORWARD_ROLLOUT;
    }
    else if (action == ACT_FREEFALL && bPressed)
    {
        // act_freefall: B is the dive in the air, set_mario_action_airborne's 15 more speed,
        // the vertical speed kept, and act_dive's frame after it.
        float forwardVel = mario.forwardVel + 15.0f;
        if (forwardVel > 48.0f)
            forwardVel = 48.0f;
        mario.forwardVel = forwardVel;
        action = ACT_DIVE;
    }
    UpdateAirWithoutTurn(mario, intendedYaw, intendedMag);
    mario.landed = PerformAirStep(mario, pyramid);
    if (mario.hitWall)
    {
        // What the action does with the wall's result. A rollout, and a fall at 16 of speed
        // or under, lose their speed (mario_set_forward_vel with 0). A faster fall and a
        // dive bonk: an action the model does not play, so the frame is the last it has.
        // The bonk leaves Mario's facing as it was, since the side face is a ceiling and no
        // wall is referenced, and sets his speed (mario_set_forward_vel): a dive's is negated
        // (act_dive, mario_bonk_reflection), a fall's under 38 is 8 backward
        // (common_air_action_step), and a fall's from 38 is kept.
        if (action == ACT_FORWARD_ROLLOUT || (action == ACT_FREEFALL && !(mario.forwardVel > 16.0f)))
        {
            mario.forwardVel = 0.0f;
            mario.vx = 0.0f;
            mario.vz = 0.0f;
        }
        else
        {
            const bool softBonk = action == ACT_FREEFALL && mario.forwardVel < 38.0f;
            if (action == ACT_DIVE || softBonk)
            {
                mario.forwardVel = softBonk ? -8.0f : -mario.forwardVel;
                mario.vx = gSineTable[uint16_t(mario.yaw) >> 4] * mario.forwardVel;
                mario.vz = gCosineTable[uint16_t(mario.yaw) >> 4] * mario.forwardVel;
            }
            action = softBonk ? ACT_SOFT_BONK : ACT_BACKWARD_AIR_KB;
        }
    }
    mario.action = mario.landed ? (action == ACT_DIVE ? ACT_DIVE_SLIDE : action == ACT_FREEFALL ? ACT_FREEFALL_LAND : ACT_FREEFALL_LAND_STOP) : action;
    // update_mario_platform, at the end of the frame.
    bool isTop;
    const float floorHeight = pyramid.FindFloor(mario.x, mario.y, mario.z, isTop);
    mario.onPlatform = isTop && std::fabs(mario.y - floorHeight) < 4.0f;
    return true;
}

// The collision data's square is (307, 307, -306) to (-306, 307, 307): the edges on the
// negative sides are a unit nearer the apex.
static float FaceExtent(int sign)
{
    return sign > 0 ? BitfsScEndingMetrics::Face::HalfWidth : -(BitfsScEndingMetrics::Face::HalfWidth - 1.0f);
}

float BitfsScEndingMetrics::Face::Out(int outX, int outZ, float x, float z) const
{
    return float(outX) * (x - homeX) + float(outZ) * (z - homeZ);
}

float BitfsScEndingMetrics::Face::EdgeOut(int outX, int outZ, [[maybe_unused]] float x, float z) const
{
    // A vertex (X, HalfWidth, Z) of the top lies at home + X left + HalfWidth up + Z forward,
    // left (uy, -ux, 0) / s and forward (-ux uz, -uy uz, s^2) / s.
    if (outX != 0)
    {
        // A z-aligned edge, at the point's z (its local Z there): its x moves with Z.
        const float X = FaceExtent(outX);
        const float Z = (z - homeZ - HalfWidth * uz) / s;
        const float edgeX = X * uy / s + HalfWidth * ux - Z * ux * uz / s;
        return float(outX) * edgeX;
    }
    // An x-aligned edge: one z along its length.
    const float Z = FaceExtent(outZ);
    const float edgeZ = Z * s + HalfWidth * uz;
    return float(outZ) * edgeZ;
}

float BitfsScEndingMetrics::Face::CornerAlong(int outX, int outZ, float alongX, float alongZ) const
{
    if (outX != 0)
    {
        // The z-aligned edge's ends: along z.
        const float Z = FaceExtent(alongZ > 0.0f ? 1 : -1);
        return alongZ * (Z * s + HalfWidth * uz);
    }
    // The x-aligned edge's ends: along x, at the edge's own Z.
    const float X = FaceExtent(alongX > 0.0f ? 1 : -1);
    const float Z = FaceExtent(outZ);
    return alongX * (X * uy / s + HalfWidth * ux - Z * ux * uz / s);
}

float BitfsScEndingMetrics::Face::TopHeight(float x, float z) const
{
    // The plane through the top's center, home + HalfWidth up, with the normal up.
    const float centerX = homeX + HalfWidth * ux;
    const float centerY = homeY + HalfWidth * uy;
    const float centerZ = homeZ + HalfWidth * uz;
    return centerY - (ux * (x - centerX) + uz * (z - centerZ)) / uy;
}

float BitfsScEndingMetrics::Face::SideHeight(int outX, int outZ, float x, float z) const
{
    // The side's plane holds the apex and the edge, Y = k X for a z-aligned edge and Y = k Z
    // for an x-aligned one, k the top's height over the edge's extent; the point's local X
    // and Z from its x and z, then its height.
    const float lx = uy / s;
    const float ly = -ux / s;
    const float fx = -ux * uz / s;
    const float fy = -uy * uz / s;
    const float fz = s;
    const float dx = x - homeX;
    const float dz = z - homeZ;
    float X, Y, Z;
    if (outX != 0)
    {
        const float k = HalfWidth / FaceExtent(outX);
        X = (dx - fx * dz / fz) / (lx + k * ux - k * fx * uz / fz);
        Y = k * X;
        Z = (dz - Y * uz) / fz;
    }
    else
    {
        const float k = HalfWidth / FaceExtent(outZ);
        Z = dz / (fz + k * uz);
        Y = k * Z;
        X = (dx - Y * ux - Z * fx) / lx;
    }
    return homeY + X * ly + Y * uy + Z * fy;
}

float BitfsScEndingMetrics::Face::SideNormalY(int outX, int outZ) const
{
    // The plane Y = k X (a z-aligned edge) or Y = k Z (an x-aligned one), k signed by the
    // edge's extent, has the normal (k, -1, 0) or (0, -1, k) over its length, outward and
    // down; in the world, k left - up or -up + k forward.
    const float k = HalfWidth / FaceExtent(outX != 0 ? outX : outZ);
    const float ly = -ux / s;
    const float fy = -uy * uz / s;
    return ((outX != 0 ? k * ly : 0.0f) - uy + (outZ != 0 ? k * fy : 0.0f)) / std::sqrt(1.0f + k * k);
}

void BitfsScEndingMetrics::Face::SideNormalDirection(int outX, int outZ, float& dirX, float& dirZ) const
{
    const float k = HalfWidth / FaceExtent(outX != 0 ? outX : outZ);
    const float lx = uy / s;
    const float fx = -ux * uz / s;
    const float fz = s;
    const float nx = (outX != 0 ? k * lx : 0.0f) - ux + (outZ != 0 ? k * fx : 0.0f);
    const float nz = -uz + (outZ != 0 ? k * fz : 0.0f);
    const float length = std::sqrt(nx * nx + nz * nz);
    dirX = nx / length;
    dirZ = nz / length;
}

float BitfsScEndingMetrics::Face::Rise(float dirX, float dirZ) const
{
    return -(ux * dirX + uz * dirZ) / uy;
}

BitfsScEndingMetrics::Face BitfsScEndingMetrics::NextFace(const Object* pyramid)
{
    return NextFace(Face::Of(pyramid));
}

BitfsScEndingMetrics::Face BitfsScEndingMetrics::NextFace(const Face& face)
{
    // approach_by_increment(goal, src, 0.01f) toward flat, (0, 1, 0), on each component.
    auto step = [](float goal, float src)
    {
        if (src <= goal)
            return goal - src < 0.01f ? goal : src + 0.01f;
        return goal - src > -0.01f ? goal : src - 0.01f;
    };
    return Face::Of(step(0.0f, face.nx), step(1.0f, face.ny), step(0.0f, face.nz), face.homeX, face.homeY, face.homeZ);
}

bool BitfsScEndingMetrics::SideSteepAfter(const Face& face, int outX, int outZ, int steps, int platformSteps)
{
    float nx = face.nx;
    float ny = face.ny;
    float nz = face.nz;
    float& across = outX != 0 ? nx : nz;
    float& along = outX != 0 ? nz : nx;
    const float offSteps = float(steps - platformSteps);
    across = (across < 0.0f ? -1.0f : 1.0f) * std::max(0.0f, std::fabs(across) - 0.01f * float(steps));
    along = (along < 0.0f ? -1.0f : 1.0f) * std::max(0.0f, std::fabs(along) + 0.01f * float(platformSteps) - 0.01f * offSteps);
    ny = std::min(1.0f, ny - 0.01f * float(platformSteps) + 0.01f * offSteps);
    return Face::Of(nx, ny, nz, face.homeX, face.homeY, face.homeZ).SideNormalY(outX, outZ) > SteepCeiling - SteepSlack;
}

int BitfsScEndingMetrics::SteepFramesAfter(const Face& face, int outX, int outZ)
{
    int frames = 0;
    for (Face later = NextFace(face); frames < 64 && later.SideNormalY(outX, outZ) > SteepCeiling; later = NextFace(later))
        frames++;
    return frames;
}

int BitfsScEndingMetrics::CatchPlacements(const Face& next, int outX, int outZ, float x, float y, float z, const PushRange& pushes, std::array<Placement, MaxPlacements>& placements)
{
    // The squish: INPUT_SQUISHED at the frame's start, from where Mario is against the frame's
    // face: inside its edge, the top more than FloorReach above him (his floor the lava, not
    // the top), the side within SquishSpace of the lava.
    const float marioOut = next.Out(outX, outZ, x, z);
    if (next.EdgeOut(outX, outZ, x, z) - marioOut < -DepthSlack)
        return -1;
    if (next.TopHeight(x, z) <= y + FloorReach - CatchSlack)
        return -1;
    if (next.SideHeight(outX, outZ, x, z) - LavaHeight > SquishSpace + CatchSlack)
        return -1;

    // The cancel: the side steep, and the squished walk along its normal, SquishWalk in four
    // quarter steps, each the floor's normal y times a quarter: the lava's 1 for the first,
    // the top's uy once a step has snapped him onto it. So the pushed spot is in a strip
    // inside the edge: deep enough that the first step is still over the top, and shallow
    // enough that the last is past the edge. A push is tried at the strip's middle, and
    // StripInset inside and outside either end of it: the edge is this geometry's, good to
    // a unit, so the game's strip can begin or end that much to either side.
    if (next.SideNormalY(outX, outZ) <= SteepCeiling - SteepSlack)
        return 0;
    float walkX, walkZ;
    next.SideNormalDirection(outX, outZ, walkX, walkZ);
    const float across = float(outX) * walkX + float(outZ) * walkZ;
    const float quarter = SquishWalk / 4.0f;
    const float shallowest = quarter * across;
    const float deepest = quarter * across * (1.0f + 3.0f * next.uy);
    const float depths[PushDirections] = { 0.5f * (shallowest + deepest), shallowest + StripInset, deepest - StripInset, shallowest - StripInset, deepest + StripInset };

    // Downhill along the edge: the top falls that way, so the pushed spot's top can be
    // within FloorReach above him while the top over him is further.
    const float alongX = -float(outZ);
    const float alongZ = float(outX);
    const float downhill = next.Rise(alongX, alongZ) <= 0.0f ? 1.0f : -1.0f;
    const float pushX = alongX * downhill;
    const float pushZ = alongZ * downhill;
    const float cornerAlong = next.CornerAlong(outX, outZ, pushX, pushZ);
    const float marioAlong = pushX * (x - next.homeX) + pushZ * (z - next.homeZ);

    // The pushes, the shortest first: the bully from just inside its reach of Mario, where
    // the knockback first happens, to just off his centre, in PushCount even steps.
    const float farthest = pushes.longest - pushes.shortest - ReachMargin;
    const float nearest = ReachMargin;
    if (farthest < nearest)
        return 0;
    int count = 0;
    for (int step = 0; step < PushCount; step++)
    {
        const float behind = farthest - (farthest - nearest) * float(step) / float(PushCount - 1);
        const float push = pushes.longest - behind;
        for (float spotDepth : depths)
        {
            // The push: along the edge and in over it by what puts the spot spotDepth inside
            // the edge there (the edge's own coordinate at the spot: the z-aligned edges are
            // skewed); the along part shortened for the inward one, and the edge read again
            // there.
            float along = push;
            float in = 0.0f;
            for (int pass = 0; pass < 2 && std::fabs(in) < push; pass++)
            {
                in = spotDepth - (next.EdgeOut(outX, outZ, x + pushX * along, z + pushZ * along) - marioOut);
                if (std::fabs(in) < push)
                    along = std::sqrt(push * push - in * in);
            }
            if (std::fabs(in) >= push)
                continue;
            const float spotX = x + pushX * along - float(outX) * in;
            const float spotZ = z + pushZ * along - float(outZ) * in;

            // On the top, short of its end; the top there over LeaveGroundHeight, for the step
            // off it to leave the ground, and within FloorReach above him, for it to be his
            // floor.
            if (marioAlong + along > cornerAlong + DepthSlack)
                continue;
            const float height = next.TopHeight(spotX, spotZ);
            if (height - LavaHeight <= LeaveGroundHeight - CatchSlack)
                continue;
            if (height > y + FloorReach + CatchSlack)
                continue;

            Placement& placement = placements[count++];
            placement.dirX = (pushX * along - float(outX) * in) / push;
            placement.dirZ = (pushZ * along - float(outZ) * in) / push;
            placement.push = push;
            placement.spotHeight = height - LavaHeight;
            placement.step = step;
        }
    }
    return count;
}

BitfsScEndingMetrics::PushRange BitfsScEndingMetrics::PushRange::Of(float bullyHitboxRadius, float bullyHurtboxRadius, const Object* marioObj)
{
    PushRange range;
    range.longest = bullyHitboxRadius + marioObj->hitboxRadius + PushPadding;
    range.shortest = range.longest - (bullyHurtboxRadius + marioObj->hurtboxRadius);
    return range;
}

BitfsScEndingMetrics::PushRange BitfsScEndingMetrics::PushRange::Of(const Object* objectPool, int bully, const Object* marioObj)
{
    if (bully < 0)
        return Of(73.0f, 63.0f, marioObj);
    return Of(objectPool[bully].hitboxRadius, objectPool[bully].hurtboxRadius, marioObj);
}

bool BitfsScEndingMetrics::FallSearch::Start(const AirStep::Mario& mario, const AirStep::Pyramid& pyramid, int outX, int outZ, const PushRange& pushes, int frames, int hoversLeft, int diveFrom,
    bool nutLandings, int16_t cameraYaw)
{
    _catches.clear();
    _aimed.clear();
    _strips.clear();
    _stickCount = 0;
    _cameraYaw = cameraYaw;
    _pyramids.clear();
    for (std::vector<State>& level : _levels)
        level.clear();
    _played = 0;
    _overflowed = false;
    _pushes = pushes;
    _outX = outX;
    _outZ = outZ;
    _frames = std::clamp(frames, 0, MaxFrames);
    _action = mario.action;
    _diveFrames = 0;
    // Only a fall's landing is one the next frame can cancel to a fall with its speed kept
    // (act_freefall_land): a dive lands in its slide, which has no such cancel.
    _nutLandings = nutLandings && mario.action == ACT_FREEFALL;
    _yaw = mario.yaw;
    _rootX = mario.x;
    _rootY = mario.y;
    _rootZ = mario.z;
    _homeX = pyramid.homeX;
    _homeZ = pyramid.homeZ;

    // Along the squish edge, and what Mario's facing and the direction across it have of the
    // edge's two directions: he does not turn in the air, so these hold for the whole fall.
    _alongX = -float(outZ);
    _alongZ = float(outX);
    const uint16_t facing = uint16_t(mario.yaw) >> 4;
    const uint16_t side = uint16_t(int16_t(mario.yaw + 0x4000)) >> 4;
    _facingOut = float(outX) * gSineTable[facing] + float(outZ) * gCosineTable[facing];
    _facingAlong = _alongX * gSineTable[facing] + _alongZ * gCosineTable[facing];
    _sideOut = float(outX) * gSineTable[side] + float(outZ) * gCosineTable[side];
    _sideAlong = _alongX * gSineTable[side] + _alongZ * gCosineTable[side];
    _homeAlong = _alongX * _homeX + _alongZ * _homeZ;

    if (_frames <= 0)
        return false;
    const State root{ mario.x, mario.y, mario.z, mario.vy, mario.forwardVel, -1, uint16_t(IndexOf(pyramid)), uint16_t(0),
        uint8_t(std::clamp(hoversLeft, 0, MaxHovers)), uint8_t(0), mario.onPlatform, false, false };
    _levels[0].push_back(root);

    // The frames a dive is played on: for a fall, each frame from diveFrom on where a catch
    // can still come of a dive that begins on it. Most falls have none: a Mario who faces
    // off the edge is carried out of the sweep's reach by a dive. Their search is then the
    // one of a fall alone, and costs what it did without the dive.
    if (mario.action == ACT_FREEFALL && diveFrom > 0)
    {
        for (int frame = diveFrom; frame <= _frames; frame++)
        {
            if (DiveCanCatch(root, _frames, frame))
                _diveFrames |= uint32_t(1) << frame;
        }
    }
    if (!root.onPlatform && _diveFrames == 0 && !CanCatch(root, _frames))
        return false;
    // The search holds references to the pyramids it makes, so none may move once it has
    // begun: the room for all of them is taken here. Most calls end above, at the bounds,
    // which need the first pyramid alone, so they do not pay for that room.
    _pyramids.reserve(MaxPyramids);
    return true;
}

int BitfsScEndingMetrics::FallSearch::IndexOf(const AirStep::Pyramid& pyramid)
{
    for (size_t i = 0; i < _pyramids.size(); i++)
    {
        const AirStep::Pyramid& known = _pyramids[i].pyramid;
        if (known.nx == pyramid.nx && known.ny == pyramid.ny && known.nz == pyramid.nz && known.marioOnPlatform == pyramid.marioOnPlatform)
            return int(i);
    }
    if (_pyramids.size() >= MaxPyramids)
        return -1;
    _pyramids.emplace_back();
    Tilted& tilted = _pyramids.back();
    tilted.pyramid = pyramid;
    tilted.face = pyramid.ToFace();
    return int(_pyramids.size() - 1);
}

int BitfsScEndingMetrics::FallSearch::NextOf(int pyramid)
{
    if (_pyramids[size_t(pyramid)].next < 0)
    {
        AirStep::Pyramid moved = _pyramids[size_t(pyramid)].pyramid;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        moved.Tilt(x, y, z, false);
        const int next = IndexOf(moved);
        _pyramids[size_t(pyramid)].next = next;
    }
    return _pyramids[size_t(pyramid)].next;
}

float BitfsScEndingMetrics::FallSearch::Spread(float forward, float sideways, int frames)
{
    // The stick's two effects in a frame lie on a circle: all of it across his facing moves
    // him SidewaysStrain, all of it along his facing changes his speed by ForwardStrain,
    // and that change moves him on every frame after. So the most the stick can change a
    // line in a number of frames is, frame by frame, the root of the two parts squared,
    // the speed's part counted once for every frame it lasts. That sum is under the sum of
    // the parts and under their root mean square times the frames: the lesser is taken.
    if (frames <= 0)
        return 0.0f;
    const float n = float(frames);
    const float a = ForwardStrain * std::fabs(forward);
    const float b = SidewaysStrain * std::fabs(sideways);
    const float parts = a * n * (n + 1.0f) / 2.0f + b * n;
    const float squares = std::sqrt(n * (a * a * n * (n + 1.0f) * (2.0f * n + 1.0f) / 6.0f + n * b * b));
    return std::min(parts, squares);
}

const BitfsScEndingMetrics::FallSearch::Chain& BitfsScEndingMetrics::FallSearch::ChainOf(int pyramid, int hovers)
{
    Chain& chain = _pyramids[size_t(pyramid)].chains[size_t(hovers)];
    if (chain.made)
        return chain;
    chain.made = true;
    chain.lastSteep = 0;

    // The tilts: off the platform on the first, since the state is; then the hover tilts,
    // toward the Mario the falls began from, who is carried from the second of them on;
    // then off the platform again.
    AirStep::Pyramid moved = _pyramids[size_t(pyramid)].pyramid;
    Face face = _pyramids[size_t(pyramid)].face;
    float x = _rootX;
    float y = _rootY;
    float z = _rootZ;
    for (int tilts = 0; tilts < Faces; tilts++)
    {
        if (tilts > 0)
        {
            if (hovers > 0 && tilts == 1)
            {
                float unusedX = 0.0f, unusedY = 0.0f, unusedZ = 0.0f;
                moved.Tilt(unusedX, unusedY, unusedZ, false);
                face = moved.ToFace();
            }
            else if (hovers > 0 && tilts <= hovers + 1)
            {
                moved.Tilt(x, y, z, true);
                face = moved.ToFace();
            }
            else
                face = NextFace(face);
        }

        // The squish edge at two places along it: where it lies across, and how high.
        Ahead& ahead = chain.ahead[size_t(tilts)];
        float out[2];
        float height[2];
        for (int end = 0; end < 2; end++)
        {
            const float along = 100.0f * float(end);
            const float px = face.homeX + _alongX * along;
            const float pz = face.homeZ + _alongZ * along;
            out[end] = face.EdgeOut(_outX, _outZ, px, pz);
            height[end] = face.TopHeight(px + float(_outX) * out[end], pz + float(_outZ) * out[end]);
        }
        ahead.edge0 = out[0];
        ahead.edgeSlope = (out[1] - out[0]) / 100.0f;
        ahead.rim0 = height[0];
        ahead.rimSlope = (height[1] - height[0]) / 100.0f;
        ahead.downhill = face.Rise(_alongX, _alongZ) <= 0.0f ? 1.0f : -1.0f;
        ahead.lowEndAlong = face.CornerAlong(_outX, _outZ, _alongX * ahead.downhill, _alongZ * ahead.downhill);
        ahead.lowEnd = ahead.rim0 + ahead.rimSlope * ahead.downhill * ahead.lowEndAlong;
        ahead.fall = -ahead.rimSlope * ahead.downhill;

        // The top's and the side's slopes across the edge, from a unit inward of it.
        const float edgeX = face.homeX + float(_outX) * out[0];
        const float edgeZ = face.homeZ + float(_outZ) * out[0];
        ahead.across = std::fabs(face.TopHeight(edgeX, edgeZ) - face.TopHeight(edgeX - float(_outX), edgeZ - float(_outZ)));
        ahead.sideSlope = std::max(0.0f, face.SideHeight(_outX, _outZ, edgeX, edgeZ) - face.SideHeight(_outX, _outZ, edgeX - float(_outX), edgeZ - float(_outZ)));
        // Steep, as the catch judges it. A hover tilts the pyramid toward where Mario is
        // then, which is not known here, so with hover frames it is the steepest the side
        // can be after them (SideSteepAfter): a side a hair short of steep must not be
        // ruled out by where the falls began.
        ahead.steep = hovers == 0 ? face.SideNormalY(_outX, _outZ) > SteepCeiling - SteepSlack
            : SideSteepAfter(_pyramids[size_t(pyramid)].face, _outX, _outZ, tilts, std::min(hovers, std::max(0, tilts - 1)));
        if (ahead.steep)
            chain.lastSteep = tilts;

        auto moves = [&](Line& line, int frames)
        {
            line.forward = line.out * _facingOut + line.along * _facingAlong;
            line.sideways = line.out * _sideOut + line.along * _sideAlong;
            line.reach = Spread(line.forward, line.sideways, frames);
        };
        ahead.edge.c = -ahead.edge0;
        ahead.edge.out = 1.0f;
        ahead.edge.along = -ahead.edgeSlope;
        moves(ahead.edge, tilts - 1);
        if (hovers == 0)
        {
            ahead.hoverEdge = ahead.edge;
            moves(ahead.hoverEdge, tilts);
            ahead.hoverTop.c = face.TopHeight(face.homeX, face.homeZ);
            ahead.hoverTop.out = face.TopHeight(face.homeX + float(_outX), face.homeZ + float(_outZ)) - ahead.hoverTop.c;
            ahead.hoverTop.along = face.TopHeight(face.homeX + _alongX, face.homeZ + _alongZ) - ahead.hoverTop.c;
            moves(ahead.hoverTop, tilts);
        }
    }
    chain.carryOut = float(_outX) * (x - _rootX) + float(_outZ) * (z - _rootZ);
    chain.carryAlong = _alongX * (x - _rootX) + _alongZ * (z - _rootZ);
    chain.carryUp = y - _rootY;
    return chain;
}

bool BitfsScEndingMetrics::FallSearch::DiveCanCatch(const State& state, int framesLeft, int diveAt)
{
    // The least speed the dive can have by the last frame: a full stick back on every frame,
    // before the dive and after it, with the air's drag and its rule over 32
    // (update_air_without_turn), and the dive's 15 on its own frame
    // (set_mario_action_airborne). A dive that is still an attack then has no catch that
    // counts.
    float least = state.speed;
    for (int n = 1; n <= framesLeft; n++)
    {
        if (n == diveAt)
            least = std::min(least + AirDiveSpeed, AirDiveMaxSpeed);
        least = least - std::clamp(least, -AirDrag, AirDrag) - ForwardStrain;
        if (least > 32.0f)
            least -= 1.0f;
    }
    if (!(least < DiveAttackSpeed))
        return false;
    // A hover's next tilt is toward him, which the bounds do not take a state's first tilt
    // for: such a state is played, as it is without a dive.
    if (state.onPlatform)
        return true;
    if (diveAt > 1)
        return CanCatch(state, framesLeft, uint32_t(1) << diveAt, false);
    // A dive on the next frame: the same state at the dive's speed, which the air's rules
    // then change as they change a fall's.
    State dive = state;
    dive.speed = std::min(state.speed + AirDiveSpeed, AirDiveMaxSpeed);
    dive.diveFrame = 1;
    return CanCatch(dive, framesLeft);
}

bool BitfsScEndingMetrics::FallSearch::CanCatch(const State& state, int framesLeft, uint32_t diveFrames, bool mayNot)
{
    const int frames = std::min(framesLeft, MaxFrames);
    if (frames < 1)
        return false;
    // The dive frames within the frames left.
    diveFrames &= (uint32_t(2) << frames) - 2;
    if (diveFrames == 0 && !mayNot)
        return false;

    // What the frames ahead have whatever the stick. His height. What his speed now moves
    // him, and what the drag takes of that: the drag is toward no speed, so it is known
    // only as far as the speed's sign is, between the fastest and the slowest he can be;
    // the air's two other rules on his speed, 1 off it over 32 and 2 onto it under -16,
    // count with the drag where his speed can come to them. And how far he can have moved
    // along his facing either way if a side face has stopped him on the way, since his
    // speed begins again from nothing there.
    std::array<float, MaxFrames + 1> height = {}, drift = {}, dragLow = {}, dragHigh = {}, back = {}, on = {};
    {
        float fast = state.speed;
        float slow = state.speed;
        float sumLow = 0.0f, sumHigh = 0.0f, weighedLow = 0.0f, weighedHigh = 0.0f;
        float movedBack = 0.0f, movedOn = 0.0f;
        float y = state.y;
        float vy = state.vy;
        for (int n = 1; n <= frames; n++)
        {
            float dragFast = std::clamp(fast, -AirDrag, AirDrag);
            float dragSlow = std::clamp(slow, -AirDrag, AirDrag);
            const bool over = fast - dragFast + ForwardStrain > 32.0f;
            const bool under = slow - dragSlow - ForwardStrain < -16.0f;
            dragFast += over ? 1.0f : 0.0f;
            dragSlow -= under ? 2.0f : 0.0f;
            sumLow += dragSlow;
            sumHigh += dragFast;
            weighedLow += sumLow;
            weighedHigh += sumHigh;
            fast = fast - std::clamp(fast, -AirDrag, AirDrag) + ForwardStrain + (under ? 2.0f : 0.0f);
            slow = slow - std::clamp(slow, -AirDrag, AirDrag) - ForwardStrain - (over ? 1.0f : 0.0f);
            movedBack += std::min(std::min(slow, -ForwardStrain * float(n - 1)), 0.0f);
            movedOn += std::max(std::max(fast, ForwardStrain * float(n - 1)), 0.0f);
            y += vy;
            vy = std::max(vy - 4.0f, -75.0f);
            height[size_t(n)] = y;
            drift[size_t(n)] = float(n) * state.speed;
            dragLow[size_t(n)] = weighedLow;
            dragHigh[size_t(n)] = weighedHigh;
            back[size_t(n)] = movedBack;
            on[size_t(n)] = movedOn;
        }
    }

    // What a dive ahead adds to that along his facing. On the same sticks a dive is the fall
    // with more speed: 15 more on the dive's own frame, and on each frame after it as much
    // as the frame before but for three things. The drag is toward no speed, so while the
    // fall can be under the drag's 0.35 it pulls the two speeds together by up to twice
    // that a frame. The air takes 1 a frame off a speed over 32, which the dive can be
    // where the fall is not. And it adds 2 a frame to a speed under -16, which the fall can
    // be where the dive is not. Where the last two can happen the dive can come to be the
    // slower of the two, by 2 at the most. So after a number of its frames a dive has moved
    // him 15 for each at the most, and at the least what is left of the 15 a frame after
    // those three (`moved`).
    //
    // Each way the fall can go on is asked about by itself: with no dive, and with the dive
    // on each of the frames given. A dive moves him about 15 a frame along his facing, both
    // along the edge and across it. Asked together, as one fall that may be anywhere
    // between no dive and the soonest one, the bounds lost that: nearly every fall that
    // could be caught at all then looked as if a dive could be caught too. A dive's catch
    // comes on the dive's frame or after it, and only at a speed the bully knocks back
    // (Attacks): the least speed he can have by a frame is the stick full back on every
    // frame.
    std::array<float, MaxFrames + 1> moved = {};
    if (diveFrames != 0)
    {
        const float strained = ForwardStrain * float(frames);
        const bool dragged = state.speed - strained - AirDrag * float(frames) < AirDrag;
        const bool over = state.speed + AirDiveSpeed + strained > 32.0f;
        const bool under = state.speed - strained < -16.0f;
        const bool capped = state.speed + strained + AirDiveSpeed > AirDiveMaxSpeed;
        const float loss = (dragged ? 2.0f * AirDrag : 0.0f) + (over ? 1.0f : 0.0f) + (under ? 2.0f : 0.0f);
        const float slowest = over || under ? -2.0f : 0.0f;
        for (int n = 1; n <= frames; n++)
            moved[size_t(n)] = moved[size_t(n) - 1] + (capped ? slowest : std::max(slowest, AirDiveSpeed - loss * float(n)));
    }
    // The least and the most the dive asked about has moved him after a number of frames,
    // nothing before its own frame, and the least speed he can have then.
    std::array<float, MaxFrames + 1> diveLess = {}, diveMore = {}, slowAt = {};
    auto diveOn = [&](int dive) // 0: no dive ahead
    {
        float slow = state.speed;
        for (int n = 1; n <= frames; n++)
        {
            const int its = dive > 0 ? std::max(0, n - dive + 1) : 0;
            diveLess[size_t(n)] = moved[size_t(its)];
            diveMore[size_t(n)] = AirDiveSpeed * float(its);
            if (n == dive)
                slow = std::min(slow + AirDiveSpeed, AirDiveMaxSpeed);
            slow = slow - std::clamp(slow, -AirDrag, AirDrag) - ForwardStrain;
            if (slow > 32.0f)
                slow -= 1.0f;
            slowAt[size_t(n)] = slow;
        }
    };

    // The least and the most a line can be after a number of frames of free air.
    const float out0 = float(_outX) * (state.x - _homeX) + float(_outZ) * (state.z - _homeZ);
    const float along0 = _alongX * (state.x - _homeX) + _alongZ * (state.z - _homeZ);
    auto least = [&](const Line& line, int n)
    {
        return line.At(out0, along0) + line.forward * drift[size_t(n)] + std::min(-line.forward * dragLow[size_t(n)], -line.forward * dragHigh[size_t(n)])
            + std::min(line.forward * diveLess[size_t(n)], line.forward * diveMore[size_t(n)]) - line.reach;
    };
    auto most = [&](const Line& line, int n)
    {
        return line.At(out0, along0) + line.forward * drift[size_t(n)] + std::max(-line.forward * dragLow[size_t(n)], -line.forward * dragHigh[size_t(n)])
            + std::max(line.forward * diveLess[size_t(n)], line.forward * diveMore[size_t(n)]) + line.reach;
    };
    // Where along the edge he can be after a number of frames, stopped on the way or not.
    auto alongAfter = [&](int n, float& low, float& high)
    {
        const float strained = SidewaysStrain * float(n) * std::fabs(_sideAlong);
        const float backward = _facingAlong * (back[size_t(n)] + diveLess[size_t(n)]);
        const float onward = _facingAlong * (on[size_t(n)] + diveMore[size_t(n)]);
        low = along0 + std::min(backward, onward) - strained;
        high = along0 + std::max(backward, onward) + strained;
    };

    // The hover frames are looked for once, with the widest of what is asked about: every
    // dive frame given and, with mayNot, no dive.
    if (diveFrames != 0)
    {
        for (int n = 1; n <= frames; n++)
        {
            float less = mayNot ? 0.0f : INFINITY;
            float more = 0.0f;
            for (int dive = 1; dive <= frames; dive++)
            {
                if (((diveFrames >> dive) & 1) == 0)
                    continue;
                const int its = std::max(0, n - dive + 1);
                less = std::min(less, moved[size_t(its)]);
                more = std::max(more, AirDiveSpeed * float(its));
            }
            diveLess[size_t(n)] = less;
            diveMore[size_t(n)] = more;
        }
    }

    // The hover frames still to come: none unless a first one can come, which is a frame
    // on which he can be over the top within the band of 4 above it (update_mario_platform).
    int hoversAhead = 0;
    int firstHover = 0;
    if (state.hoversLeft > 0)
    {
        const Chain& plain = ChainOf(state.pyramid, 0);
        for (int n = 1; n <= frames && firstHover == 0; n++)
        {
            const Ahead& ahead = plain.ahead[size_t(n)];
            if (least(ahead.hoverEdge, n) <= DepthSlack + BoundSlack && least(ahead.hoverTop, n) <= height[size_t(n)] + BoundSlack
                && most(ahead.hoverTop, n) >= height[size_t(n)] - 4.0f - BoundSlack)
                firstHover = n;
        }
        if (firstHover > 0)
            hoversAhead = std::min(int(state.hoversLeft), MaxHovers);
    }

    const float shortest = _pushes.shortest + ReachMargin;
    const float longest = _pushes.longest - ReachMargin;
    // Whether a catch can come by the way asked about: from the frame `firstCatch` on, and
    // with `dives` only at a speed the bully knocks back, with no stop under the edge.
    auto catches = [&](int firstCatch, bool dives)
    {
        for (int hovers = 0; hovers <= hoversAhead; hovers++)
        {
            const Chain& chain = ChainOf(state.pyramid, hovers);
            // What the bounds allow: on a height, and on a place.
            const float room = BoundSlack + HoverSlack * float(hovers);
            const float shift = BoundSlack + float(hovers);
            const float carriedLow = std::min(0.0f, chain.carryUp);
            const float carriedHigh = std::max(0.0f, chain.carryUp);

            // The frames on which he can be at the edge: inside it as it stands a frame on.
            // By free air, which is a Mario the sweep comes over then or one who comes up to
            // it. Or after a frame on which a side face could stop him there: he can stay.
            // A side face stops only a Mario under the top, more than the floor's reach
            // below it, so that frame is late in the fall; before it he lands on the top.
            std::array<bool, MaxFrames + 1> atEdge = {};
            int firstStop = 0;
            for (int n = 1; n <= frames; n++)
            {
                const Ahead& ahead = chain.ahead[size_t(n) + 1];
                const float carried = ahead.edge.out * chain.carryOut + ahead.edge.along * chain.carryAlong;
                atEdge[size_t(n)] = least(ahead.edge, n) + std::min(0.0f, carried) <= DepthSlack + shift;
                if (firstStop == 0 && atEdge[size_t(n)])
                {
                    float low, high;
                    alongAfter(n, low, high);
                    low += std::min(0.0f, chain.carryAlong) - shift;
                    high += std::max(0.0f, chain.carryAlong) + shift;
                    const float rim = std::max(ahead.rim0 + ahead.rimSlope * low, ahead.rim0 + ahead.rimSlope * high);
                    if (rim + ahead.across * DepthSlack > height[size_t(n)] + carriedLow + FloorReach - CatchSlack - room)
                        firstStop = n;
                }
            }

            // A catch after a number of frames more is on the pyramid a frame further on. It
            // is asked for each frame he may have last moved on: from then to the catch he is
            // stopped under the edge, so he has moved along it only until then, and he is as
            // deep under it as it has swept since. What a catch needs is then all a matter of
            // where along the edge he is, and each need leaves a stretch of the edge: the
            // catch can come where they leave one together.
            for (int n = std::max(firstCatch, hovers > 0 ? firstHover + hovers : 1); n <= frames && n < chain.lastSteep; n++)
            {
                const Ahead& next = chain.ahead[size_t(n) + 1];
                if (!next.steep)
                    continue;
                // A dive at a speed that attacks the bully is no catch.
                if (dives && !(slowAt[size_t(n)] < DiveAttackSpeed))
                    continue;
                const float low = height[size_t(n)] + carriedLow;
                const float high = height[size_t(n)] + carriedHigh;
                // A pushed spot is over LeaveGroundHeight above the lava and within FloorReach
                // above him, so he is not too low; and he only falls.
                if (high - LavaHeight <= LeaveGroundHeight - FloorReach - 2.0f * CatchSlack - room)
                    break;
                // No spot is lower than the edge's low end.
                const float spot = next.across * SpotDepth;
                if (next.fall > 0.0f && next.lowEnd - next.fall * DepthSlack - spot > high + FloorReach + CatchSlack + room)
                    continue;

                // A dive that a side face stops is a bonk, not a stop: a diving Mario has
                // moved on every frame up to the catch.
                for (int last = dives ? n : 1; last <= n; last++)
                {
                    if (!atEdge[size_t(last)] && !(firstStop > 0 && last > firstStop))
                        continue;
                    float from, to;
                    alongAfter(last, from, to);
                    from += std::min(0.0f, chain.carryAlong) - shift;
                    to += std::max(0.0f, chain.carryAlong) + shift;
                    // A need that a line's height at his place is at the most a height, or at
                    // the least: what it leaves of the stretch.
                    auto atMost = [&](float c, float slope, float limit)
                    {
                        if (slope > 0.0f)
                            to = std::min(to, (limit - c) / slope);
                        else if (slope < 0.0f)
                            from = std::max(from, (limit - c) / slope);
                        else if (c > limit)
                            to = from - 1.0f;
                    };
                    auto atLeast = [&](float c, float slope, float limit) { atMost(-c, -slope, -limit); };

                    const Ahead& then = chain.ahead[size_t(last)];
                    // The top over him by more than the floor's reach: its edge that high.
                    atLeast(next.rim0 + next.across * DepthSlack, next.rimSlope, low + FloorReach - CatchSlack - room);
                    // The side within the squish's space at the deepest he can be under the
                    // edge: what it has swept since he last moved, outside it then.
                    const float deepest0 = next.edge0 - then.edge0 + DepthSlack + shift;
                    const float deepest1 = next.edgeSlope - then.edgeSlope;
                    atMost(next.rim0 - next.sideSlope * deepest0, next.rimSlope - next.sideSlope * deepest1, LavaHeight + SquishSpace + CatchSlack + room);
                    if (last < n)
                    {
                        // Stopped under the edge since: the top was over him by more than
                        // the floor's reach on the frame after his last move already, and
                        // on the frame before the catch the side had not squished him, at
                        // the least he can be under the edge by then.
                        const Ahead& after = chain.ahead[size_t(last) + 1];
                        const Ahead& before = chain.ahead[size_t(n)];
                        atLeast(after.rim0 + after.across * DepthSlack, after.rimSlope, height[size_t(last)] + carriedLow + FloorReach - CatchSlack - room);
                        const float shallow0 = before.edge0 - after.edge0 - DepthSlack - shift;
                        const float shallow1 = before.edgeSlope - after.edgeSlope;
                        atLeast(before.rim0 - before.sideSlope * shallow0, before.rimSlope - before.sideSlope * shallow1, LavaHeight + SquishSpace - CatchSlack - room);
                    }
                    if (to < from)
                        continue;

                    // A push carries him along the edge by its length less what of it goes
                    // inward: the nearest pushed spot is that far down the edge from him at
                    // the least. He has to be that far short of the edge's low end; that
                    // spot, which lies lower, over LeaveGroundHeight; and the farthest
                    // within the floor's reach above him.
                    const float depth = std::max(deepest0 + deepest1 * from, deepest0 + deepest1 * to);
                    const float inward = SpotDepth + depth + std::fabs(next.edgeSlope) * longest;
                    const float nearest = inward < shortest ? std::sqrt(shortest * shortest - inward * inward) : 0.0f;
                    atMost(0.0f, next.downhill, next.lowEndAlong + DepthSlack + shift - nearest);
                    const float fallNear = std::min(next.fall * nearest, next.fall * longest);
                    const float fallFar = std::max(next.fall * nearest, next.fall * longest);
                    atLeast(next.rim0, next.rimSlope, LavaHeight + LeaveGroundHeight - CatchSlack - spot + fallNear - room);
                    atMost(next.rim0, next.rimSlope, high + FloorReach + CatchSlack + spot + fallFar + room);
                    if (to >= from)
                        return true;
                }
            }
        }
        return false;
    };

    if (mayNot)
    {
        diveOn(0);
        if (catches(1, state.diveFrame != 0))
            return true;
    }
    for (int dive = 1; dive <= frames; dive++)
    {
        if (((diveFrames >> dive) & 1) == 0)
            continue;
        diveOn(dive);
        if (catches(dive, true))
            return true;
    }
    return false;
}

bool BitfsScEndingMetrics::FallSearch::MayPlace(const Ahead& next, float x, float y, float z) const
{
    if (!next.steep)
        return false;
    const float out = float(_outX) * (x - _homeX) + float(_outZ) * (z - _homeZ);
    const float along = _alongX * (x - _homeX) + _alongZ * (z - _homeZ);
    const float shortest = _pushes.shortest + ReachMargin;
    const float longest = _pushes.longest - ReachMargin;
    const float depth = std::max(0.0f, next.edge0 + next.edgeSlope * along - out) + DepthSlack;
    const float inward = SpotDepth + depth + std::fabs(next.edgeSlope) * longest;
    const float nearest = inward < shortest ? std::sqrt(shortest * shortest - inward * inward) : 0.0f;
    if (next.downhill * along + nearest > next.lowEndAlong + DepthSlack + BoundSlack)
        return false;
    const float rim = next.rim0 + next.rimSlope * along;
    const float spot = next.across * SpotDepth;
    const float fallNear = std::min(next.fall * nearest, next.fall * longest);
    const float fallFar = std::max(next.fall * nearest, next.fall * longest);
    if (rim <= LavaHeight + LeaveGroundHeight - CatchSlack - spot + fallNear - BoundSlack)
        return false;
    if (rim > y + FloorReach + CatchSlack + spot + fallFar + BoundSlack)
        return false;
    if (next.fall > 0.0f && next.lowEnd - next.fall * DepthSlack - spot > y + FloorReach + CatchSlack + BoundSlack)
        return false;
    return true;
}

void BitfsScEndingMetrics::FallSearch::Search(const Stick* sticks, int stickCount)
{
    stickCount = std::min(stickCount, MaxSticks);
    _stickCount = stickCount;
    std::array<Aim, MaxAims> aims;
    // A cell's key, never 0: the table's empty slot.
    auto cell = [](int64_t along, int64_t across, int64_t speed, int64_t height, int64_t rest)
    {
        uint64_t key = 0x9E3779B97F4A7C15ull;
        for (int64_t part : { along, across, speed, height, rest })
        {
            key ^= uint64_t(part) + 0x9E3779B97F4A7C15ull + (key << 6) + (key >> 2);
            key *= 0xBF58476D1CE4E5B9ull;
            key ^= key >> 31;
        }
        return key == 0 ? uint64_t(1) : key;
    };

    for (int frame = 1; frame <= _frames; frame++)
    {
        const std::vector<State>& from = _levels[size_t(frame) - 1];
        std::vector<State>& to = _levels[size_t(frame)];
        if (from.empty())
            break;

        // Whether B is played on this frame, and the dive frames after it, counted from the
        // frame after this one.
        const bool mayDive = ((_diveFrames >> frame) & 1) != 0;
        const uint32_t later = (_diveFrames >> frame) & ~uint32_t(1);

        // The table of cells taken on this frame: twice the states that can come of it at the
        // least. On a dive frame a state can play every stick twice, with B and without. A
        // state the pyramid is the platform of can play its aimed sticks as well.
        size_t plays = from.size() * size_t(stickCount) * (mayDive ? 2 : 1);
        if (_nutLandings)
        {
            for (const State& state : from)
                plays += state.onPlatform ? size_t(MaxAims) : 0;
        }
        size_t slots = 256;
        while (slots < 2 * std::min(MaxStates, plays))
            slots *= 2;
        _seen.assign(slots, 0);
        const size_t mask = slots - 1;
        const size_t room = slots / 2 + slots / 4;
        size_t taken = 0;

        for (size_t i = 0; i < from.size(); i++)
        {
            const State state = from[i];

            // The pyramid a frame on. It tilts the same whatever the stick: toward flat, or
            // toward a Mario who is its platform, whom it then carries.
            float x = state.x;
            float y = state.y;
            float z = state.z;
            int tilted = -1;
            if (state.onPlatform)
            {
                AirStep::Pyramid moved = _pyramids[state.pyramid].pyramid;
                moved.Tilt(x, y, z, true);
                tilted = IndexOf(moved);
            }
            else
                tilted = NextOf(state.pyramid);
            if (tilted < 0)
                continue;
            _played++;
            const AirStep::Pyramid& here = _pyramids[size_t(tilted)].pyramid;
            int after = -2; // the pyramid a frame further on, which squishes him or not: found for the first state that asks

            // The action he plays this frame in: the fall's own, or the dive's once he has
            // dived. And whether B is played on this frame as well, the dive in the air: from
            // a fall that has not dived, on a frame the search dives on, and only where a
            // catch can come of this state's dive (DiveCanCatch). Every stick is then played
            // twice, without B and with it.
            const uint32_t action = state.diveFrame != 0 ? uint32_t(ACT_DIVE) : _action;
            const bool diveNow = mayDive && state.diveFrame == 0 && DiveCanCatch(state, _frames - (frame - 1));
            const int given = stickCount * (diveNow ? 2 : 1);

            // The sticks aimed at a NUT spot, played after those given: for a fall that the
            // pyramid is the platform of, so that the next tilt carries him, and not on the
            // last frame, which no catch can follow.
            int aimCount = 0;
            if (_nutLandings && state.onPlatform && state.diveFrame == 0 && frame < _frames)
            {
                AirStep::Mario begins;
                begins.x = x;
                begins.y = y;
                begins.z = z;
                begins.vy = state.vy;
                begins.forwardVel = state.speed;
                begins.yaw = _yaw;
                begins.action = action;
                aimCount = AimAtNutSpots(begins, tilted, aims);
            }

            for (int play = 0; play < given + aimCount; play++)
            {
                const bool aimed = play >= given;
                const int s = aimed ? 0 : play % stickCount;
                const bool bPressed = !aimed && play >= stickCount;
                AirStep::Mario mario;
                if (aimed)
                    mario = aims[size_t(play - given)].landed;
                else
                {
                    mario.x = x;
                    mario.y = y;
                    mario.z = z;
                    mario.vy = state.vy;
                    mario.forwardVel = state.speed;
                    mario.yaw = _yaw;
                    mario.action = action;
                    if (!AirStep::FrameOnTilted(mario, here, sticks[s].yaw, sticks[s].mag, bPressed))
                        continue;
                }
                // The action the frame ends in: the one it was played in, or the dive that B
                // began. Anything else is a landing or a bonk, the end of this fall. The one
                // landing that is not the end is a fall's landing on a NUT spot, where the
                // search keeps those: the next frame's tilt carries him off the top and the
                // fall goes on from there with the speeds it has. The pyramid carries him
                // only where he was its platform at this frame's tilt as well, so only a
                // landing from a frame on the platform is asked about.
                const uint32_t ending = bPressed ? uint32_t(ACT_DIVE) : action;
                const bool landed = aimed || (_nutLandings && state.onPlatform && mario.landed && mario.action == ACT_FREEFALL_LAND && mario.onPlatform
                    && here.NutSpot(mario.x, mario.y, mario.z));
                if (!landed && (mario.landed || mario.action != ending))
                    continue;
                const bool diving = ending == ACT_DIVE;
                const uint8_t diveFrame = bPressed ? uint8_t(frame) : state.diveFrame;
                uint8_t hoversLeft = state.hoversLeft;
                bool squished = false;
                if (landed)
                {
                    // Not a hover: it takes none of the hover frames, and they are counted
                    // anew from here.
                    hoversLeft = uint8_t(MaxHovers);
                }
                else if (mario.onPlatform)
                {
                    if (hoversLeft == 0)
                        continue;
                    hoversLeft--;
                }
                else
                {
                    if (after == -2)
                        after = NextOf(tilted);
                    if (after < 0)
                        continue;
                    squished = _pyramids[size_t(after)].pyramid.Squishes(mario.x, mario.y, mario.z);
                }
                // The ceiling stop: a side face stopped him on this frame, which for a fall
                // the model goes on with is a speed set to 0, or one did before and he has
                // not moved by a speed of his own since.
                const bool stopped = mario.hitWall || (state.stopped && mario.forwardVel == 0.0f);

                // A dive and a fall in one cell are two states: what they do next differs.
                // So are a landing and a hover.
                const uint64_t key = cell(int64_t(std::floor((_alongX * mario.x + _alongZ * mario.z) / CellAlong)),
                    int64_t(std::floor((float(_outX) * mario.x + float(_outZ) * mario.z) / CellAcross)),
                    int64_t(std::floor(mario.forwardVel / CellSpeed)), int64_t(std::floor(mario.y / CellHeight)),
                    int64_t(tilted) * 128 + (diving ? 64 : 0) + (stopped ? 32 : 0) + int64_t(hoversLeft) * 4 + (mario.onPlatform ? 2 : 0) + (squished ? 1 : 0)
                        + (landed ? int64_t(1) << 40 : 0));
                size_t slot = size_t(key) & mask;
                while (_seen[slot] != 0 && _seen[slot] != key)
                    slot = (slot + 1) & mask;
                if (_seen[slot] == key)
                    continue;
                if (taken >= room)
                {
                    _overflowed = true;
                    continue;
                }
                _seen[slot] = key;
                taken++;

                if (squished)
                {
                    // The fall's end: a catch where some push can cancel the squish. A dive
                    // fast enough to attack the bully is no catch: no push gives him the
                    // knockback's speed (Attacks).
                    if (Attacks(ending, mario.forwardVel))
                        continue;
                    if (MayPlace(ChainOf(after, 0).ahead[0], mario.x, mario.y, mario.z))
                    {
                        std::array<Placement, MaxPlacements> placements;
                        if (CatchPlacements(_pyramids[size_t(after)].face, _outX, _outZ, mario.x, mario.y, mario.z, _pushes, placements) > 0)
                            _catches.push_back(Catch{ frame, int(i), uint16_t(s), mario.x, mario.y, mario.z, mario.forwardVel, stopped, int(diveFrame) });
                    }
                    continue;
                }
                if (to.size() >= MaxStates || (aimed && _aimed.size() >= MaxAimed))
                {
                    _overflowed = true;
                    continue;
                }
                // Kept where a catch can still come of it: as it falls or dives now, or, for a
                // fall, by a dive on one of the dive frames still ahead. An aimed stick is
                // kept with its state, and its index follows those of the sticks given.
                const uint16_t stick = aimed ? uint16_t(size_t(stickCount) + _aimed.size()) : uint16_t(s);
                const State child{ mario.x, mario.y, mario.z, mario.vy, mario.forwardVel, int32_t(i), uint16_t(tilted), stick, hoversLeft, diveFrame, mario.onPlatform, stopped, landed };
                if (!child.onPlatform && !CanCatch(child, _frames - frame, diving ? 0 : later))
                    continue;
                if (aimed)
                    _aimed.push_back(aims[size_t(play - given)].stick);
                to.push_back(child);
            }
        }
    }
}

const BitfsScEndingMetrics::FallSearch::Strips& BitfsScEndingMetrics::FallSearch::StripsAt(int pyramid, int unit)
{
    Tilted& at = _pyramids[size_t(pyramid)];
    if (at.strips < 0)
    {
        at.strips = int(_strips.size());
        at.firstUnit = unit - AimUnits / 2;
        _strips.resize(_strips.size() + size_t(AimUnits));
    }
    const int index = unit - at.firstUnit;
    if (index < 0 || index >= AimUnits)
    {
        _far = FindStrips(pyramid, unit);
        return _far;
    }
    Strips& strips = _strips[size_t(at.strips) + size_t(index)];
    if (!strips.asked)
        strips = FindStrips(pyramid, unit);
    return strips;
}

BitfsScEndingMetrics::FallSearch::Strips BitfsScEndingMetrics::FallSearch::FindStrips(int pyramid, int unit) const
{
    Strips strips;
    strips.asked = true;

    // The top's edge in the unit, by the game's own floor test (TopAt). The test is on
    // whole numbers, so the edge is the same on every line of the unit, and it is found on
    // the unit's middle. The face has the edge within a unit; the test is asked from over
    // the top.
    const Tilted& at = _pyramids[size_t(pyramid)];
    const float middle = float(unit) + 0.5f - _homeAlong;
    const float middleX = _homeX + _alongX * middle;
    const float middleZ = _homeZ + _alongZ * middle;
    const float edge = at.face.EdgeOut(_outX, _outZ, middleX, middleZ);
    const float above = at.face.TopHeight(middleX + float(_outX) * edge, middleZ + float(_outZ) * edge) + 50.0f;
    float height = 0.0f;
    float inside = edge - 2.0f;
    float outside = edge + 2.0f;
    if (at.pyramid.TopAt(middleX + float(_outX) * inside, above, middleZ + float(_outZ) * inside, height) == nullptr
        || at.pyramid.TopAt(middleX + float(_outX) * outside, above, middleZ + float(_outZ) * outside, height) != nullptr)
        return strips;
    for (int i = 0; i < 14; i++)
    {
        const float between = (inside + outside) / 2.0f;
        if (at.pyramid.TopAt(middleX + float(_outX) * between, above, middleZ + float(_outZ) * between, height) != nullptr)
            inside = between;
        else
            outside = between;
    }

    // Where in the unit the carry takes a Mario who lands at the edge onto a whole number
    // along it. The carry changes evenly along a unit, by a few hundredths over it, so it
    // is taken at the unit's two ends. A unit and its carry reach over one whole number or
    // over two. The unit is split there, unless that leaves a part too thin to aim at, and
    // the lines are shared out: two to each of two parts, or the two outer parts of three
    // get one each.
    auto carried = [&](float share) //how far along the edge the next tilt carries a Mario who lands at the edge, at a share of the unit
    {
        const float along = float(unit) + share - _homeAlong;
        float x = _homeX + _alongX * along + float(_outX) * inside;
        float z = _homeZ + _alongZ * along + float(_outZ) * inside;
        const float before = _alongX * x + _alongZ * z;
        float y = height;
        AirStep::Pyramid moved = at.pyramid;
        moved.Tilt(x, y, z, true);
        return _alongX * x + _alongZ * z - before;
    };
    const float carryFrom = carried(0.0f);
    const float stretch = 1.0f + carried(1.0f) - carryFrom;
    std::array<float, 2> splits = { 0.0f, 0.0f };
    int splitCount = 0;
    if (stretch > 0.5f)
    {
        for (float whole = std::floor(carryFrom) + 1.0f; splitCount < 2; whole += 1.0f)
        {
            const float share = (whole - carryFrom) / stretch;
            if (share > 1.0f - AimThinnest)
                break;
            if (share >= AimThinnest)
                splits[size_t(splitCount++)] = share;
        }
    }
    static_assert(AimLines == 4);
    std::array<float, AimLines + 1> parts = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    if (splitCount == 1)
        parts = { 0.0f, splits[0] / 2.0f, splits[0], (splits[0] + 1.0f) / 2.0f, 1.0f };
    else if (splitCount == 2)
        parts = { 0.0f, splits[0], (splits[0] + splits[1]) / 2.0f, splits[1], 1.0f };

    // The strip on each line: the places a Mario who lands is carried off the top from by
    // the next tilt. Across the edge the carry changes little over a unit, so they reach
    // from the edge inward without a gap. The innermost is looked for at twice the depth
    // each time, from the narrowest strip aimed at, and then between the last depth that
    // is a NUT spot and the first that is not.
    for (int line = 0; line < AimLines; line++)
    {
        strips.lines[size_t(line)].from = parts[size_t(line)];
        strips.lines[size_t(line)].to = parts[size_t(line) + 1];
        const float along = float(unit) + (parts[size_t(line)] + parts[size_t(line) + 1]) / 2.0f - _homeAlong;
        const float lineX = _homeX + _alongX * along;
        const float lineZ = _homeZ + _alongZ * along;
        auto nutSpot = [&](float out, float& top) //a landing at a place across the edge is on a NUT spot, and the top's height there
        {
            const float x = lineX + float(_outX) * out;
            const float z = lineZ + float(_outZ) * out;
            return at.pyramid.TopAt(x, above, z, top) != nullptr && at.pyramid.NutSpot(x, top, z);
        };
        float highHeight = 0.0f;
        if (!nutSpot(inside, highHeight))
            continue;
        float lowHeight = highHeight;
        float spot = inside;
        float plain = inside;
        bool ends = false;
        for (float depth = AimNarrowest; !ends && depth < 2.0f * AimDeepest; depth *= 2.0f)
        {
            const float deeper = inside - std::min(depth, AimDeepest);
            if (nutSpot(deeper, height))
            {
                spot = deeper;
                lowHeight = height;
            }
            else
            {
                plain = deeper;
                ends = true;
            }
        }
        if (inside - spot < AimNarrowest)
            continue;
        for (int i = 0; ends && i < 4; i++)
        {
            const float between = (plain + spot) / 2.0f;
            if (nutSpot(between, height))
            {
                spot = between;
                lowHeight = height;
            }
            else
                plain = between;
        }
        strips.lines[size_t(line)].low = spot;
        strips.lines[size_t(line)].high = inside;
        strips.lines[size_t(line)].height = std::max(lowHeight, highHeight);
        strips.any = true;
    }
    return strips;
}

int BitfsScEndingMetrics::FallSearch::AimAtNutSpots(const AirStep::Mario& from, int tilted, std::array<Aim, MaxAims>& aims)
{
    const AirStep::Pyramid& here = _pyramids[size_t(tilted)].pyramid;
    const float outNow = float(_outX) * (from.x - _homeX) + float(_outZ) * (from.z - _homeZ);
    const float alongNow = _alongX * (from.x - _homeX) + _alongZ * (from.z - _homeZ);
    const float edge = _pyramids[size_t(tilted)].face.EdgeOut(_outX, _outZ, from.x, from.z);

    // A frame of his fall (update_air_without_turn). The drag takes AirDrag off his speed,
    // which leaves him a velocity across the edge and along it. Then the stick: its part
    // along his facing changes his speed by ForwardStrain at the most, and its part across
    // moves him SidewaysStrain a frame at the most, the two on a circle. So the velocities
    // a stick can give him are an ellipse around the one the drag leaves, and these are
    // its reach across the edge and along it.
    const float drag = from.forwardVel > AirDrag ? from.forwardVel - AirDrag : from.forwardVel < -AirDrag ? from.forwardVel + AirDrag : 0.0f;
    const float restOut = drag * _facingOut;
    const float restAlong = drag * _facingAlong;
    const float reachOut = std::sqrt(ForwardStrain * _facingOut * ForwardStrain * _facingOut + SidewaysStrain * _sideOut * SidewaysStrain * _sideOut);
    const float reachAlong = std::sqrt(ForwardStrain * _facingAlong * ForwardStrain * _facingAlong + SidewaysStrain * _sideAlong * SidewaysStrain * _sideAlong);
    // His facing and the direction across it are at right angles, to the trig tables'
    // rounding, so a velocity has one speed and one sideways strain.
    const float turned = _facingOut * _sideAlong - _sideOut * _facingAlong;
    if (std::fabs(turned) < 0.5f || reachAlong < 0.5f)
        return 0;
    // Not where no stick takes him to a strip within the frame. A strip lies within
    // AimDeepest inside the edge, and the face has the edge within a unit.
    if (outNow + std::max(0.0f, restOut + reachOut) < edge - AimDeepest - 1.0f)
        return 0;

    // Where the frame begins: over the top, or beside it, which is where the frame after a
    // landing on a NUT spot begins.
    float topNow = 0.0f;
    const bool beside = here.TopAt(from.x, from.y, from.z, topNow) == nullptr;

    // The whole units of the edge a stick can take him to within the frame, and in each
    // that has a strip, the frame's four quarter steps (perform_air_step): by the end of
    // one he has moved that part of the frame's velocity, and fallen that part of his
    // falling speed. He lands on the first quarter step that ends over the top, at its
    // height or under it.
    const int unitNow = int(std::floor(alongNow + _homeAlong));
    const int first = std::max(unitNow - AimSpan, int(std::floor(alongNow + std::min(0.0f, restAlong - reachAlong) + _homeAlong)));
    const int last = std::min(unitNow + AimSpan, int(std::floor(alongNow + std::max(0.0f, restAlong + reachAlong) + _homeAlong)));
    int count = 0;
    for (int unit = first; unit <= last; unit++)
    {
        const Strips& kept = StripsAt(tilted, unit);
        if (!kept.any)
            continue;
        const std::array<Strip, AimLines> lines = kept.lines;
        for (int step = 1; step <= 4; step++)
        {
            const float part = float(step) / 4.0f;
            const float height = from.y + part * from.vy;
            // The innermost place of a strip that this quarter step can land him at. From
            // beside the top it is the first quarter step that ends over the top only where
            // the one before still ends beside it: he moves evenly, so that leaves the
            // strip's outermost part, the narrower the later the quarter step.
            auto innermost = [&](const Strip& strip)
            {
                return beside && step > 1 ? std::max(strip.low, strip.high - (outNow - strip.high) / float(step - 1)) : strip.low;
            };
            // The unit's lines, until a stick lands him in the unit.
            bool lands = false;
            for (const Strip& strip : lines)
            {
                if (strip.high <= strip.low || height > strip.height + 0.01f)
                    continue;
                // The part of the line's strip that a stick can end this quarter step in.
                // It is looked for in the line's part of the unit where no stick would
                // take him, or as near that as the part goes: there the stick has the most
                // left for moving him across the edge. What the stick adds to his velocity
                // along the edge is then given. That leaves the sticks on a chord of their
                // circle, and a chord is a stretch across the edge: around `centre`,
                // `half` to either side.
                const float inset = std::min(AimInset, (strip.to - strip.from) / 4.0f);
                const float along = std::clamp(alongNow + part * restAlong, float(unit) + strip.from - _homeAlong + inset, float(unit) + strip.to - _homeAlong - inset);
                const float added = (along - alongNow) / part - restAlong;
                const float share = added / reachAlong;
                if (share * share >= 1.0f)
                    continue;
                const float mixed = ForwardStrain * ForwardStrain * _facingOut * _facingAlong + SidewaysStrain * SidewaysStrain * _sideOut * _sideAlong;
                const float centre = outNow + part * (restOut + share * mixed / reachAlong);
                const float half = part * ForwardStrain * SidewaysStrain * std::fabs(turned) * std::sqrt(1.0f - share * share) / reachAlong;
                const float low = std::max(innermost(strip), centre - half);
                const float high = std::min(strip.high, centre + half);
                if (low > high)
                    continue;

                // The middle of that part is the place aimed at. Not where an earlier
                // quarter step lands him on the way there: one that ends over the top, at
                // its height or under it.
                const float out = (low + high) / 2.0f;
                bool sooner = false;
                for (int earlier = 1; earlier < step && !sooner; earlier++)
                {
                    const float way = float(earlier) / float(step);
                    const float wayOut = outNow + way * (out - outNow);
                    const float wayAlong = alongNow + way * (along - alongNow);
                    const float wayHeight = from.y + float(earlier) / 4.0f * from.vy;
                    float top = 0.0f;
                    sooner = here.TopAt(_homeX + float(_outX) * wayOut + _alongX * wayAlong, wayHeight, _homeZ + float(_outZ) * wayOut + _alongZ * wayAlong, top) != nullptr
                        && wayHeight <= top;
                }
                if (sooner)
                    continue;

                // The velocity that ends this quarter step there, and the stick that makes
                // it: its part along his facing and its part across, each as a share of a
                // full stick.
                const float velocityOut = (out - outNow) / part;
                const float velocityAlong = (along - alongNow) / part;
                const float forward = ((velocityOut * _sideAlong - _sideOut * velocityAlong) / turned - drag) / ForwardStrain;
                const float sideways = (_facingOut * velocityAlong - velocityOut * _facingAlong) / turned / SidewaysStrain;
                const float magnitude = std::min(1.0f, std::sqrt(forward * forward + sideways * sideways));

                // That stick as the controller has it (update_mario_joystick_inputs, read
                // backward): the intended magnitude is the square of the stick's length,
                // the intended yaw its direction turned by the camera's yaw. The
                // controller's sticks are whole numbers, so the solved stick lies between
                // some of them, and a strip is narrow. So each of those around it is read
                // as the game reads it, and where its frame is to end this quarter step is
                // worked out: in this unit, in some line's part of it, inside that line's
                // strip. Those that are to end deepest inside a strip are played.
                const int16_t base = int16_t(_yaw + atan2s(forward, sideways) - _cameraYaw);
                const float length = 64.0f * std::sqrt(magnitude);
                const int solvedX = int(std::lround(length * gSineTable[uint16_t(base) >> 4]));
                const int solvedY = int(std::lround(-length * gCosineTable[uint16_t(base) >> 4]));
                struct Tried
                {
                    float inside = 0;
                    Aimed stick;
                };
                std::array<Tried, AimPlays> deepest;
                int found = 0;
                for (int x = solvedX - AimReach; x <= solvedX + AimReach; x++)
                {
                    for (int y = solvedY - AimReach; y <= solvedY + AimReach; y++)
                    {
                        // The controller's stick with its dead zone back on: the game takes
                        // 6 off either axis from 8 on, so no axis is read as 1 (adjust_analog_stick).
                        if (x == 1 || x == -1 || y == 1 || y == -1)
                            continue;
                        const int rawX = x > 0 ? x + 6 : x < 0 ? x - 6 : 0;
                        const int rawY = y > 0 ? y + 6 : y < 0 ? y - 6 : 0;
                        if (rawX < -128 || rawX > 127 || rawY < -128 || rawY > 127)
                            continue;
                        const auto read = Inputs::GetIntendedYawMagFromInput(int8_t(rawX), int8_t(rawY), _cameraYaw);
                        const uint16_t turn = uint16_t(int16_t(read.first - _yaw)) >> 4;
                        float speed = drag + read.second / 32.0f * gCosineTable[turn] * ForwardStrain;
                        if (speed > 32.0f)
                            speed -= 1.0f;
                        if (speed < -16.0f)
                            speed += 2.0f;
                        const float strain = read.second / 32.0f * gSineTable[turn] * SidewaysStrain;
                        const float endsOut = outNow + part * (speed * _facingOut + strain * _sideOut);
                        const float endsAlong = alongNow + part * (speed * _facingAlong + strain * _sideAlong);
                        const float within = endsAlong + _homeAlong - float(unit);
                        if (within < 0.0f || within >= 1.0f)
                            continue;
                        size_t line = 0;
                        while (line + 1 < lines.size() && within >= lines[line].to)
                            line++;
                        const Strip& nearest = lines[line];
                        if (nearest.high <= nearest.low)
                            continue;
                        const float least = innermost(nearest);
                        if (endsOut < (least > nearest.low ? least : least - AimSlack) || endsOut > nearest.high + 0.01f)
                            continue;
                        Tried tried{ std::min(endsOut - least, nearest.high - endsOut), Aimed{ Stick{ read.first, read.second }, int8_t(rawX), int8_t(rawY) } };
                        for (int i = 0; i < found; i++)
                        {
                            if (tried.inside > deepest[size_t(i)].inside)
                                std::swap(tried, deepest[size_t(i)]);
                        }
                        if (found < AimPlays)
                            deepest[size_t(found++)] = tried;
                    }
                }
                for (int i = 0; i < found && !lands; i++)
                {
                    AirStep::Mario mario = from;
                    const Aimed& stick = deepest[size_t(i)].stick;
                    if (!AirStep::FrameOnTilted(mario, here, stick.stick.yaw, stick.stick.mag, false))
                        continue;
                    if (!mario.landed || mario.action != ACT_FREEFALL_LAND || !mario.onPlatform || !here.NutSpot(mario.x, mario.y, mario.z))
                        continue;
                    aims[size_t(count++)] = Aim{ stick, mario };
                    lands = true;
                }
                if (lands)
                    break;
            }
            if (count == MaxAims)
                return count;
        }
    }
    return count;
}

void BitfsScEndingMetrics::FallSearch::Sticks(const Catch& found, Path& sticks) const
{
    sticks[size_t(found.frames) - 1] = found.stick;
    int state = found.parent;
    for (int frame = found.frames - 1; frame >= 1; frame--)
    {
        const State& at = _levels[size_t(frame)][size_t(state)];
        sticks[size_t(frame) - 1] = at.stick;
        state = at.parent;
    }
}

uint32_t BitfsScEndingMetrics::FallSearch::Landings(const Catch& found) const
{
    uint32_t landings = 0;
    int state = found.parent;
    for (int frame = found.frames - 1; frame >= 1; frame--)
    {
        const State& at = _levels[size_t(frame)][size_t(state)];
        if (at.landed)
            landings |= uint32_t(1) << (frame - 1);
        state = at.parent;
    }
    return landings;
}

int BitfsScEndingMetrics::FallTurn(const AirStep::Mario& mario)
{
    // The bits of his place, mixed: whole-number arithmetic, the same on every platform.
    uint32_t mixed = std::bit_cast<uint32_t>(mario.x) * 0x9E3779B1u;
    mixed = (mixed ^ (mixed >> 15) ^ std::bit_cast<uint32_t>(mario.z)) * 0x85EBCA77u;
    mixed ^= mixed >> 13;
    return int(mixed % uint32_t(65536 / FallYaws));
}

int BitfsScEndingMetrics::FallSticks(int16_t facing, int turn, int16_t cameraYaw, std::array<FallSearch::Stick, FallStickCount>& sticks, std::array<std::pair<int8_t, int8_t>, FallStickCount>& inputs)
{
    int stickCount = 1;
    sticks[0] = FallSearch::Stick{ facing, 0.0f };
    inputs[0] = std::pair<int8_t, int8_t>(int8_t(0), int8_t(0));
    for (int direction = 0; direction < FallYaws; direction++)
    {
        for (float magnitude : FallMagnitudes)
        {
            const auto input = Inputs::GetClosestInputByYawHau(int16_t(facing + turn + direction * (65536 / FallYaws)), magnitude, cameraYaw);
            bool known = false;
            for (int i = 0; i < stickCount; i++)
                known = known || inputs[size_t(i)] == input;
            if (known)
                continue;
            const auto intended = Inputs::GetIntendedYawMagFromInput(input.first, input.second, cameraYaw);
            sticks[size_t(stickCount)] = FallSearch::Stick{ intended.first, intended.second };
            inputs[size_t(stickCount)] = input;
            stickCount++;
        }
    }
    return stickCount;
}

std::shared_ptr<const BitfsScEndingMetrics::Fall> BitfsScEndingMetrics::SearchFall(const BitfsScEndingArgs& args, const CustomScriptStatus& state,
    const MarioState* marioState, const Object* pyramid, const PushRange& pushes, int16_t cameraYaw, bool bDown)
{
    // On the last frame before the C-up NUT spot trick's fall the falls begin with the
    // next frame, whose update stops Mario and drops him before any step of his
    // (CalculatePhase has the chain). So he is taken as that leaves him: falling, with no
    // speed. The pyramid is still his platform, so the search's first tilt is toward him
    // and carries him off the top, as the game's will. The departure is still ahead: the
    // fall has the probe's whole window after it, and every hover frame.
    const bool trick = state.cUpNutNext;
    const int framesLeft = trick ? args.probeWindow + 1 : int(int64_t(args.probeWindow) - (state.frame - state.departureFrame));
    const int hoversLeft = trick || state.nutLandings > 0 ? MaxHoverFrames : std::max(0, MaxHoverFrames - state.strainBackFrames);
    const int diveFrom = args.weightAirDive <= 0 || (!trick && marioState->action != ACT_FREEFALL) ? 0 : bDown ? 2 : 1;
    AirStep::Mario mario = AirStep::Mario::Of(marioState, pyramid);
    if (trick)
    {
        mario.action = ACT_FREEFALL;
        mario.forwardVel = 0.0f;
    }

    // The search is this call's own: it begins with nothing and is gone when the call ends.
    FallSearch search;
    if (!search.Start(mario, AirStep::Pyramid::Of(pyramid), args.squishEdgeX, args.squishEdgeZ, pushes, framesLeft, hoversLeft, diveFrom, args.weightAirNutSpot > 0, cameraYaw))
        return nullptr;
    std::array<FallSearch::Stick, FallStickCount> sticks;
    std::array<std::pair<int8_t, int8_t>, FallStickCount> inputs;
    const int stickCount = FallSticks(mario.yaw, FallTurn(mario), cameraYaw, sticks, inputs);
    search.Search(sticks.data(), stickCount);
    const std::vector<FallSearch::Catch>& found = search.Catches();
    if (found.empty())
        return nullptr;

    // Each catch as the draw reads it, and its sticks, then the draw's order. Two catches
    // that are equal in all the draw reads are ordered by how the search came to them, so
    // the order is one order whatever the sort does with equals.
    const float outX = float(args.squishEdgeX);
    const float outZ = float(args.squishEdgeZ);
    const float alongX = -outZ;
    const float alongZ = outX;
    std::vector<Fall::Catch> catches(found.size());
    std::vector<FallSearch::Path> paths(found.size());
    std::vector<uint32_t> order(found.size());
    for (size_t i = 0; i < found.size(); i++)
    {
        Fall::Catch& reached = catches[i];
        reached.frames = found[i].frames;
        reached.landings = search.Landings(found[i]);
        reached.diveFrame = found[i].diveFrame;
        reached.place = int(std::floor((alongX * (found[i].x - pyramid->oPosX) + alongZ * (found[i].z - pyramid->oPosZ)) / FallDrawAlong));
        reached.speed = int(std::floor(found[i].speed / FallDrawSpeed));
        reached.path = uint32_t(i);
        search.Sticks(found[i], paths[i]);
        order[i] = uint32_t(i);
    }
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) //comparator
        {
            const Fall::Catch& first = catches[a];
            const Fall::Catch& second = catches[b];
            if (first.landings != second.landings)
                return first.landings < second.landings;
            if (first.diveFrame != second.diveFrame)
                return first.diveFrame < second.diveFrame;
            if (first.place != second.place)
                return first.place < second.place;
            if (first.speed != second.speed)
                return first.speed < second.speed;
            if (first.frames != second.frames)
                return first.frames < second.frames;
            return found[a].parent != found[b].parent ? found[a].parent < found[b].parent : found[a].stick < found[b].stick;
        });

    // The fall's sticks: those searched on every frame, then the aimed ones that a catch's
    // fall plays, in the order the catches come to them. The search aims far more sticks
    // than end in a catch, and a fall is kept for as long as its frame's status is.
    auto fall = std::make_shared<Fall>();
    fall->inputs.assign(inputs.begin(), inputs.begin() + stickCount);
    const std::vector<FallSearch::Aimed>& aimed = search.AimedSticks();
    constexpr uint16_t unplaced = 0xFFFF;
    std::vector<uint16_t> placed(aimed.size(), unplaced);
    fall->catches.reserve(found.size());
    for (uint32_t index : order)
    {
        const Fall::Catch& reached = catches[index];
        for (int frame = 0; frame < reached.frames; frame++)
        {
            uint16_t& stick = paths[index][size_t(frame)];
            if (stick < stickCount)
                continue;
            uint16_t& place = placed[size_t(stick) - size_t(stickCount)];
            if (place == unplaced)
            {
                place = uint16_t(fall->inputs.size());
                fall->inputs.emplace_back(aimed[size_t(stick) - size_t(stickCount)].x, aimed[size_t(stick) - size_t(stickCount)].y);
            }
            stick = place;
        }
        fall->catches.push_back(reached);
    }
    fall->paths = std::move(paths);
    return fall;
}

bool BitfsScEndingMetrics::CUpNutNext(const MarioState* marioState, const Object* pyramid)
{
    // What the next frame's update will find (CalculatePhase has the chain it then runs): a
    // walk or a slowdown at CUpNutSpeed or under, first person, and no floor within 100
    // under him. First person is the camera's C-up mode in an action that allows it, as
    // these two do (update_mario_inputs). His floor is the game's own test, on the pyramid
    // after its next tilt, which carries him: both by the pyramid's model.
    if (marioState->action != ACT_WALKING && marioState->action != ACT_DECELERATING)
        return false;
    if (!(std::fabs(marioState->forwardVel) <= CUpNutSpeed) || marioState->marioObj->platform != pyramid)
        return false;
    const int16_t cameraFlags = *static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
    if (!(cameraFlags & CamMoveCUpMode))
        return false;
    return AirStep::Pyramid::Of(pyramid).NutSpot(marioState->pos[0], marioState->pos[1], marioState->pos[2]);
}

bool BitfsScEndingMetrics::OverSquishEdge(const MarioState* marioState, const Object* pyramid)
{
    // The outer edge nearest Mario must be the squish edge, and he must be on it or past it
    // (within a unit: the game's vertices are shorts).
    const Face face = Face::Of(pyramid);
    const float x = marioState->pos[0];
    const float z = marioState->pos[2];
    static constexpr int sides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    float nearest = INFINITY;
    int nearestX = 0;
    int nearestZ = 0;
    for (const auto& side : sides)
    {
        const float distance = std::fabs(face.EdgeOut(side[0], side[1], x, z) - face.Out(side[0], side[1], x, z));
        if (distance < nearest)
        {
            nearest = distance;
            nearestX = side[0];
            nearestZ = side[1];
        }
    }
    if (nearestX != _args.squishEdgeX || nearestZ != _args.squishEdgeZ)
        return false;
    return face.Out(_args.squishEdgeX, _args.squishEdgeZ, x, z) >= face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, x, z) - 1.0f;
}

float BitfsScEndingMetrics::EdgeDistance(const MarioState* marioState, const Object* pyramid)
{
    const Face face = Face::Of(pyramid);
    const float x = marioState->pos[0];
    const float z = marioState->pos[2];
    static constexpr int sides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    float nearest = INFINITY;
    for (const auto& side : sides)
        nearest = std::min(nearest, face.EdgeOut(side[0], side[1], x, z) - face.Out(side[0], side[1], x, z));
    return nearest;
}

void BitfsScEndingMetrics::SlowLeave(MarioState* marioState, const Object* pyramid)
{
    // The frames the stage's slow leave is drawn on from idle: Mario stands still at the
    // squish edge, within the leave's reach of it, and the move is on.
    if (_args.weightLeaveSlow <= 0 || CustomStatus.phase != Phase::EDGE)
        return;
    if (marioState->action != ACT_IDLE || marioState->forwardVel != 0.0f)
        return;
    const Face face = Face::Of(pyramid);
    const float inside = face.EdgeOut(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2])
        - face.Out(_args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[2]);
    if (inside > LeaveSlowReach)
        return;

    // One frame of a walk off on each of the leave's sticks, played and reverted. The
    // slowest that leaves the platform is kept, by its speed off the squish edge; of two
    // as slow, the one tried first. The stage's move chooses the same way where it tries
    // the sticks itself, from a stop (Scattershot_BitfsScEnding::LeaveSlow).
    struct Leave
    {
        float speed = 0; // off the squish edge, after the frame
        int8_t stickX = 0;
        int8_t stickY = 0;
    };
    const Camera* camera = *(Camera**)(ReadState("gCamera"));
    const int16_t offEdgeYaw = atan2s(_squishOutZ, _squishOutX);
    const auto slowest = CompareAdhoc<Leave, std::tuple<int8_t, int8_t>>(
        [&](auto iteration, auto& params) //paramsGenerator
        {
            if (iteration >= LeaveSlowSticks)
                return false;
            params = std::tuple(LeaveSlowStick(int(iteration), offEdgeYaw, camera->yaw));
            return true;
        },
        [&](auto status, int8_t stickX, int8_t stickY) //script
        {
            AdvanceFrameWrite(Inputs(0, stickX, stickY));
            if (MarioDeath::IsDying(*marioState) || !(marioState->action & ACT_FLAG_AIR))
                return false;
            status->speed = _squishOutX * marioState->vel[0] + _squishOutZ * marioState->vel[2];
            status->stickX = stickX;
            status->stickY = stickY;
            return true;
        },
        [&](auto incumbent, auto challenger) //comparator
        {
            return challenger->speed < incumbent->speed ? challenger : incumbent;
        },
        [&](auto) { return false; } //terminator
    );
    CustomStatus.slowLeaveTried = true;
    CustomStatus.slowLeaveFound = slowest.executed;
    CustomStatus.slowLeaveX = slowest.stickX;
    CustomStatus.slowLeaveY = slowest.stickY;
}

void BitfsScEndingMetrics::Probe(MarioState* marioState, Object* pyramid)
{
    if (!CustomStatus.departed || _args.bully < 0 || CustomStatus.onPlatform)
        return;
    if (int64_t(GetCurrentFrame()) - CustomStatus.departureFrame > int64_t(_args.probeWindow))
        return;

    // The frame the squish comes: the next frame's face covering Mario where he is, and the
    // pushes that can cancel it (CatchPlacements; ROADMAP 4.11, 2026-10-10). On any other
    // frame a probe is a knockback whatever the placement, and a squish no push cancels is a
    // pancake, so neither is played. A dive fast enough to attack the bully is such a
    // squish too: no placement gives him the knockback's speed (Attacks).
    Object* objectPool = (Object*)(ReadState("gObjectPool"));
    Object* bully = &objectPool[_args.bully];
    const PushRange pushes = PushRange::Of(bully->hitboxRadius, bully->hurtboxRadius, marioState->marioObj);
    std::array<Placement, MaxPlacements> placements;
    int count = CatchPlacements(NextFace(pyramid), _args.squishEdgeX, _args.squishEdgeZ, marioState->pos[0], marioState->pos[1], marioState->pos[2], pushes, placements);
    if (count > 0 && Attacks(marioState->action, marioState->forwardVel))
        count = 0;
    CustomStatus.catchPlacements = count;
    if (count <= 0)
        return;

    // The normal must be the target's on the frame the probe reads (the maintainer,
    // 2026-10-06), so with a target the probe runs only where the target is within the
    // probe's frames on both axes: off the platform each axis steps 0.01 toward flat a
    // frame, and the probe checks the frame itself.
    if (_args.targetGiven
        && (std::abs(CustomStatus.incrementFrames[0]) > _args.probeFrames || std::abs(CustomStatus.incrementFrames[2]) > _args.probeFrames))
        return;

    // interact_bully begins with push_mario_out_of_object(m, o, 5.0f): Mario is set the
    // range's longest push from the bully's center, along the line from the bully to him. So
    // a bully placed behind Mario, against the direction wanted, by that distance less the
    // push, moves him the push in it, and the bully's own motion along the push is what the
    // knockback hands him as speed (along his facing it hands him nothing). The placements
    // are tried in CatchPlacements' order, the shortest push first, and the first that
    // succeeds is in the solution (probeIndex, probeDx, probeDz).

    // The clean state of this frame, before any write: every placement's sandbox loads it
    // back, and nothing after this point saves.
    Save();
    CustomStatus.probed = true;

    for (int index = 0; index < count; index++)
    {
        const Placement& placement = placements[index];
        const float behind = pushes.longest - placement.push;
        const float offsetX = -placement.dirX * behind;
        const float offsetZ = -placement.dirZ * behind;
        ProbeResult result = ProbeOnce(marioState, bully, offsetX, offsetZ, atan2s(placement.dirZ, placement.dirX));

        const bool targetMet = !_args.targetGiven || (result.normalX == _args.targetNx && result.normalZ == _args.targetNz);
        const bool success = Cancels(result);

        // The record: the placement that succeeded, else the one whose knockback took (the
        // game sets Mario's invincibility timer with it; the knockback's speed is capped
        // under a run's, so speed alone would hide it), else the fastest.
        const bool better = index == 0 || success
            || result.invincTimer > CustomStatus.probeInvincTimer
            || (result.invincTimer == CustomStatus.probeInvincTimer && std::fabs(result.speed) > std::fabs(CustomStatus.probeSpeed));
        if (better)
        {
            CustomStatus.probeIndex = index;
            CustomStatus.probeDx = offsetX;
            CustomStatus.probeDz = offsetZ;
            CustomStatus.probeAction = result.action;
            CustomStatus.probeSpeed = result.speed;
            CustomStatus.probeHeight = result.height;
            CustomStatus.probeNormalX = result.normalX;
            CustomStatus.probeNormalZ = result.normalZ;
            CustomStatus.probeTargetMet = targetMet;
            CustomStatus.probeCollisions = result.collisions;
            CustomStatus.probeBullyHit = result.bullyHit;
            CustomStatus.probeInvincTimer = result.invincTimer;
            CustomStatus.probeTrackPlatformContact = result.trackPlatformContact;
        }
        if (success)
        {
            CustomStatus.squishCancel = true;
            return;
        }
    }
}

BitfsScEndingMetrics::ProbeResult BitfsScEndingMetrics::ProbeOnce(MarioState* marioState, Object* bully, float offsetX, float offsetZ, int16_t pushYaw)
{
    ProbeResult result;
    Object* pyramid = Pyramid();
    ExecuteAdhoc([&]()
        {
            //! UNSAFE: the squish probe writes the bully (AGENTS.md, hard rule 1's exception).
            // From here to the end of this sandbox: written frame advances and reads only. A
            // load, a save or a child here could carry these bytes into a savestate the search
            // reuses; the sandbox's revert loads the save Probe made before them.
            bully->oPosX = marioState->pos[0] + offsetX;
            bully->oPosY = marioState->pos[1];
            bully->oPosZ = marioState->pos[2] + offsetZ;
            bully->oBullyPrevX = bully->oPosX;
            bully->oBullyPrevY = bully->oPosY;
            bully->oBullyPrevZ = bully->oPosZ;
            bully->oVelX = 0.0f;
            bully->oVelY = 0.0f;
            bully->oVelZ = 0.0f;
            bully->oForwardVel = _args.bullySpeed;
            bully->oMoveAngleYaw = pushYaw;
            bully->oFaceAngleYaw = pushYaw;
            bully->oAction = BullyActKnockback;
            bully->oBullyKBTimerAndMinionKOCounter = 0;
            bully->oInteractStatus = 0;
            bully->oIntangibleTimer = 0;

            for (int i = 0; i < _args.probeFrames; i++)
                AdvanceFrameWrite(Inputs(0, 0, 0));

            result.action = marioState->action;
            result.speed = marioState->forwardVel;
            result.height = marioState->pos[1];
            result.collisions = marioState->marioObj->numCollidedObjs;
            for (int i = 0; i < result.collisions && i < 4; i++)
                result.bullyHit |= marioState->marioObj->collidedObjs[i] == bully;
            result.invincTimer = marioState->invincTimer;
            result.normalX = pyramid->oTiltingPyramidNormalX;
            result.normalZ = pyramid->oTiltingPyramidNormalZ;
            result.faceYaw = marioState->faceAngle[1];
            if (_args.trackPlatformContacts)
                result.trackPlatformContact = *static_cast<const int32_t*>(ReadState("trackPlatformContactIndex"));
            return false;
        });
    return result;
}

bool BitfsScEndingMetrics::Cancels(const ProbeResult& result) const
{
    // Mario idle with the knockback's speed, well above the lava, on the frame the probe
    // reads, and the normal there the target's two floats when there is a target.
    const bool targetMet = !_args.targetGiven || (result.normalX == _args.targetNx && result.normalZ == _args.targetNz);
    return targetMet && result.action == ACT_IDLE
        && std::fabs(result.speed) >= _args.squishMinSpeed
        && result.height - LavaHeight >= _args.squishMinClearance;
}
