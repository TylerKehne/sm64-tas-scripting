#pragma once
#include <array>
#include <Scattershot.hpp>
#include <BitFSPyramidOscillation.hpp>
#include <cmath>
#include <sm64/Camera.hpp>
#include <sm64/Types.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Trig.hpp>

class Scattershot_BitfsDr_Solution
{
public:
    float fSpd = 0;
    float pyraNormX = 0;
    float pyraNormY = 0;
    float pyraNormZ = 0;
    float xzSum = 0;
    int currentOscillation = 0;
    int16_t roughTargetAngle = 0;
    std::array<int, 3> incrementFrames = { -1, -1, -1 };
    // The speed the minimum-downhill run from the crossing reaches, probed there in a sandbox
    // and rolled back (BitfsDrMetrics; the maintainer's original design): the speed the roots
    // and hand-overs are ranked by, the crossing itself being what is persisted.
    float downhillPeak = 0;
};

// The weights of the swing's moves after a crossing while the run is downhill, the draw's
// odds (the config's "moves" of a dr-oscillations stage; the maintainer, 2026-10-19: which
// weights give the most squish cancels in the least time is a measured question). The first
// swing from the leg keeps its own weights, and so does the uphill-turn phase while
// runUpAxis is 0 (SelectMovementOptions).
class BitfsDrMoveWeights
{
public:
    int leadRun = 9;    // LeadRun_1f: the stick of a fan around the facing that leaves the thinner lead largest
    int probeRun = 4;   // ProbeRun_1f: one frame downhill at the minimum angle from the facing, the probe's run
    int turnUphill = 1; // TurnUphill_1f, from over the turnaround's 16 of speed
    int turnAround = 1; // TurnAround, from a frame the slope took speed on
    int targetCrossing = 0; // TargetCrossing: the swing aimed at the crossing point the window asks for (the maintainer, 2026-10-21); 0 leaves it out

    // Three choices the example movies make and the moves above cannot (the maintainer,
    // 2026-11-21; ROADMAP 4.12), each a one-frame move the search draws, so that it can try
    // them at any frame and keep what works. 0 leaves one out of the draw.
    // The run out is what Mario does from a crossing to his turnaround; the way back is from
    // the turnaround's end to the next crossing.
    int runUpAxis = 0;        // RunUpAxis_1f: a frame of the run out up the slope, along the axis whose tilt has to flatten. Over 0, the uphill-turn phase draws by these weights too: the lead run, this frame, the turnaround (only after a frame that ran uphill) and the targeted move
    double faceDownSlope = 0; // FaceDownSlope_1f: the frame the turnaround stops on, the stick just past the game's held-back angle on the downhill side, so the way back begins down the slope. Its weight beside the way back's two moves, which weigh 1 each
    double keepFacing = 0;    // KeepFacing_1f: a frame of the way back that does not turn, beside the same two moves

    // RunningLoop: the reversal at the end of the run out as a loop Mario runs, in the
    // turnaround's place (the maintainer, 2026-12-02; Scattershot_BitfsDr::RunningLoop).
    // Its weight beside the run out's moves in the uphill-turn phase, where the turnaround
    // is drawn; 0 leaves it out, and the stage is then as it was without the move.
    double runningLoop = 0;

    // DiveRecoverTurn: the reversal as a pause-buffered dive recover up the slope and a
    // quickturn, in the turnaround's place (the maintainer, 2026-12-02;
    // Scattershot_BitfsDr::DiveRecoverTurn). Its weight beside the run out's moves; 0
    // leaves it out, and the stage is then as it was without the move.
    double diveRecover = 0;
};

// Where the "gain speed each crossing" rule compares a crossing with the one two before it
// (the config's speedRule; the maintainer, 2026-10-19): nowhere, in the regime only (both
// crossings in it), or below the regime and in it alike (both below or both in it), never
// across the regime's edge.
enum class SpeedRule { OFF, REGIME, EVERYWHERE };
// Which of the rule's two comparisons apply (the config's speedGates; the maintainer,
// 2026-10-19): both, the crossing's speed against the earlier crossing's and the probed
// downhill run's peak against the peak that earlier swing reached; the run only; or the
// crossing only.
enum class SpeedGates { BOTH, RUN, CROSSING };
// Which rule holds a stage's tilt (the config's tiltRule; the maintainer, 2026-12-01 and
// 02). Both are judged on every frame after the leg.
// FLOORS, the default, the dr stage's: three floors (Scattershot_BitfsDr::TiltPasses). Once
// the tilt has been in the regime it stays at or above startXzSum; it is never under
// TiltFloor, a drop below the rest's own tilt; and below the regime, once it has begun to
// rise, it is at most 0.02 under the highest tilt the lineage has had. They compare a
// state with what its lineage did earlier, so a stage that continues another's
// oscillations from roots at a lower tilt than the fixer's hand-over refuses every state
// on its first frame under them (ROADMAP 4.35).
// WINDOW, the final oscillation stage's: the window rule (BitfsDrMetrics::TiltStepAllowed).
// A tilt below the window floor, startXzSum, may not go down, and a tilt at or above it
// may not go below it. It compares a frame with the one before it and with the floor
// only, so it is the same whether the stage's roots are below its window or above it.
enum class TiltRule { FLOORS, WINDOW };

class NormalSpecsDto
{
public:
    // The tilt (|nX| + |nZ|) from which the oscillation's regime holds (startXzSum,
    // minXzSum by default). Under the floors it is a floor the tilt may not fall below once
    // it has been there; the swings' ends build the tilt from the rest's own up to it.
    // Under the window rule it is the window floor (TiltRule above). minXzSum is the tilt a
    // solution of the last pass must have at its crossing. minAxis is how far into the
    // corner's quadrant each axis of the normal must stay (the fixer guarantees the rest's
    // lattice steps reversibly from its minNormal on, and short of it the search roams the
    // platform; ROADMAP 4.6).
    float startXzSum = 0;
    float minXzSum = 0;
    // The floors' setting: how far the tilt may fall below the rest's own, the tilt at the
    // fixer's hand-over (0.05 until 2026-12-01, a setting since; the maintainer). The floor
    // holds from the first frame after the leg begins, so that the search does not wander
    // the tilt down before the regime's floor is first reached. Where startXzSum is lower
    // than the rest's tilt less this, the floor is startXzSum: the tilt never falls below
    // the lower of the two (Scattershot_BitfsDr::TiltFloor). The window rule does not read
    // it.
    float maxDropBelowRest = 0.05f;
    // Which rule holds the tilt (TiltRule above): the floors, or the window rule as the
    // committed final oscillation stage has it.
    TiltRule tiltRule = TiltRule::FLOORS;
    // The oscillation the regime begins at (the maintainer, 2026-10-17): before it a lineage
    // is outside the regime whatever its tilt, under the climb rule and the sub-regime bins,
    // its crossings compared among themselves; from it the tilt over startXzSum is the
    // regime, with its floor. 0 asks none (the regime from the rest on). Counted from the
    // rest, as the metric script counts. The window rule does not go by it: it holds on
    // every oscillation.
    int minOscillations = 0;
    // The forward speed at which the leg from the hand-over ends and the first oscillation
    // begins: the least speed the first oscillation may turn around at. The game's
    // turnaround needs 16, and an uphill frame before it costs about a unit, so a leg handed
    // over at 16 cannot turn after one (the census of 2026-10-04, ROADMAP 4.6). From this
    // speed on the search picks the turnaround's frame. A higher value only takes the
    // earlier turnarounds away, and the first oscillation has a deadline that the hand-over
    // sets (Scattershot_BitfsDr::FirstOscillationFramesLeft): at 27.5 the turnaround and
    // the way back took about 19 frames after the leg, where the fixer's hand-overs left
    // 14 to 20, and the first oscillation came from 3 hand-overs of 11; at 17.5 it comes
    // from every one (2026-11-24, ROADMAP 4.28).
    float legExitSpeed = 16.0f;
    // The least height of Mario over the lava at the leg's end for the leg to count as a
    // solution (0: none). A diagnostic: at 60, where the leg's ends run 55 to 65, three
    // deterministic seeds of four found no first oscillation at all and all four do
    // without it, so the leg's height is not what the first swing's crossing turns on
    // (2026-10-04, ROADMAP 4.6).
    float legMinClearance = 0;
    // The ceiling a solution's tilt may not exceed: past it the swing's ends sink under the
    // lava, so a root carried there cannot be continued (the maintainer, 2026-10-03; near
    // 0.73 from the committed rest, the sum climbing about 0.02 an oscillation; 2 asks none).
    float maxXzSum = 2.0f;
    // The tilt a solution of the last pass, a hand-over to the next stage, may not exceed
    // (2 asks none): a ceiling on the hand-overs' tilt, so that they are alike in tilt (the
    // maintainer, 2026-10-17). maxXzSum above exempts the last pass; this is its own.
    float maxExitXzSum = 2.0f;
    // The least height above the lava a turnaround begun from a solution's frame would end
    // at (BitfsDrMetrics::TurnaroundClearance), for a solution of a pass with a pass after it
    // to be a root the next pass can continue from (0 asks none). The precise form of
    // maxXzSum: what fails at a sinking end is the floor under the turnaround, not the sum
    // (the maintainer's run of 2026-10-06 lost its third pass to roots at -20 to +3 here,
    // every lineage ending at the end 0 to 10 above the lava; the pass that succeeded turned
    // 23 to 75 above; ROADMAP 4.6).
    float minEndClearance = 0;
    // The least difference between |nX| and |nZ| at a crossing, from the second crossing on
    // (0: none). The maintainer's rule of 2026-10-10 (ROADMAP 4.12): at the example movies'
    // crossings the normal sits 0.27 to 0.31 further along one axis than the other, the lag
    // its speed comes from; ours sat 0.13 to 0.19 after the turn at the +z end.
    float minCrossingAxisDiff = 0;
    // Whether a solution of the last pass, a hand-over to the next stage, is held to one
    // cell of the normal (the maintainer, 2026-11-23: the cell follows from the tilt and the
    // difference, so nothing is picked by hand). The tilt window, minXzSum to maxExitXzSum,
    // holds the sum of the two axes. Along one tilt the cells lie 0.01 apart on each axis,
    // so their differences lie 0.02 apart, and the cell is the first whose difference is
    // minCrossingAxisDiff or more (BitfsDrMetrics::InFirstCell). False: every cell from
    // that difference up, and the stage hands on the fastest crossings of them all.
    bool oneCell = false;
    // Where the speed rule compares crossings (SpeedRule above). REGIME, the committed
    // setting, from 2026-10-18; EVERYWHERE was the rule's first form (2026-10-10) and gave
    // fewer squish cancels when tried again (ROADMAP 4.12).
    SpeedRule speedRule = SpeedRule::REGIME;
    // Which of the speed rule's two comparisons apply (SpeedGates above): both, the
    // committed setting, the downhill run only, or the crossing speed only.
    SpeedGates speedGates = SpeedGates::BOTH;
    float minAxis = 0;
    // The least height of Mario over the lava a state may have: lower, on a sinking end, the
    // surface is under him before the swing can leave it (the first swing's trap; 0 asks none).
    float minLavaClearance = 0;
    // How far (units) the first swing may fall back from the leg's end along the way to its
    // target, the chord's far end, before the state is refused: the leg ends on the sinking
    // end, downhill is toward it, and the search shoots every block alike, so a population
    // that runs on there fills the table, drowns, and starves the lineage that turns (the
    // maintainer, 2026-10-03). The turnaround itself overshoots a few frames' worth.
    float maxRetreat = INFINITY;
    // The old lineup's handover: when handoverXzSum lies above the rest's own tilt (which
    // the stage sets from the fixer's solution; 2 when unknown), the initial phase runs the
    // tilt up to handoverXzSum, with speed and leads, before the oscillation counts. 0 asks
    // none: the first leg from the rest.
    float handoverXzSum = 0;
    float restXzSum = 2.0f;
    // The least a crossing's normal must have on one of its two axes, from the second
    // crossing on (ValidateCrossingData's componentThreshold).
    float minMajor = 0;
};

class BitfsDrMetrics : public Script<Sm64Resource>
{
public:
    enum class Phase
    {
        INITIAL,
        RUN_DOWNHILL,
        TURN_UPHILL,
        TURN_AROUND,
        ATTEMPT_DR,
        QUICKTURN,
        RUN_DOWNHILL_PRE_CROSSING
    };

    class CrossingDto
    {
    public:
        uint64_t frame = 0;
        float speed = 0;
        float xzSum = 0;
        float nX = 0;
        float nZ = 0;
        float maxSpeed = 0;
        float maxDownhillSpeed = 0;
        bool inRegime = false; // the regime's tilt had been reached by this crossing
    };

    class CustomScriptStatus
    {
    public:
        bool initialized = false;
        int64_t initialFrame = -1;
        float marioX = 0;
        float marioY = 0;
        float marioZ = 0;
        uint64_t marioAction = 0;
        float fSpd = 0;
        float pyraNormX = 0;
        float pyraNormY = 0;
        float pyraNormZ = 0;
        float xzSum = 0;
        std::vector<CrossingDto> crossingData;
        int currentOscillation = 0;
        int currentCrossing = 0;
        bool reachedNormRegime = false;
        bool xzSumStartedIncreasing = false;
        float maxXzSum = 0; // the highest tilt since the rest (under the floors, the climb below the regime may be one shift under it)
        // Whether a frame of this oscillation broke the window rule (TiltStepAllowed). It is
        // carried from frame to frame, because a state is checked only where a move ends and
        // a move can play several frames. It starts again on the frame after a crossing; on
        // the crossing's own frame it is still that of the oscillation the crossing ends.
        // The leg's frames are not judged. A stage under the floors does not read it.
        bool windowRuleBroken = false;
        bool crossedThisFrame = false; // a crossing was recorded on this frame
        bool ranUphill = false; // the slope took speed this frame: Mario's floor angle against his facing, as apply_slope_accel decides it
        // While Mario is in a turnaround: it began after a frame that ran uphill, and every
        // frame he has slowed on since ran uphill too. False outside a turnaround. A turnaround
        // takes 4 of speed a frame, and the slope about 0.9 more while he faces uphill or 0.9
        // less while he faces downhill. His facing is fixed while he slows and the pyramid keeps
        // tilting under him, so one that began uphill can come to face downhill (ROADMAP 4.26).
        bool turnaroundUphill = false;
        float legEndX = 0; // where the leg ended (the initial phase's exit): the first swing's progress toward its target is measured from here
        float legEndZ = 0;
        float legEndY = 0; // Mario's height there: what the first swing has over the lava is decided at the leg's end
        int16_t roughTargetAngle = 8192;
        Phase phase = Phase::INITIAL;
        bool facingRoughTargetAngle = false;
        std::array<float, 3> adjustedRemainderError = { INFINITY, INFINITY, INFINITY };
        std::array<int, 3> incrementFrames = { -1, -1, -1 };
        int64_t frame = -1;
    };
    CustomScriptStatus CustomStatus = CustomScriptStatus();

    // The crossing rules: gain speed on the crossing two before where speedRule compares the
    // two (SpeedRuleCompares), in the comparisons speedGates asks; the normal's components at
    // least componentThreshold on one axis and minCrossingAxisDiff apart.
    static bool ValidateCrossingData(const BitfsDrMetrics::CustomScriptStatus& state, float componentThreshold, float minCrossingAxisDiff, SpeedRule speedRule,
        SpeedGates speedGates = SpeedGates::BOTH);
    // Whether a crossing's normal is in the first cell at or above a least difference
    // between its axes: the difference from minCrossingAxisDiff up to one cell's step above
    // it. The normal steps 0.01 an axis, so along one tilt (|nX| + |nZ| the same) the cells'
    // differences lie CellDiffStep apart, and with the tilt held to one value this names
    // one cell: the one a hand-over is held to (NormalSpecsDto::oneCell).
    static constexpr float CellDiffStep = 0.02f;
    static bool InFirstCell(float nX, float nZ, float minCrossingAxisDiff);
    // Whether the speed rule compares a crossing with the one two before it, from where each
    // is: in the regime or below it.
    static bool SpeedRuleCompares(SpeedRule speedRule, bool inRegime, bool earlierInRegime);
    // The window rule for one frame (TiltRule::WINDOW; the maintainer, 2026-12-01), judged
    // against the frame before it: a tilt below the window floor may not go down, and a
    // tilt at or above the floor may not go below it. So a stage whose roots are under its
    // window has to raise the tilt to it, and one whose roots are over it cannot spend its
    // states under it. The rule compares a frame with the one before it and with the floor,
    // never with what the lineage did earlier, so a stage that continues another stage's
    // oscillations can hold to it whatever tilt its roots came by (ROADMAP 4.35).
    // windowFloor is NormalSpecsDto::startXzSum.
    static bool TiltStepAllowed(float xzSumBefore, float xzSum, float windowFloor);
    static const char* PhaseName(Phase phase); // the enumerator's name, what the CSV holds

    // The corner a quadrant names, as the signs of the pyramid normal's x and z there (1: +x +z,
    // 2: +x -z, 3: -x -z, 4: -x +z, the convention of BitFsPyramidOscillation_RunDownhill), and
    // the two directions the tilt reverses between while Mario oscillates across that corner
    // (the chord across the quadrant, perpendicular to its diagonal).
    static int CornerSignX(int quadrant) { return quadrant < 3 ? 1 : -1; }
    static int CornerSignZ(int quadrant) { return quadrant == 1 || quadrant == 4 ? 1 : -1; }
    static int16_t RoughTargetAngleA(int quadrant) { return int16_t(-8192 + 16384 * (quadrant - 1)); }
    static int16_t RoughTargetAngleB(int quadrant) { return int16_t(24576 + 16384 * (quadrant - 1)); }

    // The height above the lava Mario's floor would have at the end of a turnaround begun
    // now: he runs on to a stop at the game's turnaround deceleration (about 4.8 a frame),
    // the pyramid steps its normal toward him meanwhile (approach_by_increment, 0.01 an axis
    // a frame), and the face's height there comes from the collision data (a square 307 wide
    // either way, 307 above the pyramid's position, perpendicular to the normal made unit as
    // the game's transform makes it). Negative: the floor is under the lava before he has
    // stopped, and on a sinking end no later turn does better. Game-free, so a test can hold
    // it to recorded hand-overs (test_bitfs_dr_rules.cpp).
    static float StepToward(float goal, float value, float increment); // the pyramid's 0.01 step
    static float TurnaroundClearance(float normalX, float normalY, float normalZ,
        float marioX, float marioZ, int16_t faceYaw, float speed, float pyramidX, float pyramidY, float pyramidZ);
    // The height above the lava of the face at a normal's equilibrium point: the spot where
    // the pyramid's goal is that normal, so that the tilt would stop if Mario stood there
    // (500 times the normal's x and z over its y, from the pyramid's position; the goal is a
    // unit vector, so its y is what is left of the length). A crossing's normal is the
    // equilibrium point he has just passed, so a crossing with that normal happens near this
    // height: in the sweep of 2026-12-08 Mario was from 47 units below it to 16.5 above it on
    // the frames just after a crossing (README.md, "Sweeps"). The face is TurnaroundClearance's.
    // Game-free, as the sweep needs it before any run.
    static float EquilibriumClearance(float normalX, float normalZ, float pyramidY);

    BitfsDrMetrics() = default;
    // runningLoop: whether the search draws the running loop (BitfsDrMoveWeights). The loop
    // breaks a turnaround off into a walk, and with this set the way back begins there
    // (CalculatePhase).
    // diveRecover: whether the search draws the dive recover turn. Its dive may come while
    // the run is still in its first phase, and with this set the way back begins on the
    // idle frame of its quickturn (CalculatePhase).
    BitfsDrMetrics(int64_t initialFrame, int quadrant, NormalSpecsDto normalSpecsDto, int minOscillationFrames, float targetNx, float targetNz, int platform = 84,
        bool runningLoop = false, bool diveRecover = false)
    {
        roughTargetAngleA = RoughTargetAngleA(quadrant);
        roughTargetAngleB = RoughTargetAngleB(quadrant);
        cornerSignX = CornerSignX(quadrant);
        cornerSignZ = CornerSignZ(quadrant);

        this->minOscillationFrames = minOscillationFrames;
        this->normalSpecsDto = normalSpecsDto;
        this->initialFrame = initialFrame;
        this->platform = platform;
        this->runningLoop = runningLoop;
        this->diveRecover = diveRecover;

        targetNormal = { targetNx, INFINITY, targetNz};
    }

    bool validation();
    bool execution();
    bool assertion();

private:
    int16_t roughTargetAngleA = -24576;
    int16_t roughTargetAngleB = 8192;
    int cornerSignX = -1;
    int cornerSignZ = 1;
    int minOscillationFrames = 15;
    NormalSpecsDto normalSpecsDto;
    int64_t initialFrame = 0;
    int platform = 84; // the pyramid's gObjectPool slot (BitFsObjects.hpp)
    bool runningLoop = false; // the search draws the running loop: a turnaround broken off into a walk begins the way back
    bool diveRecover = false; // the search draws the dive recover turn: its dive may come in the run's first phase, and its quickturn's idle frame begins the way back
    std::array<float, 3> targetNormal = { INFINITY, INFINITY, INFINITY };

    void SetStateVariables(MarioState* marioState, Object* pyramid);
    void CalculateOscillations(CustomScriptStatus lastFrameState, MarioState* marioState);
    bool Handover() const { return normalSpecsDto.handoverXzSum > normalSpecsDto.restXzSum + 0.005f; } // the old lineup: the initial phase runs the tilt up to handoverXzSum first
    bool RegimeAt(float xzSum, int oscillation) const { return xzSum > normalSpecsDto.startXzSum && oscillation >= normalSpecsDto.minOscillations; } // the regime: the tilt over startXzSum from the oscillation minOscillations on
    void CalculatePhase(CustomScriptStatus lastFrameState, MarioState* marioState, Object* pyramid);
    void CalculateARE(Object* pyramid);
};

using Alias_ScattershotThread_BitfsDr = ScattershotThread<BinaryStateBin<16>, Sm64Resource, BitfsDrMetrics, Scattershot_BitfsDr_Solution>;
using Alias_Scattershot_BitfsDr = Scattershot<BinaryStateBin<16>, Sm64Resource, BitfsDrMetrics, Scattershot_BitfsDr_Solution>;

class Scattershot_BitfsDr : public Alias_ScattershotThread_BitfsDr
{
public:
    // This search's moves; the draw walks a list in this order.
    enum class CustomMoves { NO_SCRIPT, PBD, RUN_DOWNHILL, RUN_DOWNHILL_MIN, REWIND, TURN_UPHILL, RUN_FORWARD, TURN_AROUND, QUICKTURN, FIRST_LEG, LEAD_RUN, PROBE_RUN, TARGET_CROSSING,
        RUN_UP_AXIS, FACE_DOWN_SLOPE, KEEP_FACING, RUNNING_LOOP, DIVE_RECOVER, PLAN_CROSSING };

    // How far from the pyramid's home the search lets Mario be, on each axis: the platform's
    // half-width plus what the tilt and a fall past the edge add.
    static constexpr float SearchHalfExtent = 500.0f;
    // The level's lava surface; the pyramid's low side dips into it as it tilts.
    static constexpr float LavaHeight = -3071.0f;

    // The first crossing's direction as its roughTargetAngle, the chord end the normal steps
    // toward after it and the end Mario came from: the leg's own direction, which the rest's
    // normal fixes (LegDirection), so the stage knows every pass's direction at its start.
    // CrossingAngle: the roughTargetAngle after the crossing that reached an oscillation, the
    // first's at the odd ones and the chord's other end at the even ones (the maintainer,
    // 2026-10-17: one direction per oscillation, every pass holding to it; ValidateState).
    static int16_t FirstCrossingAngle(float restNormalX, float restNormalZ, int quadrant);
    static int16_t CrossingAngle(int16_t firstCrossingAngle, int oscillation, int quadrant);

    // The roughTargetAngle after a crossing that runs toward the corner the squish edge is
    // at, for an oscillation corner and a squish edge (true: the edge runs along x, uscx;
    // false: along z, uscz). The final run goes from the oscillation corner along an edge of
    // the platform into a neighbouring corner, and the squish is off that corner's far edge.
    // So the squish edge's corner has the other sign on z for an x-aligned squish edge and
    // on x for a z-aligned one. A crossing's roughTargetAngle is the chord end Mario came
    // from, the end away from that corner. The oscillation stage calls a crossing that runs
    // toward the squish edge's corner "far" (the maintainer, 2026-11-24: the edge is one
    // setting, and the same stages serve either).
    static int16_t SquishCornerCrossingAngle(int quadrant, bool squishEdgeAlongX);

    // The frames the first oscillation has left from a state before its first crossing. The
    // leg runs against the rest's steeper axis (LegDirection), so that axis of the normal
    // steps toward flat by 0.01 on every frame, the leg's and the turnaround's too, until
    // Mario is back past the equilibrium point on it. A normal under minAxis on an axis is
    // refused (ValidateState), so the axis can take this many more steps: the rest of the
    // leg, the turnaround and the way back have to fit in them. A turnaround takes a frame
    // for every 3.3 of speed while Mario faces downhill, as he does on the first
    // oscillation, and the way back six frames or more (ROADMAP 4.28). The steps are counted
    // in the game's float arithmetic.
    static int FirstOscillationFramesLeft(float normalX, float normalZ, float restNormalX, float restNormalZ, float minAxis);

    // The floors' floor below the rest: the tilt (|nX| + |nZ|) no state after the leg's
    // first frame may fall below. It is the rest's own tilt less maxDropBelowRest, or
    // startXzSum where that is the lower of the two (the maintainer, 2026-12-01). The tilt
    // moves in steps of 0.02 from the rest's, so a drop between two steps, 0.05 or 0.07,
    // says plainly how many steps down are allowed, two or three.
    static float TiltFloor(float restXzSum, const NormalSpecsDto& specs);

    // Whether a state's tilt passes the stage's rule (ValidateState; NormalSpecsDto's
    // tiltRule). Under the floors there are three: once the tilt has been in the regime it
    // stays at or above startXzSum; it is never under TiltFloor; and below the regime, once
    // it has begun to rise, it is at most 0.02 under the highest tilt the lineage has had.
    // Under the window rule the state passes unless a frame of its oscillation broke the
    // rule, which the metric script carries (windowRuleBroken).
    static bool TiltPasses(const BitfsDrMetrics::CustomScriptStatus& state, float restXzSum, const NormalSpecsDto& specs);

    // Whether a crossing count is one a pass with this target makes (the maintainer's root
    // mixture, 2026-10-20): the target's parity, at or under it. A lineage ends at its first
    // crossing, so no block holds a crossing beyond its root's, and a pass's roots all have
    // the parity before the target's (the pass before's, or a rewind's aligned pools); a
    // count of the target's parity is therefore always a crossing made in this pass, from a
    // root at the target's oscillation less one or, filled in from an earlier aligned pool,
    // less three or five, which crosses once like the rest. The crossing rules judge these
    // crossings only: an input's crossings passed their own stage's rules, which may differ
    // (the maintainer, 2026-10-18).
    static bool PassCrossing(int oscillation, int targetOscillation);

    // A pass's solution is the crossing that reached its oscillation (IsSolution; the
    // maintainer, 2026-10-17). finalPass: this pass's solutions leave the stage, so that
    // crossing must have the regime's tilt (minXzSum), not only the oscillation count.
    // minFirstCrossingSpeed: Mario's forward speed
    // at the first crossing at least this (0: no floor), the speed the "gain speed each
    // crossing" rule ratchets up from.
    Scattershot_BitfsDr(Alias_Scattershot_BitfsDr& scattershot, int targetOscillation, NormalSpecsDto normalSpecsDto, int quadrant = 4, int platform = 84,
        bool finalPass = false, float minFirstCrossingSpeed = 0.0f, BitfsDrMoveWeights moves = BitfsDrMoveWeights())
        : Alias_ScattershotThread_BitfsDr(scattershot), _targetOscillation(targetOscillation), _normalSpecsDto(normalSpecsDto),
        _cornerSignX(BitfsDrMetrics::CornerSignX(quadrant)), _cornerSignZ(BitfsDrMetrics::CornerSignZ(quadrant)), _quadrant(quadrant), _platform(platform), _finalPass(finalPass),
        _minFirstCrossingSpeed(minFirstCrossingSpeed), _moves(moves) {}

    void SelectMovementOptions() override;
    bool ApplyMovement() override;
    BinaryStateBin<16> GetStateBin() override;
    bool ValidateState() override;
    float GetStateFitness() override;

    std::string GetCsvLabels() override;
    bool ForceAddToCsv() override;
    std::string GetCsvRow() override;
    bool IsSolution() override;
    Scattershot_BitfsDr_Solution GetSolutionState() override;

private:
    int _targetOscillation = -1;
    NormalSpecsDto _normalSpecsDto;
    int _cornerSignX = -1;
    int _cornerSignZ = 1;
    int _quadrant = 4;
    int _platform = 84;
    bool _finalPass = false;
    float _minFirstCrossingSpeed = 0.0f;
    BitfsDrMoveWeights _moves; // the swing's moves after a crossing, by weight

    Object* Pyramid();

    // The normal the pyramid tilts toward while Mario stands where he is, as
    // bhv_tilting_inverted_pyramid_loop computes it (tasfw-core/src/decomp/Pyramid.cpp): his
    // direction from the pyramid's home while he is on it, flat when he is not.
    static void PyramidGoal(const MarioState* marioState, const Object* pyramid, float& goalX, float& goalZ);

    // Whether the pyramid's next tilt will be a full step on both axes: the goal a full 0.01
    // from the normal on each axis, by approach_by_increment's own test (a step short of that
    // snaps the normal to the goal and changes the adjusted remainder error the search
    // conserves). With signs, the steps must also go the corner's way.
    static bool Steps(const MarioState* marioState, const Object* pyramid, int signX = 0, int signZ = 0);

    // One frame that keeps the pyramid stepping on both axes: the stick asked for, or the
    // nearest of a few variants of it (the yaw a step of 16 HAU at a time to either side, then
    // a released stick when that brakes) that does, each tried through the game and reverted
    // when it does not; false, with nothing written, when none does. Every frame the search
    // writes once Mario is on the pyramid goes through here, so a pellet never spends frames
    // on a path the conservation check rejects.
    bool StepFrame(int16_t intendedYaw, float intendedMag, uint16_t buttons = 0, Rotation bias = Rotation::NONE);
    bool StepInputs(Inputs inputs); // the same for a stick already chosen (the random inputs)

    bool Pbd();
    bool TurnUphill();
    bool RunForwardThenTurnAround();
    bool RunDownhillThenTurnUphill();
    bool TurnAroundThenRunDownhill();
    bool TurnAround();
    // The swing aimed at the crossing point the window asks for (the maintainer, 2026-10-21:
    // the path exists, as the third example shows, but a random draw seldom finds it, so a
    // move targets it). The point: for the crossing to come with the window's tilt and axis
    // difference, Mario must pass the point under the normal there, so the point is the
    // normal's spot on the platform (500 up, as the pyramid's goal is) with the tilt
    // TargetTiltAbove over the window's floor, within its ceiling, and the axis difference
    // TargetDiffAbove over the rule's, the larger component on the major axis, the one the
    // crossing's steps reduce. The move: uphill along the minor axis toward the center, the
    // run that leaves the normal behind on that axis (the example's eleven frames, 26 down
    // to 21, the lag its 27 at the crossing comes from; the search's own swings lack it),
    // until Mario is within TargetCenterBand of the center on that axis, the speed is down
    // to TargetTurnSpeed (the game turns around from 16 only) or TargetUphillFrames are
    // played (a fixed six to ten frames overshot the center from most of the run's frames,
    // and the crossings came early and slow: 8 hand-overs at 17.8 against 19 at 22.2 over
    // five seeds, 2026-10-21); then the turnaround with the stick at the point, and the run
    // back: at the point until Mario is past the point under the normal on the minor axis,
    // toward the chord end, then at the chord end, as the example curves (a run that aims at
    // the point to the end arrives before the normal does, where the point stands 4 above
    // the lava, and 65% of such runs died there on frames 10 to 14; the census of
    // 2026-10-21), TargetRunFrames at most. The move keeps what it played, as TurnAround
    // does, so the search goes on from wherever it got to (the turnaround not taken, the
    // stick must be held back from the facing; the walk lost; no crossing yet; a frame no
    // stick keeps the pyramid stepping on, 32% of the runs back in that census, where
    // another move's yaw may still find one). One case is refused whole, with nothing
    // kept: a turnaround that was not uphill throughout (ROADMAP 4.26). The stage's
    // validation refuses such a turnaround where a move ends in it, and this move plays
    // on past its own.
    static constexpr float TargetTiltAbove = 0.015f;
    static constexpr float TargetDiffAbove = 0.05f;
    static constexpr float TargetCenterBand = 60.0f;
    static constexpr float TargetTurnSpeed = 16.5f;
    static constexpr int TargetUphillFrames = 16;
    static constexpr int TargetRunFrames = 24;
    bool TargetCrossing();
    bool CrossingTarget(int16_t roughTargetAngle, const Object* pyramid, float& targetX, float& targetZ, int16_t& uphillYaw, bool& majorX) const; // the point (world), the uphill run's yaw and which axis is the major one, for the crossing heading to the chord end given; false without a window
    bool RunDownhill_1f(bool min = true);
    bool TurnUphill_1f();
    bool Quickturn();
    bool FirstLeg_1f();
    bool LeadRun_1f(bool toCorner = false); // toCorner: both leads outward, the lineup's run into the corner
    bool ProbeRun_1f(); // one frame downhill at the minimum angle from the facing: the frame the metric's probe plays from a crossing, so the search can make the run the probe measured (the maintainer, 2026-10-19)

    // The example movies' oscillation as one-frame moves (the maintainer, 2026-11-21; ROADMAP
    // 4.12). The speed at a crossing comes only from the frames after the turnaround, about
    // 1.5 for each frame Mario faces downhill, and the frame the crossing must come on is
    // set by the tilt. So the example runs out up the slope, which leaves the turnaround
    // less speed to take off; it ends the turnaround facing down the slope; and it keeps that
    // facing for a few frames before it turns toward the equilibrium point. The moves above
    // run out along the level, end the turnaround facing the chord's far end and turn toward
    // it at once, which brings the crossing early. The search draws these frame by frame.
    //
    // RunUpAxis_1f: a frame of the run out with the stick along one axis toward the
    // pyramid's center line (RunOutYaw). Along the axis and not straight uphill: straight
    // uphill also takes Mario toward the equilibrium point on the other axis, where he must
    // stay ahead of it for the pyramid to keep stepping.
    bool RunUpAxis_1f();
    // The axis of the run out for the oscillation that heads to the chord end
    // roughTargetAngle names, as the yaw up it: the axis whose tilt that oscillation
    // flattens, the minor one at its crossing (majorX: whether the other, major, axis is
    // x). False when the angle is not one of the corner's two chord ends.
    static bool RunOutYaw(int16_t roughTargetAngle, int quadrant, int16_t& yaw, bool& majorX);
    // FaceDownSlope_1f: the frame a turnaround stops on. Mario's facing is fixed while he
    // slows; on the frame he stops he starts walking where the stick points, and the stick
    // must be more than HeldBackAngle from his facing or the game cancels the turnaround.
    // The stick here is FaceDownSlopeMargin to FaceDownSlopeMargin + FaceDownSlopeSpread
    // past that angle, on the side of the facing the floor's downhill is on (103 to 125
    // degrees; the fourth example's turnarounds turn 107 to 125). After a run out up an
    // axis that is nearly straight down the other axis's slope.
    static constexpr int HeldBackAngle = 0x471C;       // analog_stick_held_back's threshold, 100 degrees
    static constexpr int FaceDownSlopeMargin = 0x200;  // 2.8 degrees past it
    static constexpr int FaceDownSlopeSpread = 0x1000; // and up to 22.5 more, drawn
    bool FaceDownSlope_1f();
    // KeepFacing_1f: a frame of the way back with the stick at the facing. The way back's
    // other moves turn Mario toward the chord's far end from their first frame; a few
    // frames of this first gain speed without closing on the equilibrium point.
    bool KeepFacing_1f();

    // The planned crossing (ROADMAP 4.45): the last frames of the first oscillation's way
    // back, chosen together. A crossing is the frame on which both axes of the normal step
    // the other way. For that, Mario has to be a full step short of the equilibrium point
    // on each axis on one frame and a full step past it on the next; a frame that leaves
    // him less than a step from it on either axis ends the lineage. So the stick of one
    // frame decides whether the next can cross at all, and the way back's one-frame moves,
    // which draw each frame by itself, reached a crossing from about 2 turnarounds in 100.
    // This move tries the sticks of up to PlanCrossingFrames frames in the game, each
    // turning Mario's facing by up to 2048 either way, and keeps the first run of frames
    // that ends on a crossing the pass counts (IsSolution). The order the sticks are tried
    // in is drawn, so two pellets from one state do not keep the same crossing. It is drawn
    // on the first oscillation's way back once both leads are within reach of that many
    // frames (CrossingInReach); from further out the one-frame moves run the way back.
    static constexpr int PlanCrossingFrames = 4; // three to spend the leads, and the frame the crossing is counted on
    static constexpr int PlanCrossingSticks = 9; // the facing turned by -2048 to 2048, in steps of 512
    bool PlanCrossing();
    bool PlanCrossingFrame(int framesLeft, int crossing); // one frame of it, and through itself the frames after: true when they end on a crossing past the count given
    // Whether both leads can be spent within so many frames, the last of them the one the
    // crossing is counted on. A frame spends at most a step of the normal and what Mario's
    // own movement adds to it.
    bool CrossingInReach(int frames);

    // The running loop (the maintainer, 2026-12-02): Mario reverses at the end of the run
    // out by running a loop, in the turnaround's place. A turnaround stops him, and the
    // way back begins at 8 of speed. The loop takes more frames, but he goes into it with
    // part of his speed and gains on most of its frames, since he faces downhill from
    // about its fifth frame on.
    //
    // The move, one draw for all of it:
    // - A climb: up to LoopMaxFastClimbFrames frames straight up the slope before the
    //   brake, and up to LoopMaxSlowClimbFrames after it at the speed the brake left,
    //   both counts drawn. The loop runs down the platform, so the higher it starts,
    //   the more of it fits. A climb frame is kept only while the pyramid goes on
    //   tilting the oscillation's way, which ends at the equilibrium point.
    // - The brake: LoopMinBrakeFrames to LoopMaxBrakeFrames frames of the turnaround,
    //   the count drawn. A walk that turns as far as the game lets it, 2048 a frame,
    //   runs a circle 5.1 times its speed in radius, and at the run out's 25 that is
    //   wider than the platform. The turnaround takes 4.9 a frame while Mario faces
    //   uphill. A brake frame that does not face uphill is refused, as the stage refuses
    //   a turnaround that is not uphill throughout (ROADMAP 4.26).
    // - The loop: the stick LoopStickAngle from the facing, which is not held back, so
    //   Mario walks, turning 2048 a frame. He turns to the side of the downhill that the
    //   way back's heading is on, through the downhill and on toward that heading, the
    //   one the way back's moves hold (DownhillBoundary).
    // - The cutoff: the loop ends when his facing is within a drawn angle of that
    //   heading, LoopCutoffMin to LoopCutoffMax. From there the way back's own moves go
    //   on. LoopCutoffMax is a quarter turn: under it the stick those moves hold is not
    //   held back from the facing, so they do not start a turnaround.
    //
    // The move is refused whole, with nothing kept, when a frame of the brake or the loop
    // does not keep the pyramid stepping, when Mario dies, leaves the pyramid or stops in
    // the brake, or when he already faces the heading's own side of the downhill. It
    // ends early, and keeps its frames, on a crossing.
    //
    // On the committed setup no hand-over came from a loop. A loop fits on the platform
    // only when it begins by about frame 17 of the oscillation, and it then ends seven
    // or more frames before the crossing is due. After a brake of three frames it is
    // also no faster than a turnaround. The config's weight is 0 (ROADMAP 4.38).
    static constexpr int LoopMaxFastClimbFrames = 4; // frames up the slope before the brake, at the run out's speed
    static constexpr int LoopMaxSlowClimbFrames = 6; // and after it, at the speed the brake left
    static constexpr int LoopMinBrakeFrames = 1;
    static constexpr int LoopMaxBrakeFrames = 3;
    static constexpr int LoopStickAngle = 0x2000; // 45 degrees: the facing follows the stick by 2048 a frame at most
    static constexpr int LoopCutoffMin = 0x800;   // one frame's turn: the last frames are the way back's moves', which read the floor a frame ahead
    static constexpr int LoopCutoffMax = 0x4000;
    static constexpr int LoopMaxFrames = 28;      // a whole turn is 32 frames; the loop is a half to three quarters of one
    bool RunningLoop();
    // Of the facings that still run downhill by the game's test, the one nearest the angle
    // given: a quarter turn from the floor's downhill angle, on that angle's side. The way
    // back holds it with the chord end as the angle, so that Mario gains the slope's speed
    // while he heads for that end.
    static int16_t DownhillBoundary(int16_t floorAngle, int16_t toward);

    // The dive recover turn (the maintainer, 2026-12-02): Mario reverses on the run out
    // with a pause-buffered dive recover up the slope and a quickturn, in the turnaround's
    // place. The dive adds 15 to his speed, and the rollout carries him about 300 units
    // to the platform's far side. There he stops at once, and leaves facing any way. He
    // is ready to run back about five frames sooner than a run and a turnaround leave him.
    //
    // The move, one draw for all of it:
    // - The turn uphill: up to DiveMaxUphillFrames frames with the stick up the slope,
    //   within DiveAimSpread of straight up, the count and the heading drawn. The dive
    //   goes where Mario faces. Only a dive within about 40 degrees of straight uphill
    //   lands on its own frame, which the pause buffer needs.
    // - The dive: B and START with the stick held, from DiveSpeed or more. The dive's
    //   frame pauses the game. The next three frames release B, unpause and return, and
    //   the level does not run on them (the ending's Dive has the same frames).
    // - The rollout: B on the slide's first frame, then the flight, with the stick held
    //   forward or 45 degrees toward straight uphill, drawn. With no stick the flight
    //   is longer.
    // - The stop: a frame with no stick on the landing stop, which takes the landing's
    //   speed.
    // - The quickturn: one frame of the smallest stick the game reads, which walks at
    //   under 1 of speed, then a frame with no stick, which is idle.
    // - The wait: up to DiveMaxWaitFrames more frames standing, drawn. The pyramid goes
    //   on tilting toward him.
    // - The leave: a full stick within DiveLeaveSpread of the floor's downhill, drawn.
    //   From idle the stick faces him where it points at once. He walks at 8, and the
    //   way back's moves go on from there.
    //
    // The move is refused whole, with nothing kept, when a frame of it does not keep the
    // pyramid stepping, when Mario dies, when the dive has not landed on its own frame,
    // or when the rollout has not landed after DiveMaxFlightFrames.
    //
    // While the rollout is above the pyramid's band the tilt falls by 0.02 a frame. How
    // long that is depends on the dive's speed: 4 to 7 frames from a dive at 29 to 30,
    // fewer from 31, where some rollouts keep the band. The run out's own moves lose
    // speed, so Mario dives that fast only where the probe's run (probeRun) has a weight
    // and he gains speed before the turn. Both tilt rules refuse a dip, so a turn that
    // dips passes only in a stage whose window floor (startXzSum) is under it. The
    // lineage wins most of the tilt back on the last frames before its crossing.
    // Measured on the committed setup with the floor at 0.5: such crossings are at 36
    // to 39, where a turnaround's are at 33 to 36. But the more tilt the flight lost,
    // the faster the crossing and the lower the normal's z at it: 0.43 to 0.51, where
    // the usual hand-overs have 0.518. The oscillation takes 43 to 50 frames against 34
    // to 42. The ending gets less from them than from the usual hand-overs. The
    // config's weight is 0 (ROADMAP 4.39).
    static constexpr float DiveSpeed = 29.0f;       // the game dives from a run at this speed or more
    static constexpr int DiveMaxUphillFrames = 8;   // a walk turns 2048 a frame: 90 degrees
    static constexpr int DiveAimSpread = 0x1000;    // 22.5 degrees either side of straight uphill
    static constexpr int DiveMaxFlightFrames = 8;   // the flights that land take 5 to 8
    static constexpr int DiveMaxWaitFrames = 10;
    static constexpr int DiveLeaveSpread = 0x5000;  // 112.5 degrees either side of the floor's downhill
    bool DiveRecoverTurn();
    bool Handover() const { return _normalSpecsDto.handoverXzSum > _normalSpecsDto.restXzSum + 0.005f; } // the old lineup (NormalSpecsDto::handoverXzSum)
    static void Leads(const MarioState* marioState, const Object* pyramid, int dirX, int dirZ, float& leadX, float& leadZ); // the goal past the normal in the directions given
    static void LegDirection(float restNormalX, float restNormalZ, int cornerSignX, int cornerSignZ, int& signX, int& signZ); // the leg's way along the chord: the far side of the corner on the rest's steeper axis
};
