#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>
#include <Scattershot.hpp>
#include <ScriptMath.hpp>
#include <BitFSPyramidOscillation.hpp>
#include <sm64/Camera.hpp>
#include <sm64/Types.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Trig.hpp>

// The ending of the squish-cancel setup (ROADMAP 4.11), one search from the oscillation
// stage's last crossing: the final run along the edge into the target corner, the approach
// (a dive recover steered inside the band where the pyramid is still Mario's platform, or a
// run braked to a stop), the leave over the squish edge, the far edge of that corner (a
// slow walk off, a run off parallel to the edge, a quickturn to idle, a C-up deceleration
// onto a NUT spot, a wait for the displacement), and the air after it (straining back over
// the platform, landing on the edge again, the whole fall strained up the rising edge to
// the catch). The squish spot is past that edge (the
// maintainer, 2026-10-06), the high side at the target's tilt, so the leave is a fall. It does
// not optimize any one of these: every option is a move the config weights, a solution
// records which ones it took, and the only judgment is the maintainer's two rules
// (2026-10-05, the target's frame corrected 2026-10-06). After the departure, the first
// frame at whose end the pyramid is not Mario's platform, a bully hacked next to Mario in
// its knockback action, the game played one frame, must leave Mario idle with the
// knockback's speed and well above the lava, the pyramid's normal the target's two floats
// exactly on that frame: the squish cancel. The hack is the metric script's probe, inside
// its sandbox (AGENTS.md, hard rule 1's exception).
//
// What the game makes of the fall (ROADMAP 4.11, 2026-10-10, read in the decompilation and
// measured on the maintainer's movies): Mario falls beside the squish edge, a few units
// outside it, while the untilting face sweeps outward 3 to 4 a frame; the squish is the
// frame whose new edge first covers his position at its start, with the top more than 78
// above him (so his floor is the lava) and the side face a ceiling within 150 of it. The
// cancel is in act_squished: the bully's push has set him 115 along their line and given
// him the bully's speed four times over, the airborne action cancels into the squish
// before any knockback step, and the squish, under a ceiling whose normal y is above
// -0.5, walks him 10 along the ceiling's horizontal normal in four ground quarter steps,
// one snapping him up onto the top where the push landed him, a later one stepping off
// it over 100 above the lava, which un-squishes him to idle with the speed intact. So
// the push lands him downhill along the edge, on the top where it stands over 100 and
// within 78 above him, a few units inside the edge: the metric's probe places the bully
// for exactly that, and the search's rules keep the states that can get there.
class BitfsScEndingArgs
{
public:
    int64_t initialFrame = 0; // the fixer's hand-over: the adjusted remainder error conserved is the one a frame after it, as the oscillation stage conserves it
    int oscQuadrant = 4;      // the corner the oscillations ran in, as the signs of nX, nZ (1 +x+z, 2 +x-z, 3 -x-z, 4 -x+z); the stage derives it from targetQuadrant and targetEdge
    int targetQuadrant = 1;   // the adjacent corner the final run goes toward, along the edge the two share
    int platform = 84;        // the pyramid's gObjectPool slot (BitFsObjects.hpp)
    // The normal the squish cancel needs, exact on the squish cancel frame, the one the probe
    // reads; or none (targetGiven false: the config without targetNx and targetNz), when the
    // error is conserved against the hand-over's own normal, the lattice the fixer set, and
    // a squish cancel at any normal on it counts, the solution recording which (the
    // maintainer, 2026-10-06: which normals the ending reaches, before one is chosen).
    bool targetGiven = true;
    float targetNx = 0;
    float targetNz = 0;
    // The squish edge: the side of the platform the squish spot is past, as the outward unit
    // vector along one axis (+x: squishEdgeX 1, squishEdgeZ 0). The config names it by the
    // axis the ledge runs along, targetEdge "x" or "z" (the maintainer's uscx and uscz), and
    // the stage derives the outward side from the target corner's sign on the other axis and
    // the oscillation corner as the one across the run's edge (the target corner's other
    // edge). A departure anywhere else is refused, and the piped-in solutions' last crossing
    // must run toward it.
    int squishEdgeX = 1;
    int squishEdgeZ = 0;
    // How far from the pyramid's home toward the edge the run follows Mario must stay, in
    // units along that direction: 0 keeps him on the edge's half of the platform, a
    // negative value lets him cross it. The first run (2026-10-06) spent blocks on lineages
    // that ran across the platform, with no squish cancel anywhere near them.
    float edgeSide = 0.0f;
    // The most a departed state may be moving off the squish edge, in units a frame (0 asks
    // none). The squish needs Mario on the lava just inside the edge, which recedes about 3 a
    // frame and widens as much as the tilt flattens over the fall, so his outward drift must
    // stay within a few units a frame: the maintainer's examples leave at 6.5 and 7.2. The
    // first run without a target left at 25 to 30 and landed 100 to 250 units out, 396,000
    // rows the probe could only knock about in the air (2026-10-06); air strain takes about
    // a unit a frame off, so a state past the cap is not coming back.
    float maxLeaveSpeed = 12.0f;

    // The squish probe.
    int bully = 27;                    // the bully's gObjectPool slot (BitFsObjects.hpp: the lowest of the level's four); -1 probes nothing, so no solution is ever found
    float bullySpeed = 100.0f;         // the knockback speed the hacked bully carries along the push: the knockback hands it to Mario about four times over (the maintainer's example at 50 left him at 206), which is what the test below reads
    int probeFrames = 1;               // frames played after the hack before the state is read
    int probeWindow = 10;              // frames after the departure in which the probe runs; a state past it is refused
    float squishMinSpeed = 50.0f;      // the squish cancel: Mario idle after the probe, at least this speed either way (the knockback can leave him moving backward),
    float squishMinClearance = 100.0f; // and at least this far above the lava

    // Whether the resource records Mario's contacts with the track platform: the corner
    // does when the platform is among its objects, under the symbol
    // "trackPlatformContactIndex" (BitfsCornerMem.hpp). The game keeps only what Mario
    // touches when a frame ends, so no record of it can be read there. The stage sets this
    // from the resource it runs on. Where it is true the probe reads the record after each
    // push it plays, so that a contact on the squish's own frame counts too. Where it is
    // false nothing reads the symbol, and a solution's trackPlatformContact is left unknown.
    //
    // The record is of Mario's own collision checks. The probe's bully makes checks of its
    // own, after Mario's update on the frame it is placed, and they are not recorded. With
    // probeFrames at 1 nothing the bully met can reach Mario. With more, a bully that met
    // the platform on one probe frame could push him differently on the next, with no
    // contact recorded.
    bool trackPlatformContacts = false;

    bool pauseBuffer = true; // the dive recover's pause between the dive and its rollout (PBDR): a dive that lands on its own frame needs it, since the rollout's B must be a press and the dive's B is still down

    // The moves' weights in the draw; 0 leaves an option out.
    double weightDive = 1;       // the dive recover
    double weightBrake = 1;      // holding back and releasing the stick
    double weightWalkOff = 1;    // a slow walk off the edge
    double weightParallel = 1;   // a run off along the edge: a full stick along it, held until Mario leaves the platform, six frames at most
    double weightQuickturn = 1;  // the one-frame walk out of a landing stop into idle
    double weightCUp = 1;        // the C-up NUT spot trick (the glossary): C-up and a walk that the first-person slowdown ends on a NUT spot at 1 of speed or under, kept where the fall from there has a catch
    double weightWait = 1;       // a neutral frame standing: the displacement alone (a NUT spot)
    double weightStrainBack = 1; // in the air after the departure, the stick back over the platform
    double weightAirDive = 1;    // in the air after the departure, falling: B, a dive that adds 15 to the forward speed along the facing (the maintainer's third example leaves at 8 and dives in the air to 22, 2026-10-21). The weight of the one-frame move, and of the dive in the fall's search: where a fall has catches with a dive and without, the dive is drawn weight / (1 + weight) of the time, and at 0 the search plays no dive
    double weightAirNutSpot = 0; // the landing on a NUT spot in the fall (ROADMAP 4.56; the glossary, "NUT spot" and "VSC"): the fall's search keeps a fall that lands on a NUT spot and goes on from it. The next frame drops Mario with his falling speed kept, and the landing's frame is one more on which the pyramid tilts toward him. Where a fall has catches with such a landing and without, one with it is drawn weight / (1 + weight) of the time. Off unless a config asks for it: at 0 the search keeps no landing, as it did until 2026-12-16
    double weightNutStop = 1;    // from a stop at the squish edge: a stop searched onto a NUT spot, where the next frame's carry takes him off with no step of his own, and the strain on the fall's first frame
    double weightNutLand = 1;    // in the air beside the squish edge: a frame over the platform within the band, or a touch down on a NUT spot, for the tilt those frames give
    double weightPunchCancel = 1; // from a landing stop or idle: the standing punch's first frame, then a stick at the facing, a walk that keeps the punch's 10 and runs off the edge (the maintainer, 2026-10-21)
    double weightFallToCatch = 1; // in the air after the departure: the whole fall as one move, to a catch drawn among the falls from there that end in one, which a search in the air model finds (the maintainer's fourth example moves 54 units up the edge in its six air frames, 2026-11-20; searched since 2026-11-30)
    double weightLeaveSlow = 1;   // from a stop within a walk's first frame of the squish edge: the stop's own frame where it still carries the landing's speed, then one frame of a walk off, the slowest that leaves the platform (the maintainer, 2026-11-22: the low-speed departure a hover needs, which a dive recover that lands close to the edge has in time)
    double weightDiveSlide = 1;   // the slide to the edge (the maintainer, 2026-11-24): a dive with no pause and no rollout, held on its slide until the slide carries Mario off the squish edge; the slide runs up the slope there and slows by itself, so it needs neither the dive recover's landing nor the brake's run of choices (ROADMAP 4.27)
    double weightBoost = 0;       // the boost (the maintainer, 2026-11-30): a dive recover taken early for its speed, landing well inside the platform; a stick on the landing stop's first frame is a run at the landing's speed, which on the tilted top is not pulled back to the walk's 32, so the run can be at the squish edge sooner and brake there. Off unless a config asks for it: on the committed setup it finds no squish cancel and takes two lineages in three from the other approaches (ROADMAP 4.33)
    double weightCrouchSlide = 1; // the crouch slide (the maintainer, 2026-11-30): Z on the boosted run, on the landing stop's first frame or on any frame after it; a slide like the dive's, which slows up the slope by itself and carries Mario off the squish edge (ROADMAP 4.33)
    double weightSecondDive = 1;  // the second dive recover (the maintainer, 2026-12-01): after a boost, on its landing stop's first frame or after frames of the boosted run, another dive recover with the pause buffer, this one to the landing zone at the squish edge and aimed further up the edge, where the edge will stand in the catch's window later on (ROADMAP 4.33)
    double weightRunOff = 1;      // the searched run off along the edge (the maintainer, 2026-12-01): from a run near the squish edge, up to two frames of the stick held back and then a full stick up the edge held until Mario leaves, each tried in the game, and one of the leaves at over 16 of speed whose fall has a catch ahead is kept (ROADMAP 4.34)
    double weightSnake = 0;       // the snake (the movement and its name are the maintainer's, 2026-12-14): on the run, a climb up the slope for a few frames and the turn back onto the downhill run, as one move. The climb gains height above the lava, so the downhill run after it is longer and Mario is faster where the approach begins. Off unless a config asks for it. At 1, runs from hand-overs at tilts of 0.6982 and 0.7132 took no longer and found as many squish cancels as without it, and about three times as many of their lineages had a climb of three frames or more; at 4 the runs at 0.7132 found fewer than half (ROADMAP 4.53)

    // The dive recover's steering in the air (the maintainer, 2026-10-21): each frame, the
    // sticks whose flight, held to its end, lands in reach of the squish edge are the
    // frame's range. This share of the recovers write the stick at whose landing the edge
    // will stand, when the catch comes, nearest a height drawn across the catch window
    // (since 2026-11-23; before, nearest a spot along the edge); the rest draw one at
    // random from the range.
    double landingTargeted = 0.5;
    // The band (the maintainer, 2026-10-21 and 2026-11-22). A rollout that stays within 4 of
    // the top keeps the pyramid Mario's platform, so it tilts toward him throughout. Above
    // that the pyramid tilts back toward flat, a step a frame on both axes, and the squish
    // cancel's side face needs that tilt. A rollout is flown in the band wherever a flight
    // keeps it. This is the share of dive recovers that must keep the band, from 0 to 1 (the
    // maintainer, 2026-12-15; a true or false from 2026-11-23 until then). Such a dive is
    // taken only where the air model finds a rollout that keeps the band on every frame and
    // lands in reach. That takes a fast dive up a steep top: from hand-overs at a tilt of
    // 0.665 no dive can, from the fourth example's at 0.705 some do (ROADMAP 4.11). Every
    // other dive is taken wherever a rollout lands in reach. At 1 every dive must keep the
    // band, as with true. At 0, the default, none must, as with false (the maintainer,
    // 2026-11-23: the dive recover's squish cancels are a kind of their own, and the search
    // is to cover every kind of squish cancel, not to make the most of one).
    double landingBand = 0;
};

class BitfsScEndingMetrics : public Script<Sm64Resource>
{
public:
    // SWING: the final run toward the target corner. DIVE: from the dive to its rollout's
    // landing, the flight over the platform included where it rises out of the band (the
    // maintainer, 2026-10-12; past the platform's edge it is a departure like any). BRAKE:
    // from the first braking frame; back to SWING if Mario accelerates again
    // (the oscillation stage's own turnarounds look like a brake until they do). EDGE: stopped
    // on the platform after an approach; back to SWING, with no approach, once Mario walks at
    // over the run off's 16 and is still gaining (the oscillation stage's dive recover turn
    // looks like the dive recover's approach until he does). AIR: from the departure on,
    // whatever Mario does.
    // The approach names how Mario came to the edge. A dive is the dive recover's when its
    // frame pressed the pause buffer's START or a rollout follows it. Without either it is
    // the slide to the edge's (DIVE_SLIDE): the dive is held on its slide, which stays in the
    // DIVE phase until it carries Mario off the edge (the maintainer, 2026-11-24).
    //
    // The boost (the maintainer, 2026-11-30): a dive recover that lands well inside the
    // platform, for its speed. Its landing is an EDGE frame like any landing. A stick on that
    // frame turns the stop into a run at the landing's speed, and the run is SWING again,
    // with no approach yet and `boosted` set; what the run then does names the approach. A
    // crouch slide, Z on a run, is BRAKE with its own approach, CROUCH_SLIDE.
    //
    // The run off (the maintainer, 2026-12-01): Mario leaves the platform running, at over 16
    // of speed on the frame before the departure. It is named at the departure, whatever the
    // approach was until then: a run that never braked, or one that braked for a frame or
    // two and ran on. Over 16 a side face cannot stop his fall (a faster fall bonks off it,
    // and a bonking Mario is invulnerable, so no bully knocks him back): he has to slow
    // down in the air first. A slower walk off the edge keeps the approach it had.
    enum class Phase { SWING, DIVE, BRAKE, EDGE, AIR };
    enum class Approach { NONE, DIVE_RECOVER, BRAKE, DIVE_SLIDE, CROUCH_SLIDE, RUN_OFF };
    static const char* PhaseName(Phase phase);          // the enumerator's name, what the CSV holds
    // The approach as the CSV holds it: the enumerator's name, and after a boost BOOST_
    // before it (BOOST_BRAKE, BOOST_CROUCH_SLIDE, BOOST_DIVE_RECOVER, which is the second
    // dive recover, BOOST_DIVE_SLIDE, BOOST_RUN_OFF), or BOOST alone while the boosted run
    // has no approach yet. The approach is carried to the squish cancel's row, so a run's
    // squish cancels can be told apart by it there (the maintainer, 2026-12-01).
    static const char* ApproachName(Approach approach, bool boosted);

    struct Fall; // what a search of a fall found: defined below, after FallSearch

    class CustomScriptStatus
    {
    public:
        bool initialized = false;
        int64_t frame = -1;
        float marioX = 0;
        float marioY = 0;
        float marioZ = 0;
        uint32_t marioAction = 0;
        float fSpd = 0;
        float ySpd = 0; // Mario's vertical speed at this frame's end
        int16_t faceYaw = 0;
        float pyraNormX = 0;
        float pyraNormY = 0;
        float pyraNormZ = 0;
        float xzSum = 0;
        bool onPlatform = false; // the pyramid is Mario's platform at this frame's end
        std::array<float, 3> adjustedRemainderError = { INFINITY, INFINITY, INFINITY };
        std::array<int, 3> incrementFrames = { -1, -1, -1 }; // 0.01 steps from the normal to the target on each axis, signed
        float targetNx = 0; // the normal the error and the steps are measured against: the config's, or without one the hand-over's, the frame after initialFrame
        float targetNz = 0;
        float edgeDistance = -1; // Mario's distance to the top's nearest outer edge (BRAKE and EDGE frames on the platform; -1 elsewhere)

        Phase phase = Phase::SWING;
        Approach approach = Approach::NONE;
        bool walkedFromStop = false; // this frame: walking out of a landing or braking stop at zero speed
        bool quickturn = false;      // such a walk went to idle on the next frame
        bool boosted = false;        // the run carries a dive recover's speed: a stick on the recover's landing stop's first frame, which still has the landing's speed, turned the stop into a run, a crouch slide or a turnaround at that speed

        // The departure: the first frame at whose end the pyramid is not Mario's platform.
        bool departed = false;
        int64_t departureFrame = -1;
        uint32_t leaveAction = 0;      // Mario on the frame before it
        float leaveSpeed = 0;
        int16_t leaveYaw = 0;
        bool leaveFirstPerson = false; // Mario left by the C-up NUT spot trick (the glossary): cUpNutFall on the departure frame
        // The C-up NUT spot trick (the glossary), told by the game's own state. On this frame
        // Mario's update found him in first person and off his floor. He came into the
        // frame walking or slowing down, at CUpNutSpeed or under. And the frame ended with
        // his vertical speed at CUpNutFallYSpeed, the proof that the fall's step ran on it.
        // With all of that the frame went from the walk to the slowdown, to idle and to
        // the fall, before any step of his on the ground. Where the fall's step left him
        // does not matter: in the air past the edge, in a hover over the top, or landed
        // back on the top. It stays true while that fall goes on, which is while his
        // vertical speed falls from frame to frame. So it is still true after a hover, and
        // after a landing back on a NUT spot, which drops him again on the next frame.
        bool cUpNutFall = false;
        // The next frame is the trick's fall, whatever is written on it. Mario walks or
        // slows down on the pyramid at CUpNutSpeed or under, the camera's C-up mode is on,
        // and the pyramid's next tilt carries him off the top, by the pyramid's model
        // (CUpNutNext). The fall is searched from this frame (fallNext), so that its first
        // frame, which the stick strains and B dives on, is found with the rest of it.
        bool cUpNutNext = false;
        float leaveEdgeDistance = -1;
        bool leaveAtSquishEdge = false; // the edge nearest him at the departure is the squish edge and he is past it
        int strainBackFrames = 0;      // frames after it with the pyramid his platform again while airborne
        int nutLandings = 0;           // landings on the platform after it
        // The ceiling stop (the glossary): in the air after the departure, a side face has
        // stopped his fall and set his speed to 0, on this frame or on one before it, and
        // his speed is still that 0. Read from the game's state: no speed along his facing
        // and none on either axis, which a stick leaves him with only when the frame
        // before already had under the air's drag of speed (CalculatePhase).
        bool ceilingStop = false;

        // The frame the fall is the next move from, and the only one. It is one of two
        // kinds. The first is a departure (the glossary, "Run off along the edge" and
        // "Leave along the edge"): a run off's, or a walk off that faces LeaveAlongFirst
        // or more from straight off the squish edge. It has to be a leave the stage keeps:
        // off the squish edge, and no faster off it than a leave may be (maxLeaveSpeed).
        // The second is the last frame on the platform before the C-up NUT spot trick's
        // fall (cUpNutNext). The fall's move has to be on (weightFallToCatch). Every
        // pellet that begins on such a frame asks for the falls it has, and so do the
        // moves that keep a leave only where its fall has a catch. So the script searches
        // them on that frame, once (SearchFall), and `fall` is what it found: the falls
        // that end in a catch, null where there is none. The framework keeps the status
        // of a block's frames for every pellet of a shot. So for the pellets that begin
        // on such a frame the search is made once a shot and not once a pellet. A frame a
        // pellet makes itself is a frame of that pellet alone, and is searched in it. On
        // every other frame `fall` is null and says nothing: the stage's fall move
        // searches those frames for itself, where it is drawn on one.
        bool fallNext = false;
        std::shared_ptr<const Fall> fall;

        // The slow leave from idle (the stage's LeaveSlow): on a frame that move is drawn
        // on from idle, the stick of the slowest one-frame walk off the squish edge, of
        // the sticks the move tries (SlowLeave). `slowLeaveTried` says the walks were
        // played on this frame, `slowLeaveFound` that one of them left the platform.
        //
        // Why this script plays them, not the move: from idle a walk faces where its
        // stick points, so the widest of these walks leave facing along the edge, and
        // such a departure has the fall next. This script would search the falls of every
        // one of them as the move tried it, and nobody asks for those falls: only the
        // slowest walk is kept. A frame this script plays itself is not read by it again,
        // so here a walk costs its one frame.
        bool slowLeaveTried = false;
        bool slowLeaveFound = false;
        int8_t slowLeaveX = 0; // the stick, as the controller's
        int8_t slowLeaveY = 0;

        // The catch (AIR, within the window): CatchPlacements on this frame, -2 where it was not
        // looked at (on the platform, past the window), -1 no squish next frame, 0 a pancake,
        // else the pushes that cancel it; and the squish probe, on the frames with one.
        int catchPlacements = -2;
        bool probed = false;
        bool squishCancel = false;
        int probeIndex = -1;     // the placement that succeeded, else the one whose knockback took (Mario's invincibility timer set), else the fastest
        float probeDx = 0;       // the bully's offset from Mario in that placement
        float probeDz = 0;
        uint32_t probeAction = 0; // Mario a frame after it
        float probeSpeed = 0;
        float probeHeight = 0;
        float probeNormalX = 0;   // the pyramid's normal on that frame
        float probeNormalZ = 0;
        bool probeTargetMet = false; // and whether it was the target's two floats
        int probeCollisions = 0;  // objects the game found overlapping Mario on that frame
        bool probeBullyHit = false; // the bully among them
        int16_t probeInvincTimer = 0; // Mario's invincibility timer after it: the knockback sets it
        int32_t probeTrackPlatformContact = -1; // the resource's record of Mario's last contact with the track platform after that frame, the squish's own (ProbeResult)
    };
    CustomScriptStatus CustomStatus = CustomScriptStatus();

    static constexpr float LavaHeight = -3071.0f; // the level's lava surface

    // The squish and its cancel in the decompilation's constants: a dynamic floor or ceiling
    // with the ceiling within SquishSpace of the floor sets INPUT_SQUISHED
    // (update_mario_geometry_inputs); find_floor takes a floor up to FloorReach above Mario,
    // so under the top by more than that his floor is the lava and the side face a ceiling;
    // the bully's push sets him PushPadding past the two hitbox radii
    // (push_mario_out_of_object); act_squished, under a ceiling whose normal y is above
    // SteepCeiling, walks him SquishWalk along its horizontal normal in four ground quarter
    // steps, and a quarter step over a floor more than LeaveGroundHeight below him leaves the
    // ground (perform_ground_quarter_step), the instant un-squish to idle with the
    // knockback's speed intact.
    static constexpr float SquishSpace = 150.0f;
    static constexpr float FloorReach = 78.0f;
    static constexpr float PushPadding = 5.0f;
    static constexpr float SteepCeiling = -0.5f;
    static constexpr float SquishWalk = 10.0f;
    static constexpr float LeaveGroundHeight = 100.0f;
    // The slack the catch and its window are judged with, so that the game's own rounding
    // (the face's vertices are shorts, truncated toward zero, and its normals come from
    // them) never refuses a cancel the game would make (the maintainer, 2026-10-11: compute
    // the bound and allow a little less), each the geometry's measured error against the
    // game and no more: the heights within 3 (a side's within 2.5), the edges within 1,
    // the side's normal within 0.003 (a slack of 0.01 on it let catches at -0.508 through,
    // 99 pancakes of a 50,000-shot run's 265 catches; the edges' 3 fired the probe a frame
    // early on 165 more).
    static constexpr float CatchSlack = 3.0f;
    static constexpr float DepthSlack = 1.0f;
    static constexpr float SteepSlack = 0.003f;
    // The speed over which a fall that a side face stops bonks off it, where a slower one
    // loses its speed (common_air_action_step). A leave from a run at over this speed is a
    // run off (Approach). And what the air's drag takes off Mario's speed in a frame
    // (update_air_without_turn).
    static constexpr float RunOffSpeed = 16.0f;
    static constexpr float AirDrag = 0.35f;
    // The most speed, either way, with which Mario may come onto a NUT spot for the C-up NUT
    // spot trick (the glossary). In first person a walk becomes the slowdown, which takes 1
    // off his speed and stops him where that leaves none (update_decelerating_speed:
    // approach_f32 to 0 by 1, then the test for 0). So a speed of exactly 1 stops him too:
    // the limit is part of the range. A stopped Mario who is off his floor falls on that
    // same frame. Over 1 he keeps some speed and takes his step on the ground first.
    static constexpr float CUpNutSpeed = 1.0f;
    // Mario's vertical speed at the end of the frame of the C-up NUT spot trick: the proof
    // that the trick worked, and what the maintainer looks for in memory to be sure of it
    // (2026-12-16). He comes into the frame from a walk, with no vertical speed. The fall's
    // first step runs on that same frame, and the game takes a fall's 4 off his vertical
    // speed after the step, wherever the step left him (perform_air_step: apply_gravity
    // after the quarter steps, also after one that lands). So the speed is -4 whether he
    // ends the frame in the air, in a hover, in a dive, or landed back on the top. A step
    // off the edge runs no step of a fall on its frame, and ends it at 0.
    static constexpr float CUpNutFallYSpeed = -4.0f;
    // The camera's movement flags the trick is told by (gCameraMovementFlags; the game's
    // camera.h). While the camera is zoomed out, which a C-down press does, a C-up press
    // only zooms it back in. Otherwise the press turns the C-up mode on, and Mario's update
    // on the next frame puts him in first person, in an action that allows it.
    static constexpr int16_t CamMoveZoomedOut = 0x0002; // CAM_MOVE_ZOOMED_OUT
    static constexpr int16_t CamMoveCUpMode = 0x2000;   // CAM_MOVE_C_UP_MODE
    // How far from straight off the squish edge a walk off faces, at the least, for its
    // departure to have the fall as its next move (CustomScriptStatus::fallNext): 45
    // degrees. A dive in the air needs a facing far from straight off: the dive adds 15 to
    // Mario's speed, and he then moves out of the sweep's reach in a frame unless most of
    // that speed goes along the edge, where the sideways strain of 10 can hold him beside
    // it. The stage's leave along the edge draws its stick from here on.
    static constexpr int LeaveAlongFirst = 8192;
    // The slow leave (the stage's LeaveSlow, and SlowLeave here). How far inside the squish
    // edge it is tried: a walk from a stop or from idle starts at the stick's magnitude, 8
    // at most, so its first frame reaches no further. And its sticks, in the order they are
    // tried: from straight off the squish edge to 60 degrees either side, at each magnitude
    // a walk can start at.
    static constexpr float LeaveSlowReach = 8.0f;
    static constexpr float LeaveSlowMagnitudes[7] = { 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f };
    static constexpr int LeaveSlowTurns[5] = { 0, 0x1555, -0x1555, 0x2AAA, -0x2AAA };
    static constexpr int LeaveSlowSticks = 35;
    static std::pair<int8_t, int8_t> LeaveSlowStick(int index, int16_t offEdgeYaw, int16_t cameraYaw)
    {
        return Inputs::GetClosestInputByYawHau(int16_t(offEdgeYaw + LeaveSlowTurns[index / 7]), LeaveSlowMagnitudes[index % 7], cameraYaw);
    }
    // The dive in the air: what B on a fall adds to Mario's speed along his facing, and the
    // most the dive may have (set_mario_action_airborne).
    static constexpr float AirDiveSpeed = 15.0f;
    static constexpr float AirDiveMaxSpeed = 48.0f;
    // The speed, either way, from which a dive is an attack on a bully Mario touches
    // (determine_interaction). The bully still pushes him out of itself, but his speed is
    // then set to 16 backward (interact_bully), not to the knockback's, and a squish he
    // leaves with that is no squish cancel. Under this speed the bully knocks a diving
    // Mario back as it does a falling one.
    static constexpr float DiveAttackSpeed = 26.0f;
    static bool Attacks(uint32_t action, float forwardVel) { return action == ACT_DIVE && !(std::fabs(forwardVel) < DiveAttackSpeed); }

    // The pyramid's top face as the game places it (bhv_tilting_inverted_pyramid_loop,
    // mtxf_align_terrain_normal with yaw 0; measured against the DLL's own find_floor and
    // find_ceil on the maintainer's movies, within a unit: ROADMAP 4.11, 2026-10-10). The
    // square (+-307, 307, +-307) of the object's frame, the apex at its origin; the frame's
    // up is the normalized normal, all three stored components (nX and nZ alone are not
    // the tilt), its left (uy, -ux, 0) / s with s the length of (ux, uy), its forward
    // (-ux uz, -uy uz, s^2) / s. The x-aligned edges lie at a constant z; the z-aligned ones
    // are skewed, their x moving with z. test_bitfs_ending_geometry.cpp pins it.
    class Face
    {
    public:
        static constexpr float HalfWidth = 307.0f; // the top's half-width, and its height in the frame
        static Face Of(float normalX, float normalY, float normalZ, float homeX, float homeY, float homeZ);
        static Face Of(const Object* pyramid);

        // A point's coordinate from the home along the outward unit of a side (outX, outZ:
        // one of them +-1, the other 0), and the coordinate that side's edge has there, at
        // the point's position along the edge: the point is outside the top by the difference.
        float Out(int outX, int outZ, float x, float z) const;
        float EdgeOut(int outX, int outZ, float x, float z) const;
        // The end of that edge toward the unit (alongX, alongZ) along it, as the coordinate
        // along it from the home.
        float CornerAlong(int outX, int outZ, float alongX, float alongZ) const;
        float TopHeight(float x, float z) const;                      // the top's plane at a point
        float SideHeight(int outX, int outZ, float x, float z) const; // the side's plane under that edge at a point
        float SideNormalY(int outX, int outZ) const;                  // that side's normal, its y
        void SideNormalDirection(int outX, int outZ, float& dirX, float& dirZ) const; // and the unit direction of its horizontal part
        float Rise(float dirX, float dirZ) const;                     // the top's rise per unit moved along a horizontal unit direction (negative downhill)

        float ux = 0, uy = 1, uz = 0, s = 1;
        float nx = 0, ny = 1, nz = 0; // the stored normal it was made from (the components the game steps by 0.01)
        float homeX = 0, homeY = 0, homeZ = 0;
    };
    // The face a frame on while the pyramid is not Mario's platform: each stored component
    // approaches flat by 0.01 (approach_by_increment).
    static Face NextFace(const Object* pyramid);
    static Face NextFace(const Face& face);
    // The frames after a face's own on which the side under an edge is still steep, the
    // pyramid stepping toward flat: the tilt a squish on that face had to spare. A squish
    // cancel with none came on the last frame the tilt allowed (ROADMAP 4.27).
    static int SteepFramesAfter(const Face& face, int outX, int outZ);
    // Whether the side under an edge can still be steep a number of frames on, when the
    // pyramid is Mario's platform on some of them (a hover, a landing) and not on the rest.
    // Across the edge the stored normal steps 0.01 toward flat on every frame, either way:
    // a Mario at the squish edge pulls it the way flat does. Along the edge and in its y it
    // steps toward flat on a frame off the platform, and on a platform frame away from flat
    // at the most, which keeps the side steeper: such a frame counts about 0.004 for the
    // side's normal y where a step across counts 0.01. So this is the steepest the side can
    // be after those frames, judged as the catch judges it (SteepCeiling, SteepSlack).
    static bool SideSteepAfter(const Face& face, int outX, int outZ, int steps, int platformSteps);

    // One game frame of Mario's air over the pyramid, in the game's own arithmetic, so that
    // a move can ask what a stick does without playing the frame (ROADMAP 4.11, 2026-10-21):
    // the pyramid's tilt step and the carry of a Mario on its platform, which the game gives
    // only to a Mario who was its platform on the frame before as well
    // (bhv_tilting_inverted_pyramid_loop); its top as the game loads it, the collision's
    // square A (307, 307, -306), B (-306, 307, 307), C (307, 307, 307), D (-306, 307, -306)
    // and the triangles A B C and A D B, each vertex transformed by the normal's matrix and
    // truncated to a short, the normals and origin offsets as read_surface_data makes them;
    // find_floor's tests on the truncated position, the lava where the top is not the floor;
    // its four sides, the apex with two of the top's corners each, which are ceilings over
    // a Mario under the top (find_ceil); then Mario's action with the stick: the dive from
    // a walk (20 up, 15 more speed, 48 at most), the slide's B press into the rollout (30
    // up), a frame of either in the air, or a frame of a fall, where B is the dive in the
    // air (15 more speed, the vertical speed kept) (update_air_without_turn, the four
    // quarter steps, gravity), and update_mario_platform's band of 4.
    //
    // Under the top a quarter step is not taken where a side face is within 160 over the
    // place it would take him to (perform_air_quarter_step): his height alone changes, and
    // a fall or a rollout loses its speed. So a falling Mario cannot move in under the
    // squish edge: the edge sweeps over him, and he stays there until a step takes him out
    // or the side squishes him. The squish is the game's test too (Pyramid::Squishes).
    // Until 2026-11-30 the model had no ceiling and let him move there (ROADMAP 4.27).
    //
    // The arithmetic is the decomp copies' float by float, in their order, and the project
    // builds with contraction off, so the result is the game's bit for bit: bitfs-turn
    // --test checks it against the game for 321 sticks at every dive recover frame of both
    // example movies and at every frame of the fourth example's fall (position, speed,
    // landing and platform the same) and of a fall that hovers, and
    // test_bitfs_ending_geometry.cpp pins frames of it without the game. Not modelled:
    // walls, the bonk of a dive or of a fall over 16 of speed at a side face (the frame it
    // happens on is the last the model has), the slide's own frames, the walk, the other
    // objects.
    class AirStep
    {
    public:
        struct Pyramid
        {
            struct Triangle
            {
                int16_t v[3][3] = {}; // the vertices, world coordinates truncated to shorts
                float nx = 0, ny = 1, nz = 0, originOffset = 0;
            };

            static Pyramid Of(const Object* pyramid);
            static Pyramid Of(float nx, float ny, float nz, float homeX, float homeY, float homeZ);
            Face ToFace() const { return Face::Of(nx, ny, nz, homeX, homeY, homeZ); }
            // The frame's tilt: the normal steps toward the goal Mario's position sets while he
            // is on the platform, toward flat else; the top is placed again; a Mario on the
            // platform is carried with it, his position updated in place, if he was on it at
            // the tilt before as well (marioOnPlatform).
            void Tilt(float& marioX, float& marioY, float& marioZ, bool onPlatform);
            // find_floor at a position: the top's height where the top is the floor there
            // (isTop), else the lava's. underTop: the position is under the top's square
            // with the top more than FloorReach above it, so the floor is the lava and a
            // side face may be a ceiling over it.
            float FindFloor(float x, float y, float z, bool& isTop) const;
            float FindFloor(float x, float y, float z, bool& isTop, bool& underTop) const;
            // The top's triangle that is the floor at a position, by find_floor's tests,
            // and its height there; null where the floor is the lava. A step on the
            // ground takes its length from the normal of the triangle Mario is on
            // (perform_ground_step).
            const Triangle* TopAt(float x, float y, float z, float& height) const;
            // find_ceil at a position: the height of the side face over it, NoCeiling where
            // there is none. The four sides are the apex with two of the top's corners
            // each, read as read_surface_data reads them and in the order the game keeps
            // its ceilings in.
            float FindCeil(float x, float y, float z) const;
            // Whether the game squishes a Mario at this position when its frame begins on
            // this pyramid (update_mario_geometry_inputs): a side face over him within
            // SquishSpace of his floor.
            bool Squishes(float x, float y, float z) const;
            // Whether this position is a NUT spot (the glossary): Mario is this pyramid's
            // platform here, and its next tilt, toward him, with the carry that goes with
            // it, leaves him with no floor within 100 under him as his update begins
            // (update_mario_geometry_inputs, INPUT_OFF_FLOOR). An action that cancels to a
            // fall then falls on that frame with no step of his own.
            bool NutSpot(float x, float y, float z) const;
            static constexpr float NoCeiling = 20000.0f; // the game's CELL_HEIGHT_LIMIT

            float homeX = 0, homeY = 0, homeZ = 0;
            float nx = 0, ny = 1, nz = 0; // the stored normal
            // Whether Mario was the pyramid's platform when it last tilted (the game's
            // oTiltingPyramidMarioOnPlatform). The game carries him with the tilt only then.
            // On the first frame he is its platform again after a frame off it (a hover, a
            // landing after a flight above the band) the pyramid tilts toward him and he
            // stays where he is. True, the value without a game to read it from, is a Mario
            // who has been on it.
            bool marioOnPlatform = true;
            float rows[3][3] = {};       // the transform's rows: left, up, forward
            Triangle top[2];
            int16_t corner[4][3] = {};   // the top's four corners and the apex, truncated to shorts:
            int16_t apex[3] = {};        // what the sides are made of

        private:
            void Place(); // the rows and the top from the normal
        };
        struct Mario
        {
            static Mario Of(const MarioState* marioState, const Object* pyramid);

            float x = 0, y = 0, z = 0;
            float vx = 0, vy = 0, vz = 0;
            float forwardVel = 0;
            int16_t yaw = 0;
            uint32_t action = 0;
            bool onPlatform = false; // the pyramid his platform at the frame's end (the band)
            float floorHeight = 0;
            bool floorIsTop = false; // his floor the pyramid's top
            bool landed = false;     // this frame's air step landed
            bool hitWall = false;    // this frame's air step was stopped under a side face (AIR_STEP_HIT_WALL)
        };
        // One frame: the pyramid's tilt, Mario's action with the stick (intendedYaw and
        // intendedMag as the game derives them from the stick, Inputs::GetIntendedYawMagFromInput;
        // a magnitude of 0 is a neutral stick), then the platform. False, nothing changed, when
        // the action is not one the model plays: a walk without the dive's B, a slide without B.
        static bool Frame(Mario& mario, Pyramid& pyramid, int16_t intendedYaw, float intendedMag, bool bPressed);
        // The same frame after the pyramid's tilt, for playing many sticks from one state. The
        // tilt does not depend on the stick, so it is done once (Pyramid::Tilt, which carries
        // Mario as well) and each stick is played from there on the tilted pyramid. False,
        // nothing changed, where Frame is.
        static bool FrameOnTilted(Mario& mario, const Pyramid& tilted, int16_t intendedYaw, float intendedMag, bool bPressed);

    private:
        // Whether the model plays Mario's action with these inputs.
        static bool Plays(const Mario& mario, float intendedMag, bool bPressed);
        // The decomp's helpers, as it writes them.
        static float ApproachByIncrement(float goal, float src, float inc);
        static float ApproachF32(float current, float target, float inc, float dec);
        static void Normalize(float v[3]);
        static void Cross(float dest[3], const float a[3], const float b[3]);
        static void LinearMul(const float rows[3][3], float dest[3], const float v[3]);
        static void UpdateAirWithoutTurn(Mario& mario, int16_t intendedYaw, float intendedMag);
        static bool PerformAirStep(Mario& mario, const Pyramid& pyramid);
    };

    // The pushes a bully's knockback can give Mario, by the decompilation (ROADMAP 4.30). A
    // push is the distance the knockback moves him. interact_bully knocks him back only when
    // the bully's centre is within the two hurtbox radii of his (detect_object_hurtbox_overlap:
    // the small bully's 63, Mario's none), and push_mario_out_of_object then sets him the two
    // hitbox radii and PushPadding from the bully's centre, 115, on the line from the bully
    // to him. So a push is over `shortest`, the difference of the two, 52, and at most
    // `longest`.
    struct PushRange
    {
        float shortest = 52.0f;
        float longest = 115.0f;
        static PushRange Of(float bullyHitboxRadius, float bullyHurtboxRadius, const Object* marioObj);
        // The same from the game's objects: the bully's radii from its slot in the object
        // pool, `bully`, when there is one; a small bully's 73 and 63 with no slot (-1).
        static PushRange Of(const Object* objectPool, int bully, const Object* marioObj);
    };
    // One push of the probe: its unit direction, how far it moves Mario (the bully stands
    // the rest of the range's longest push behind him, against the direction), the top's
    // height above the lava at the spot the push lands him on, and which of the PushCount
    // distances the push is, 0 the shortest (the solutions database numbers a push by it;
    // docs/solutions-database.md, "The table of pushes, and a squish cancel's pushes").
    struct Placement
    {
        float dirX = 0;
        float dirZ = 0;
        float push = 0;
        float spotHeight = 0;
        int step = 0;
    };
    // The pushes CatchPlacements offers (the maintainer, 2026-11-28 and 29: the shortest
    // push the game allows, and the least and the greatest angle at each distance).
    // PushCount distances, evenly from the shortest to the longest: the bully ReachMargin
    // inside its reach for the one, ReachMargin from Mario's centre for the other, where
    // the line from the bully to him is still the push's. Each in PushDirections
    // directions: the pushed spot in the middle of the strip inside the edge that the
    // squished walk can use, then StripInset inside either end of that strip, the least
    // and the greatest angle a push of that distance has, then StripInset outside either
    // end, since the edge the strip is measured from is good to a unit. Near the top's end
    // only the shallow end of the strip cancels the squish (16 of one run's 186 catch
    // frames, and on 2 of another's 91 a spot just outside it; ROADMAP 4.30).
    static constexpr int PushCount = 26;
    static constexpr int PushDirections = 5;
    static constexpr int MaxPlacements = PushCount * PushDirections;
    static constexpr float ReachMargin = 0.1f;
    static constexpr float StripInset = 0.5f;
    // The catch: whether the next frame's face, `next`, squishes Mario where he is (its edge
    // covering him, the top more than FloorReach above him, the side within SquishSpace of
    // the lava); -1 when it does not. When it does, the pushes that cancel the squish, by
    // the game's own steps, the shortest first: each lands him on the top where it stands
    // over LeaveGroundHeight and within FloorReach above him, short of the top's end,
    // downhill along the edge, and inside the edge within the squished walk's reach, so
    // that a quarter step snaps him up onto the top and a later one steps off it; and the
    // side must be steep. Their count: 0 is a squish no push cancels, a pancake. Every bound
    // carries its slack on the side that allows more (DepthSlack on the edge and on the
    // top's end, CatchSlack on the heights, SteepSlack on the side's normal), the catch's
    // own included.
    static int CatchPlacements(const Face& next, int outX, int outZ, float x, float y, float z, const PushRange& pushes, std::array<Placement, MaxPlacements>& placements);

    // Every fall a state has, searched in the air model (ROADMAP 4.27, 2026-11-30). What is
    // looked for is the catch: a state after which the pyramid, a frame on, squishes Mario
    // where some push can cancel it. The squish is the game's own test on the model's
    // pyramid (AirStep::Pyramid::Squishes), the pushes are CatchPlacements'. From a Mario
    // in the air after the departure, each of the sticks given is played on every frame,
    // in the model alone, and one state is kept for each cell of his place along the
    // squish edge and across it, his speed and his height. The catches among those states
    // are the falls this state has.
    //
    // Why a search: the stage's fall until then took, on each frame, the stick that left
    // him nearest the line beside the edge after that one frame. A stick along his facing
    // changes his speed, which moves him on every frame after, so that rule never slowed a
    // fast leave enough: of 39 fast leaves that had a squish cancel it found one from 8,
    // and of 57 dive recover leaves from 44, over a third of the edge the game allows.
    //
    // Most states have no catch ahead of them, and a search of those is all cost: of 375
    // departures sampled from a run, 25 had a squish cancel. So a state is kept only where
    // a catch can still come of it (CanCatch). That is judged frame by frame ahead, from
    // three things that do not depend on the stick. His height on a frame is the fall's
    // alone. The pyramid on a frame is known but for its hover frames, so each number of
    // those still to come is taken by itself. And how far the stick can still move him is
    // bounded. On some frame ahead all of this has to hold:
    // - The side under the squish edge is still steep.
    // - By then he can have been at the edge: beside it as the sweep comes, or stopped at
    //   it, since the game does not let him move in under it.
    // - Somewhere along the edge he can come to, the edge stands over 78 above him, so
    //   that the top is not his floor, and low enough for the side to squish him.
    // - A push fits: the edge runs on downhill from there for the shortest push at the
    //   least, and within the longest push it comes down to 78 above him while still over
    //   100 above the lava. Without that a squish is a pancake, which most are.
    // Each bound lets a little more through than the game does (BoundSlack, HoverSlack).
    // A state the next frame squishes is an end: a catch, or nothing.
    //
    // The dive in the air (ROADMAP 4.27, 2026-12-05). B on a frame of a fall is a dive: 15
    // more speed along Mario's facing, the fall's vertical speed kept, and the air's
    // controls as before. A search that is asked to plays every stick with B as well, on
    // every frame of a fall that has not dived, and the dive's frames after it. So the
    // dive's frame is searched as the sticks are, from the fall's first frame to its last,
    // and the sticks before and after the dive with it. Two of the game's rules bound a
    // dive's catches. A side face that stops a dive makes it a bonk, where it only takes a
    // fall's speed, so a diving Mario is never under the edge: he is beside it when the
    // sweep comes over him. And at DiveAttackSpeed or more the bully does not knock him
    // back, so a catch at that speed is no squish cancel and is not kept.
    //
    // The landing on a NUT spot (ROADMAP 4.56, 2026-12-16). A fall that lands back on the
    // top is over, with one exception: a landing on a NUT spot. The next frame's tilt
    // carries Mario off the top, the landing is cancelled to a fall before any step of
    // his, and the fall's own step runs on that frame from where the carry left him. The
    // game keeps his vertical speed through the landing (the glossary, "VSC"), so the fall
    // goes on at the speed it had, and the landing's frame is one more on which the
    // pyramid tilts toward him and not toward flat. A search that is asked to keeps such
    // a landing and plays every stick from it, a dive among them, as it plays a hover.
    // The pyramid carries him only where he was its platform at the tilt before as well,
    // so only a landing from a frame on the platform is looked at: from a hover, from
    // another such landing, or from the first frame of the C-up NUT spot trick's fall. A
    // landing anywhere else is the fall's end, as before. The hover frames a fall may have
    // are counted anew from such a landing (MaxHoverFrames has the same rule).
    //
    // The sticks aimed at a NUT spot. A NUT spot is a strip along the top's edge, a few
    // thousandths of a unit to a unit wide, and the sticks the search is given move Mario
    // by 5 or 10 units a frame: they land him on one only by chance. So where the search
    // keeps such landings it also works out sticks of its own, for every state of a fall
    // that the pyramid is the platform of (AimAtNutSpots). The places it aims at are the
    // whole units of the squish edge, every one a stick can take him to on that frame, so
    // that one fall can land at any of them: precision across the edge, variety along it.
    // In each unit it looks at the strip on four lines across the edge (StripsAt). For
    // each of the frame's four quarter steps it takes the part of a line's strip that a
    // stick can end that quarter step in, and solves for the stick that ends it in the
    // middle of that part. It then reads the controller's sticks around that one as the
    // game reads them, and plays those that are to land deepest inside a strip in the
    // model, as the search plays any stick. A stick is kept only where its frame lands
    // him on a NUT spot, so the aim has to be close and no more. One landing is kept for
    // a unit and a quarter step.
    //
    // A landing that follows another this way is a chain: his falling speed grows by 4 on
    // every frame of it, and he stays at the top's height. The frame after a landing on a
    // NUT spot begins with him carried off the top, beside it and under its height. The
    // game takes a floor up to 78 above him for his floor, so from there he lands again
    // on the first quarter step that ends over the top. For the first quarter step that
    // is the whole strip. For a later one it is only the strip's outermost part: the
    // quarter step before has to end beside the top still.
    //
    // A strip is not the same along a whole unit of the edge, which is why it is looked at
    // on four lines. The pyramid's next tilt is toward where Mario lands, and its normal's
    // y follows that place exactly. So the tilt, and with it how far it carries him,
    // changes with every landing: the strip's inner end was measured to move by 0.004 to
    // 0.2 for a unit along the edge. And the game's floor test after the carry is on whole
    // numbers. The carry moves him along the edge as well, 1 to 3 units, so the landings
    // of one unit are carried into two whole units, or into three, and the top's edge can
    // lie a unit further in or out in one of them than in the next: in that part of the
    // unit the strip can be a unit wider, or be there where the rest of the unit has
    // none. So the unit is split where the carry takes him onto a whole number, and the
    // lines are shared out among its parts. His height on the top is the game's too: one
    // height for each whole unit.
    //
    // The narrowest strips are the commonest. Where the carry across the edge is a hair
    // over a whole number, 3.004 say, the strip is that hair wide, 0.004, and it is there
    // along the whole edge.
    //
    // A search is set anew by every Start and keeps nothing of the one before. The catches
    // depend on what Start and Search are given and on nothing else.
    class FallSearch
    {
    public:
        static constexpr int MaxFrames = 12;
        static constexpr int MaxSticks = 64;
        // A stick as the game reads it: the intended yaw and magnitude, 0 a neutral stick.
        struct Stick
        {
            int16_t yaw = 0;
            float mag = 0;
        };
        // A fall that ends in a catch: how many frames it is, and Mario on its last frame,
        // the frame before the squish. `stopped`: the fall ends in a ceiling stop. A side
        // face stopped him at the squish edge and set his speed to 0, on the last frame or
        // on one before it, and his speed is still that 0 (AirStep has the rule; the
        // glossary, "Ceiling stop"). `diveFrame`: the frame of the fall, counted from 1, on
        // which B is pressed for the dive in the air; 0 for a fall that presses no B.
        struct Catch
        {
            int frames = 0;
            int parent = -1;   // the state before its last frame, and that frame's stick: for Sticks
            uint16_t stick = 0;
            float x = 0, y = 0, z = 0;
            float speed = 0;
            bool stopped = false;
            int diveFrame = 0;
        };

        // Sets the state the falls begin from: Mario, the pyramid, the squish edge's outward
        // side, the bully's pushes, the frames a fall may still take and the hover frames it
        // may still have. `diveFrom`: the first frame of the fall, counted from 1, on which
        // the search may press B for the dive in the air; 0 for a search with no dive. The
        // game reads a press, so after a frame with B down it is the second. Only a fall
        // dives (act_freefall), so from any other action the search has no dive.
        // `nutLandings`: the search keeps a landing on a NUT spot and goes on from it, and
        // aims sticks of its own at one. Only a fall lands that way, so from any other
        // action it keeps none. `cameraYaw` is the camera's yaw, which the controller's
        // stick is read under: an aimed stick has to be one the controller has. False when
        // no catch can come of that state, which most states are refused by before any
        // stick is played.
        bool Start(const AirStep::Mario& mario, const AirStep::Pyramid& pyramid, int outX, int outZ, const PushRange& pushes, int frames, int hoversLeft, int diveFrom = 0,
            bool nutLandings = false, int16_t cameraYaw = 0);
        // Plays the sticks from the state set and collects the catches.
        void Search(const Stick* sticks, int stickCount);
        // The catches, in the order the search found them.
        const std::vector<Catch>& Catches() const { return _catches; }
        // The sticks of a catch's fall, a frame each. An index under the count of sticks
        // Search was given is one of those. A higher one is a stick the search aimed at a
        // NUT spot: the first of them has that count as its index (AimedSticks).
        using Path = std::array<uint16_t, MaxFrames>;
        void Sticks(const Catch& found, Path& sticks) const;
        // A stick the search aimed at a NUT spot: as the game reads it, and the
        // controller's stick that is read so.
        struct Aimed
        {
            Stick stick;
            int8_t x = 0, y = 0;
        };
        // The aimed sticks of the states the search kept, in the order it kept them.
        const std::vector<Aimed>& AimedSticks() const { return _aimed; }
        // The frames of a catch's fall that end in a landing on a NUT spot, a bit for each,
        // the bit of the fall's first frame the lowest. The frame after such a frame is
        // the one that drops him. 0 for a fall with no such landing.
        uint32_t Landings(const Catch& found) const;
        // The states played on, for the cost, and whether a frame had more states than are
        // kept, so that some were left out.
        size_t StatesPlayed() const { return _played; }
        bool Overflowed() const { return _overflowed; }

    private:
        // The cells one state is kept for: along the edge, across it, speed and height.
        static constexpr float CellAlong = 1.0f;
        static constexpr float CellAcross = 0.5f;
        static constexpr float CellSpeed = 0.5f;
        static constexpr float CellHeight = 0.25f;
        // The most states kept on a frame and pyramids kept in a search: a bound on the
        // work, far over what a fall has.
        static constexpr size_t MaxStates = 60000;
        static constexpr size_t MaxPyramids = 512;
        // The aimed sticks. How many whole units of the edge either side of Mario's own a
        // frame's strips are looked at: over what any fall's speed and stick move him in a
        // frame. How many lines across the edge a unit's strips are looked at on. For how
        // many units a pyramid keeps what was found, half of them either side of the first
        // it was asked about. The most sticks one state can have. The most in a search: an aimed
        // stick's index is the stick's own type. How deep inside the edge a strip is
        // looked for, and the narrowest that is aimed at: a strip narrower than that is a
        // handful of the positions a float has there. How far short of a strip's inner end
        // a stick may be predicted to land and still be played: that end moves between two
        // lines. How far inside a line's part of the unit a stick is aimed at the least,
        // and the thinnest part a unit is split into. And how many of the controller's
        // sticks either side of the solved one are tried, on each of its axes, and how
        // many of them are played.
        static constexpr int AimSpan = 31;
        static constexpr int AimLines = 4;
        static constexpr int AimUnits = 128;
        static constexpr int MaxAims = 64;
        static constexpr size_t MaxAimed = 60000;
        static constexpr float AimDeepest = 2.0f;
        static constexpr float AimNarrowest = 0.0005f;
        static constexpr float AimSlack = 0.03f;
        static constexpr float AimInset = 0.02f;
        static constexpr float AimThinnest = 0.004f;
        static constexpr int AimReach = 3;
        static constexpr int AimPlays = 3;
        static constexpr int Faces = MaxFrames + 2;
        static constexpr int MaxHovers = 3;
        // The air's controls (update_air_without_turn): a full stick across Mario's facing
        // moves him 10 a frame, one along it changes his speed by 1.5, and the drag takes
        // 0.35 off it.
        static constexpr float SidewaysStrain = 10.0f;
        static constexpr float ForwardStrain = 1.5f;
        static constexpr float AirDrag = 0.35f;
        // What the bounds allow beyond the geometry: on every bound, and for each hover
        // frame still to come, which tilts the pyramid toward Mario and can carry him. And
        // the deepest inside the edge a pushed spot lies: the squished walk's strip.
        static constexpr float BoundSlack = 1.0f;
        static constexpr float HoverSlack = 4.0f;
        static constexpr float SpotDepth = 12.0f;

        struct State
        {
            float x, y, z, vy, speed;
            int32_t parent;
            uint16_t pyramid;
            uint16_t stick;    // the stick that led here: one of those Search was given, or an aimed one (Path)
            uint8_t hoversLeft;
            uint8_t diveFrame; // the frame of the fall on which he dived, counted from 1; 0 while he has not
            bool onPlatform;   // the pyramid his platform: in the air, a hover; or landed on a NUT spot
            bool stopped : 1;  // a side face stopped him and his speed is still the 0 it left him
            bool landed : 1;   // landed on a NUT spot: the next frame's tilt carries him off the top, and that frame is a fall's from there
        };
        // A stick aimed at a NUT spot from one state, and Mario as its frame leaves him:
        // landed on one.
        struct Aim
        {
            Aimed stick;
            AirStep::Mario landed;
        };
        // The NUT spots of one pyramid on one line across the squish edge: from `low` to
        // `high` across it, both ends NUT spots, and the top's height there at the most.
        // The line has none where `high` is not above `low`. The line stands for a part of
        // its unit, `from` to `to` along the edge as shares of the unit, and lies in the
        // middle of it.
        struct Strip
        {
            float low = 0, high = 0, height = 0;
            float from = 0, to = 0;
        };

        // The strips of one pyramid in one whole unit of the squish edge, a line each.
        // `asked`: the unit has been looked at. `any`: a line of it has a strip.
        struct Strips
        {
            std::array<Strip, AimLines> lines;
            bool asked = false, any = false;
        };
        // A height or a distance that is a plane over Mario's place: c + out * Out + along *
        // Along, his place taken from the pyramid's home across the squish edge and along
        // it. And how his movement changes it: by a unit moved along his facing, by a unit
        // across it, and the most the stick can change it either way in the frames it is
        // asked after.
        struct Line
        {
            float c = 0, out = 0, along = 0;
            float forward = 0, sideways = 0;
            float reach = 0;
            float At(float o, float a) const { return c + out * o + along * a; }
        };
        // The pyramid a number of tilts on, as the bounds need it.
        struct Ahead
        {
            Line edge;      // how far outside the squish edge he is, negative under the top; the reach of one frame fewer than the tilts
            Line hoverEdge; // the same with the reach of as many frames as tilts, and the top's
            Line hoverTop;  // height: for a hover, which is on the frame's own pyramid
            float edge0 = 0, edgeSlope = 0; // the edge's place across, by the place along it
            float rim0 = 0, rimSlope = 0;   // and its height
            float downhill = 1;     // the direction along the edge in which it falls, +1 or -1
            float lowEndAlong = 0;  // its low end, as a place along that direction
            float lowEnd = 0;       // and the height there
            float fall = 0;         // what its height loses a unit that way
            float across = 0;       // the top's slope across the edge, without its sign
            float sideSlope = 0;    // what the side under the edge loses a unit inward
            bool steep = false;     // the side is steep, as the catch judges it
        };
        // The tilts to come of one pyramid with a number of hover frames among them: the
        // first is off the platform, the hover tilts follow it, and the rest are off again.
        // The order of the tilts changes the pyramid by rounding alone.
        struct Chain
        {
            bool made = false;
            std::array<Ahead, Faces> ahead;
            float carryOut = 0, carryAlong = 0, carryUp = 0; // what the hover frames' carry moves him at the most
            int lastSteep = 0; // the most tilts on at which the side is steep
        };
        // A pyramid the search has come to.
        struct Tilted
        {
            AirStep::Pyramid pyramid;
            Face face;
            int next = -1; // the pyramid a frame on with Mario off the platform
            int strips = -1;   // where its units' strips begin among those kept, once one has been asked for
            int firstUnit = 0; // the first whole unit of the edge they are kept for
            std::array<Chain, MaxHovers + 1> chains;
        };

        // The index of a pyramid among those kept, kept now if it is new; -1 when no more are kept.
        int IndexOf(const AirStep::Pyramid& pyramid);
        // The pyramid a frame on from one kept, Mario off the platform; -1 when no more are kept.
        int NextOf(int pyramid);
        const Chain& ChainOf(int pyramid, int hovers);
        static float Spread(float forward, float sideways, int frames);
        // Whether a catch can still come of a state in the frames left. For a state that has
        // not dived, a dive ahead may be asked about as well: `diveFrames` has a bit for each
        // of the frames left on which a dive may begin, the bit of the next frame the
        // second, and with `mayNot` false the fall with no dive is not asked about. With no
        // bit set he does not dive.
        bool CanCatch(const State& state, int framesLeft, uint32_t diveFrames = 0, bool mayNot = true);
        // Whether a catch can come of a dive that begins on the frame `diveAt` of the frames
        // left, counted from 1, from a state that has not dived: only where the stick can
        // bring the dive's speed under DiveAttackSpeed by the last frame. For a dive on the
        // next frame the bounds are those of the same state at the dive's speed.
        bool DiveCanCatch(const State& state, int framesLeft, int diveAt = 1);
        // Whether some push may fit a Mario squished here: the bounds' rule on the edge's
        // height, at his own place. It spares the pushes' full test where none can.
        bool MayPlace(const Ahead& next, float x, float y, float z) const;
        // The strips of a pyramid kept in one whole unit of the squish edge, a unit of the
        // level's coordinate along it. They are looked at when first asked for, and kept
        // from then on for the units near the first one the pyramid was asked about: the
        // states of one frame are near one another. Good until the next call.
        const Strips& StripsAt(int pyramid, int unit);

        // Those strips, looked at: the top's edge in the unit by the game's own floor test,
        // where in the unit the carry takes a Mario who lands onto a whole number along
        // the edge, and then on each line how far inside the edge he is still carried off
        // the top by the next tilt (Pyramid::NutSpot).
        Strips FindStrips(int pyramid, int unit) const;
        // The sticks that land a falling Mario on a NUT spot on this frame, from where the
        // frame's tilt left him, on the frame's pyramid: how many, 0 where no stick does.
        // Each is one of the controller's sticks, played in the model.
        int AimAtNutSpots(const AirStep::Mario& from, int tilted, std::array<Aim, MaxAims>& aims);

        std::array<std::vector<State>, MaxFrames + 1> _levels;
        std::vector<Tilted> _pyramids;
        std::vector<uint64_t> _seen; // the cells taken on the frame being played, an open table
        std::vector<Catch> _catches;
        std::vector<Aimed> _aimed;   // the aimed sticks of the states kept
        std::vector<Strips> _strips; // the strips kept: AimUnits units for each pyramid asked about
        Strips _far;                 // those of a unit too far from the pyramid's first to be kept
        int _stickCount = 0;       // the sticks Search was given: an aimed stick's index begins there
        int16_t _cameraYaw = 0;
        float _homeAlong = 0;      // the pyramid's home in the level's coordinate along the squish edge
        size_t _played = 0;
        bool _overflowed = false;
        PushRange _pushes;
        int _outX = 0, _outZ = 1;
        int _frames = 0;
        // The frames of the fall on which the search presses B for the dive, a bit for each,
        // the bit of frame 1 the second: those on which a dive can still end in a catch, as
        // the bounds judge it from the state the falls begin from. 0: no dive is played,
        // and the search is the one of a fall alone.
        uint32_t _diveFrames = 0;
        bool _nutLandings = false; // a landing on a NUT spot is kept and played on from
        uint32_t _action = 0;
        int16_t _yaw = 0;
        float _rootX = 0, _rootY = 0, _rootZ = 0; // where the falls begin: the Mario a hover's tilt is taken toward
        float _homeX = 0, _homeZ = 0;
        float _alongX = 0, _alongZ = 0;
        float _facingOut = 0, _facingAlong = 0, _sideOut = 0, _sideAlong = 0;
    };

    // The fall's sticks (SearchFall): this many directions from Mario's facing, evenly
    // spaced and turned together by an angle taken from where the fall begins (FallTurn),
    // at each of the magnitudes, and neutral; each is played in the air model on every
    // frame of the search. On these the fall's move found a squish cancel from each of 67
    // departures that have one by a full enumeration, over the stretch of the edge the
    // enumeration has; a scratch build on 8 directions and cells of 2 units missed 6 of 38
    // (ROADMAP 4.27).
    static constexpr int FallYaws = 16;
    static constexpr float FallMagnitudes[2] = { 32.0f, 16.0f };
    static constexpr int FallStickCount = 1 + FallYaws * 2;
    // The cells a fall's catch is drawn over, evenly: this many units along the squish edge
    // and this much of speed, the two things the falls of one departure differ in most.
    static constexpr float FallDrawAlong = 2.0f;
    static constexpr float FallDrawSpeed = 1.0f;
    // The most hover frames a fall has: frames in the air with the pyramid Mario's platform
    // again, on which the tilt along the edge steps away from flat instead of toward it and
    // the side under the squish edge stays steep for about 0.4 of a frame longer. A fall's
    // search allows this many, less those the fall has had, and so does the stage's rule
    // for falls that cannot be squished in time (Scattershot_BitfsScEnding::FallInTime).
    // Measured 2026-11-24 with the fall's move seeking up to four: 22,415 and 19,241 states
    // of two runs had three and none had four; of 28,674 squish cancels none had more than
    // two (ROADMAP 4.27).
    static constexpr int MaxHoverFrames = 3;

    // The falls one frame has, as a search of them found them (FallSearch) and as the
    // stage's fall move draws from them (Scattershot_BitfsScEnding::FallToCatch): those
    // that end in a catch, each with the controller's stick for every frame of it. They
    // are in the draw's order: by the frames the fall lands on a NUT spot on, the falls
    // with no such landing first, then by the frame the fall dives on, the falls with no
    // dive first, then by where along the squish edge the fall ends, then by Mario's speed
    // there, so that each of these is a run of catches within the one before.
    struct Fall
    {
        struct Catch
        {
            int frames = 0;    // how many frames the fall is
            uint32_t landings = 0; // the frames of it that end in a landing on a NUT spot, a bit for each, the bit of the first frame the lowest (FallSearch::Landings); 0 for a fall with none
            int diveFrame = 0; // the frame of it, counted from 1, on which B is pressed for the dive in the air; 0 for a fall that presses no B
            int place = 0;     // where along the squish edge it ends, in steps of FallDrawAlong
            int speed = 0;     // Mario's speed there, in steps of FallDrawSpeed
            uint32_t path = 0; // its sticks: which of `paths`
        };
        std::vector<Catch> catches;
        // The catches' sticks: each frame's stick, an index into `inputs`. They are kept apart
        // from the catches. The fall's move reads through a fall's catches each time it draws
        // one, thousands of them, and plays the sticks of the one it drew. A catch is 24 bytes
        // without its sticks, and they are 24 more.
        std::vector<FallSearch::Path> paths;
        std::vector<std::pair<int8_t, int8_t>> inputs; // the controller's sticks: those searched on every frame, then those the search aimed at a NUT spot
    };
    // The falls from the frame the game is on that end in a catch, searched in the air
    // model on the fall's sticks; null where there is none, which for most frames is known
    // before any stick is played (FallSearch::Start). `state` is that frame's status,
    // `pushes` the bully's (PushRange::Of), `cameraYaw` the camera's yaw, which the
    // controller's sticks are read under, and `bDown` whether B was down on the frame
    // before: the game reads a press, so the dive in the air then begins a frame later.
    // The fall may take what is left of the probe's window, and have the hover frames it
    // has not had yet; after a landing on a NUT spot that count begins again. It dives
    // only from a fall, and only with the dive's weight above 0. And it keeps a landing
    // on a NUT spot only from a fall, and only with that landing's weight above 0
    // (weightAirNutSpot).
    //
    // On the last frame before the C-up NUT spot trick's fall (the status's cUpNutNext)
    // the falls begin with the next frame, which is the trick's. Mario is taken as the
    // trick leaves him, falling with no speed, on the pyramid as it is now: the search
    // plays the next tilt, which carries him off the top, and that frame's stick and B
    // with it. Such a fall has the whole of the probe's window, and every hover frame.
    //
    // The answer depends on the frame's state and on nothing else. The sticks' turn comes
    // from Mario's place there (FallTurn), not from a draw, so every search of one frame is
    // the same search: the metric script can make it once for every pellet that begins on
    // that frame (execution), and the stage's fall move finds the same falls where it
    // searches a frame for itself.
    static std::shared_ptr<const Fall> SearchFall(const BitfsScEndingArgs& args, const CustomScriptStatus& state, const MarioState* marioState,
        const Object* pyramid, const PushRange& pushes, int16_t cameraYaw, bool bDown);

    // The corner a quadrant names, as the signs of the normal's x and z there (the
    // convention of BitfsDrMetrics), and the direction of the run from the oscillation
    // corner to the target corner along the edge they share.
    static int CornerSignX(int quadrant) { return quadrant < 3 ? 1 : -1; }
    static int CornerSignZ(int quadrant) { return quadrant == 1 || quadrant == 4 ? 1 : -1; }
    static int16_t RoughTargetAngle(int oscQuadrant, int targetQuadrant);

    BitfsScEndingMetrics() = default;
    BitfsScEndingMetrics(const BitfsScEndingArgs& args);

    bool validation();
    bool execution();
    bool assertion();

protected:
    // The probe's step for one placement, reachable from the export's metric script
    // (BitfsScEndingPushes), which plays every placement where the probe stops at the first
    // that cancels the squish (docs/solutions-database.md, "The bully pushes are stored").
    // ProbeOnce writes the bully offset from Mario and moving along pushYaw, plays
    // probeFrames neutral frames and reads Mario: the one write into game memory the
    // framework allows (AGENTS.md, hard rule 1), inside a sandbox that the caller begins with
    // a save of this frame, followed by written frame advances and reads only, never a load,
    // a save or a child, so no savestate carries it and the sandbox's revert loads the clean
    // save. Cancels is the probe's test of the result: the squish cancel.
    struct ProbeResult
    {
        uint32_t action = 0;
        float speed = 0;
        float height = 0;
        int collisions = 0;
        bool bullyHit = false;
        int16_t invincTimer = 0;
        float normalX = 0;
        float normalZ = 0;
        int16_t faceYaw = 0; // Mario's facing: the knockback sets it from the line between him and the bully
        // The resource's record of Mario's last contact with the track platform, read after
        // the probe's frames: the platform's index at that contact, -1 for none. So a contact
        // on the squish's own frame, which no frame of the solution's inputs plays, is in it.
        // -1 as well where the resource keeps no record (BitfsScEndingArgs,
        // trackPlatformContacts).
        int32_t trackPlatformContact = -1;
    };
    ProbeResult ProbeOnce(MarioState* marioState, Object* bully, float offsetX, float offsetZ, int16_t pushYaw);
    bool Cancels(const ProbeResult& result) const;

private:
    BitfsScEndingArgs _args;
    int16_t _roughTargetAngle = 0;
    float _edgeX = 1.0f; // unit vector along the edge, in the run's direction
    float _edgeZ = 0.0f;
    float _outX = 0.0f;  // unit vector off the edge, away from the platform
    float _outZ = 1.0f;
    float _squishOutX = 1.0f;   // unit vector off the squish edge, away from the platform
    float _squishOutZ = 0.0f;
    float _squishAlongX = 0.0f; // unit vector along the squish edge (either way; the probe takes its lower end)
    float _squishAlongZ = 1.0f;

    // The decomp's object_constants.h: the bully's oAction values (bhv_bully_loop).
    static constexpr int32_t BullyActKnockback = 2;

    Object* Pyramid();
    void SetStateVariables(MarioState* marioState, Object* pyramid);
    void CalculateARE(Object* pyramid, float targetNx, float targetNz);
    void CalculatePhase(const CustomScriptStatus& lastFrameState, MarioState* marioState, Object* pyramid);
    // The approach a dive names on the frame it begins: the dive recover's when the frame
    // just played pressed START, the pause buffer's, or Mario is already in a rollout; the
    // slide to the edge's otherwise.
    Approach DiveApproach(uint32_t action);
    // Mario's distance inside the top's nearest outer edge, by the face (negative outside it).
    float EdgeDistance(const MarioState* marioState, const Object* pyramid);
    // At a departure: whether the outer edge nearest Mario is the squish edge and he is on
    // it or past it, by the face.
    bool OverSquishEdge(const MarioState* marioState, const Object* pyramid);
    // Whether the next frame is the C-up NUT spot trick's fall (CustomScriptStatus,
    // cUpNutNext): Mario walks or slows down on the pyramid at CUpNutSpeed or under, the
    // camera's C-up mode is on, and the pyramid's next tilt, played in its model, carries
    // him off the top with his floor over 100 below him.
    bool CUpNutNext(const MarioState* marioState, const Object* pyramid);
    // The slow leave from idle: where the stage's LeaveSlow is drawn from idle, each of
    // its sticks played for a frame and reverted, and the slowest walk that leaves the
    // platform kept in the status (slowLeaveTried has why it is done here).
    void SlowLeave(MarioState* marioState, const Object* pyramid);

    // The squish probe: on a frame the next frame's face squishes Mario on, a bully hacked
    // next to him in its knockback action and the game played probeFrames, in a sandbox that
    // is reverted, for each placement that can cancel it (CatchPlacements), until one does.
    // The hack is the one write into game memory the framework allows (AGENTS.md, hard rule
    // 1): made after a save of this frame, by ProbeOnce, under its rules.
    void Probe(MarioState* marioState, Object* pyramid);

    // The angle a fall's sticks are turned by, taken from where the fall begins: the bits
    // of Mario's place, mixed. Two departures seldom play the same sticks, so that no
    // place is left out for lying between two sticks, and every search of one frame's
    // fall plays the same ones (SearchFall). Until 2026-12-06 the angle was drawn for each
    // fall, and a shot's pellets searched the fall of their one departure again for each.
    static int FallTurn(const AirStep::Mario& mario);
    // The fall's sticks from a facing, as the game reads them under a camera's yaw and as
    // the inputs that give them: neutral, and FallYaws directions at each of
    // FallMagnitudes, turned together by `turn`. Two directions that come to the same
    // input count once. Their count.
    static int FallSticks(int16_t facing, int turn, int16_t cameraYaw, std::array<FallSearch::Stick, FallStickCount>& sticks, std::array<std::pair<int8_t, int8_t>, FallStickCount>& inputs);
};

class BitfsScEndingSolution
{
public:
    float fSpd = 0;
    float pyraNormX = 0;
    float pyraNormY = 0;
    float pyraNormZ = 0;
    float xzSum = 0;
    int approach = 0;          // BitfsScEndingMetrics::Approach
    int boosted = 0;           // the approach came after a boost: a dive recover's speed carried into the run
    uint32_t leaveAction = 0;
    float leaveSpeed = 0;
    int16_t leaveYaw = 0;
    int leaveFirstPerson = 0;  // he left by the C-up NUT spot trick (the glossary), 1 or 0
    int quickturn = 0;
    float leaveEdgeDistance = -1;
    int strainBackFrames = 0;
    int nutLandings = 0;
    int64_t departureFrame = -1;
    int64_t squishFrame = -1;  // the frame the probe succeeded from
    int probeIndex = -1;
    float probeDx = 0;
    float probeDz = 0;
    float probeSpeed = 0;
    float probeHeight = 0;
    float probeNormalX = 0;    // the normal on the squish cancel frame
    float probeNormalZ = 0;
    // Mario on the frame the probe succeeded from, the frame before the squish: what a run's
    // squish cancels cover is read from these (scripts/ending_coverage.py). His position,
    // facing and vertical speed as the game has them, and the same in the squish edge's own
    // terms, which mean the same on every corner and edge.
    float marioX = 0;
    float marioY = 0;
    float marioZ = 0;
    int16_t faceYaw = 0;
    float ySpeed = 0;
    uint32_t squishAction = 0; // his action on that frame, as leaveAction is his action before the departure
    // His velocity over the ground on that frame (MarioXzVelocity.hpp; the maintainer,
    // 2026-12-07): its x and z as the game has them, then its speed and its direction. In a
    // fall the strain moves him sideways, so this is where he goes, which his forward speed
    // and facing do not say.
    float xSpeed = 0;
    float zSpeed = 0;
    float xzSpeed = 0;
    int16_t xzYaw = 0;
    float edgeAlong = 0;       // along the squish edge from the pyramid's home, positive away from the target corner
    float edgeOutside = 0;     // past the squish edge as it stands on that frame, by the face
    float heightAboveLava = 0;
    int16_t edgeFacing = 0;    // his facing from straight off the squish edge, positive turned away from the target corner
    int framesToSpare = 0;     // the frames after the squish's own on which the side would still have been steep: 0 is a squish cancel on the last frame the tilt allowed
    int ceilingStop = 0;       // his fall ended in a ceiling stop: a side face stopped him at the squish edge and he has no speed on this frame (the glossary)
    // The track platform (BitFsObjects.hpp; the maintainer, 2026-12-06). Its index on this
    // frame: how many times it has updated since its last frame at rest, 0 for one that has
    // not started; -1 where the resource has no track platform, a corner without it among
    // its objects. And whether Mario touched it, 1 or 0: whether one of his collision checks
    // found one of its triangles with the platform's index at BitFsTrackPlatformContactFrom
    // or more, so that standing on it to start it does not count. That covers every frame
    // the resource played up to this one, and the squish's own frame, the next, under the
    // push the probe found. The pipeline then plays the squish's frame under every other
    // push that cancels it, and sets this to 1 where one of those touches the platform
    // (Stages.cpp, WorkOutPushes). -1 where the resource keeps no record of his contacts
    // (BitfsScEndingArgs, trackPlatformContacts).
    int trackPlatformIndex = -1;
    int trackPlatformContact = -1;
};

using Alias_ScattershotThread_BitfsScEnding = ScattershotThread<BinaryStateBin<16>, Sm64Resource, BitfsScEndingMetrics, BitfsScEndingSolution>;
using Alias_Scattershot_BitfsScEnding = Scattershot<BinaryStateBin<16>, Sm64Resource, BitfsScEndingMetrics, BitfsScEndingSolution>;

class Scattershot_BitfsScEnding : public Alias_ScattershotThread_BitfsScEnding
{
public:
    // This search's moves; the draw walks a list in this order. Each is one frame unless
    // said otherwise.
    enum class CustomMoves
    {
        NO_SCRIPT,        // the random frame
        RUN_RANDOM,       // a run frame with the stick within 90 degrees of the facing: exploration that never turns around
        RUN_DOWNHILL_MIN, // the minimum downhill angle toward the target corner
        RUN_DOWNHILL,     // the same with a deviation
        TURN_UPHILL,      // toward uphill by up to 2048
        RUN_TO_EDGE,      // a full stick toward the squish edge, veering up to 40 degrees away from the run's edge, held one to six frames: the brake's way to the edge. From the boost's landing stop on its first frame it is the run at the landing's speed
        SNAKE,            // the snake's climb and the turn back down (ROADMAP 4.53): a full stick at a heading drawn between the minimum downhill angle and straight up the slope, held one to six frames, the facing turning 2048 a frame toward it; then the minimum downhill angle until the facing is in the downhill half again. It ends on the downhill run, higher above the lava than it began; up to sixteen frames
        DIVE,             // the dive recover's first move: the turn to the aim, drawn across the catch's window, and the dive straight ahead at 29 speed or more once the edge is in reach, with the pause buffer (four frames); it ends on the dive's slide, and is taken only where the air model lands a rollout after it in reach, in the band for the share of dives that ask it
        ROLLOUT,          // the dive recover's second move: B on the slide for the rollout and its first frame, steered by the air model
        LANDING,          // the dive recover's third move: the rest of the rollout's flight, steered by the air model to a landing stop in its zone inside the squish edge, within the band wherever a flight keeps it
        SECOND_DIVE,      // after a boost, the second dive recover's first move: from the boost's landing stop on its first frame or from the boosted run, the dive, with the pause buffer, on the first frame from which a rollout lands in the zone at the squish edge, with no turn asked first, the aim further up the squish edge. ROLLOUT and LANDING follow it as they follow DIVE
        BOOST_DIVE,       // the boost's first move: the turn toward the squish edge, as far as the speed allows, and a dive, with the pause buffer, from which no rollout reaches the landing zone at the edge and one lands with room to brake. ROLLOUT and LANDING follow it as they follow DIVE, and steer for the landing that leaves the run at the edge soonest. The landing's first frame is then RUN_TO_EDGE's or CROUCH_SLIDE's
        DIVE_SLIDE,       // the slide to the edge's first move: the turn to the aim, as the dive recover's, and the dive on the first frame from which a slide, played in the game with one stick held, carries Mario off the squish edge in a fall slow enough to be caught; no pause and no rollout; it ends on the slide
        SLIDE,            // the slide to the edge's second move: the slide to the departure with one stick held, the first of the slide's sticks, tried in a drawn order, whose slide leaves the squish edge in a fall slow enough to be caught; up to twelve frames. The crouch slide's second move too
        CROUCH_SLIDE,     // from a boosted run, or from the boost's landing stop on its first frame: the run toward the aim, and Z on the first frame from which a crouch slide, played in the game with one stick held, carries Mario off the squish edge in a fall slow enough to be caught; it ends on the slide's first frame
        HOLD_BACK,        // the stick against the facing: the turnaround, then braking
        RELEASE,          // a neutral stick: braking, decelerating
        WALK_OFF,         // a small stick off the edge, from straight off to the edge's own line
        LEAVE_ALONG,      // from a stop or idle near the squish edge: the quickturn to idle, then a walk off that faces 45 degrees or more from straight off the edge, toward either end of it, at a drawn magnitude, held until Mario is in the air; kept where its fall has a catch ahead, with a dive in the air or without; up to seven frames; it ends on the departure, where FALL_TO_CATCH is the next move
        LEAVE_SLOW,       // from a stop within a walk's first frame of the squish edge: the stop's own frame where it still carries the landing's speed, then one frame of a walk off, the slowest that leaves the platform; one or two frames
        PUNCH_CANCEL,     // from a landing stop (its first frame too) or idle: B, the standing punch's first frame, a step of 10 in the facing, then a full stick at the facing, which cancels the punch into a walk that keeps the 10 and gains about 0.9 a frame, until the walk steps off the edge; four frames at most
        PARALLEL,         // a full stick along the edge, either way, held for one to six frames or until Mario is in the air: the run off along the edge. After one frame of braking it leaves at about 21 of speed facing far up the edge, and the fall after it moves 90 units and more up the edge
        RUN_OFF,          // from a run at over 16 of speed near the squish edge: the run off along the edge, searched. None, one or two frames of the stick held back, then a full stick up the edge held until Mario leaves the platform, each played in the game; of the leaves at over 16 of speed whose fall has a catch ahead, one is drawn and kept; up to twelve frames; it ends on the departure, where FALL_TO_CATCH is the next move, and fails where no such leave has a catch
        QUICKTURN,        // from a landing or braking stop: a minimum-magnitude stick, then neutral; two frames, three from a landing stop still carrying its speed
        CUP_DECEL,        // the C-up NUT spot trick (the glossary), searched: from a stop, idle or a slow walk near the squish edge, neutral frames from idle, then C-up with a stick and the first-person slowdown after it, to a frame on which Mario is at 1 of speed or under on a NUT spot. The presses that end on one are found in the pyramid's model and the game's arithmetic for a walk, played in the game, and the first is kept whose fall from there has a catch. Where the camera is zoomed out, or C-up is held on the frame before, it first rewrites the two frames before, C-up on the first and none on the second, so that the camera zooms in and the press is a press. One to seven frames, and two rewritten; it ends on the last frame before the fall, where FALL_TO_CATCH is the next move, and fails where no press ends on a NUT spot with a catch ahead
        WAIT,             // a neutral frame
        WAIT_FOR_TILT,    // stopped on the platform: neutral frames until the tilt across the squish edge has just the steps the leave and the fall need; up to sixteen
        STRAIN_BACK,      // in the air: the stick in or out on the platform's line, at the magnitude that holds Mario where the sweeping edge catches him
        AIR_DIVE,         // in the air, falling: B with that stick, a dive that adds 15 to the forward speed and keeps the fall's vertical speed (the maintainer's third example, 2026-10-21)
        NUT_STOP,         // from a stop: a walk and stop onto a NUT spot, the next frame's carry taking him off with no step of his own, then StrainBack's stick on that frame; or a drop that comes sooner, from a NUT spot he stands on already or on the slowdown's last frame; one to twelve frames
        NUT_LAND,         // in the air: the stick that gives a platform frame, a hover within the band over the top or a touch down on a NUT spot, which the next frame drops him from; one or two frames
        FALL_TO_CATCH     // in the air, or on the last frame before the C-up NUT spot trick's fall: the whole fall to a catch, one of the falls from here that end in one, as a search of them in the air model finds them, hover frames among them and B, the dive in the air, on any one frame; drawn by whether it dives and on which frame, then evenly over where along the squish edge it ends and how fast; up to the probe's window of frames; it fails where no fall from here is caught
    };

    // How far from the pyramid's home the search lets Mario be, on each axis.
    static constexpr float SearchHalfExtent = 500.0f;
    // How far outside the squish edge a departed Mario may fall, at most: the untilting
    // face's edge sweeps outward about 3.3 a frame (307 times the 0.01 step, over the
    // normal's length), and the longest fall a catch can end is eight frames, from the
    // top's 150 down to the lowest catch 27 above the lava; the maintainer's movies fall 0
    // to 6.5 outside it. Within that, what the sweep covers in the window's remaining
    // frames (ValidateState).
    static constexpr float SweepReach = 26.0f;
    // What the catch's bound on the edge's height at Mario's position is relaxed by, so the
    // run is not refused for a catch the sweep and his drift could still bring into the
    // window (the maintainer, 2026-10-11: compute the bound and allow a little less).
    static constexpr float CornerSlack = 5.0f;
    // What the catch's upper bound on the edge's height is relaxed by: the side under the
    // edge falls about 1.7 a unit inward, so a catch two sweeps deep squishes under an edge
    // that stands that much over SquishSpace.
    static constexpr float SweepDepthSlack = 11.0f;
    // How far from the squish edge the brake is offered: the maintainer's movies begin
    // their approach about 90 out; offered at 160 the search braked 140 out and crawled
    // the last 70 at 11 for ten frames, the tilt spent before the leave (2026-10-11).
    static constexpr float BrakeReach = 80.0f;
    // The same for a boosted run, which can be as fast as 48 and needs longer to slow down
    // (BoostBrakeReach). A turnaround takes 4.9 of speed a frame while Mario faces up the
    // slope, as he does toward the squish edge (the glossary, "Run out / way back").
    static constexpr float BrakeDecel = 4.9f;
    // How far inside the squish edge the dive recover's landing stop may be: close enough
    // to walk off in a frame or two (the maintainer, 2026-10-11; the movies land 3 to 10
    // inside it, his old stage refused a landing over 2 from any edge, and at 10 no dive
    // of the night's runs landed).
    static constexpr float DrLandingReach = 30.0f;
    // How far the dive recover carries Mario, dive and rollout: the uscz movie's 200. The
    // recover, its turn toward the aim counted, is offered within this of the edge, so
    // that the run keeps its speed along the low edge until then (the movie dives at 31
    // some 190 from the edge; the night's runs turned early, bled to 25 and never had the
    // dive's 29 where it could reach the edge). It is a round figure for where the approach
    // begins; where the dive itself is taken is the model's to say (DrDiveFrom).
    static constexpr float DrReach = 200.0f;
    // How far from the squish edge the dive is first tried. From here in, on every frame of
    // the turned run, the model plays the dive and the rollout after it, and the dive is
    // taken on the first frame from which a rollout lands in reach. How far a recover
    // carries Mario depends on the top's slope under it: about 215 on the +z edge, about
    // 240 on the +x edge, where the top rises more gently toward the squish edge. Until
    // 2026-11-23 the dive was taken on the first frame within DrReach plus the landing's
    // reach, 230; on the +x edge every rollout from there flew past the edge, 77,000 dives
    // refused in 100,000 shots for 439 taken (ROADMAP 4.27).
    static constexpr float DrDiveFrom = 300.0f;
    // The boost (the maintainer, 2026-11-30; ROADMAP 4.33): a dive recover taken early for its
    // speed. The dive adds 15, up to 48, the rollout keeps it, and a stick on the landing
    // stop's first frame is a run at that speed. On the tilted top a run over the walk's 32
    // is not pulled back to it (update_walking_speed takes a unit a frame off such a run
    // only on a floor whose normal's y is 0.95 or more): it changes by what the slope gives
    // or takes, under a unit a frame. So Mario can come to the squish edge at up to 48
    // where the run alone has 30 to 35, and has to brake from there.
    //
    // On the committed setup it finds no squish cancel, and it is off there (weightBoost).
    // The platform is too small for it. A crossing is about 390 units from the squish edge
    // and 40 to 55 degrees off the line to it: the turn takes about 100 of them, a dive and
    // the shortest rollout 140 or more, and a landing at the run's 30 needs 60. And a
    // rollout above the band flattens the tilt along the squish edge, which the squish
    // needs (ROADMAP 4.33 has the numbers).
    //
    // A boost's landing needs room to slow down in, and how much depends on its speed
    // (SlideRoom): the distance a crouch slide from that speed covers straight up the top
    // before it is down to the speed a leave may have. Straight up the slope the crouch
    // slide is the fastest brake from these speeds: at 45.7 its first frame takes 6.0 where
    // a turnaround takes 4.9 (bitfs-turn --test). So a landing with less room than that can
    // only leave too fast. Each frame the slope takes SlideSlope off a slide's speed, and
    // the slide keeps SlideKeep of the rest (update_sliding on the pyramid's floor, a
    // neutral stick: 7 times the floor's steepness, about 0.53 at the ending's hand-overs,
    // and 0.92). From 46 that is five frames and 130 units, from 32 three frames and 60.
    // SlideSlope is a little more than the steepest top takes, so the bound asks a little
    // less room than a slide needs.
    static constexpr float SlideSlope = 4.0f;
    static constexpr float SlideKeep = 0.92f;
    // How near the squish edge the boost's dive is no longer tried: the dive's own frame and
    // the shortest rollout, two frames, carry Mario about 140 units, and a landing at the
    // run's 30 needs 60 more.
    static constexpr float BoostDiveNear = 200.0f;
    // What a frame of the turn toward the aim costs in speed, for whether a run can still
    // dive at 29 after it: the turn is uphill on both axes, where the slope takes about
    // 0.85 a frame and the run's own gain gives back 1.1 less a 43rd of the speed, 0.4 at
    // 30 and nothing over 32 (the uscz movie's turn, 35 to 31 in five frames). A little
    // less than the cost at 30, so the gate refuses a little less than it could.
    static constexpr float TurnSpeedCost = 0.5f;
    // The dive recover's air is steered by the game's own arithmetic
    // (BitfsScEndingMetrics::AirStep): on each frame the sticks below are played in the
    // model, each held to the end of the flight, and the ones whose flight lands in the
    // zone, keeping the band on every frame wherever one does, are the frame's range of
    // inputs (the maintainer, 2026-10-21).
    // Before it, a compare of 33 yaws played in the game kept the rollout lowest and then
    // highest within the band, which from the roots' dive point landed 259 to 277 along the
    // edge every time, 30 to 60 nearer the corner than the catches that cancel; the model's
    // reach from the same slides spans 207 to 300. The sticks: this many yaws around the
    // turn at each of the magnitudes, and neutral.
    static constexpr int RecoverYaws = 16;
    static constexpr float RecoverMagnitudes[2] = { 32.0f, 16.0f };
    // The frames the Rollout move plays after the dive's pause (the rollout's press and its
    // first frame), and the most the recover takes from the pause to its landing stop (the
    // Landing move has the rest).
    static constexpr int RolloutFirstFrames = 2;
    static constexpr int RolloutFrames = 12;
    // The frames of a dive recover, from its slide to its landing, on which the pyramid
    // steps as if Mario were off it: a rollout that rises out of the band is in the air
    // above the platform, and both axes step toward flat. Measured 2026-11-23 on both
    // edges: over the flight the tilt along the squish edge fell 0.04, from 0.304 on the
    // slide to 0.266 at the landing on the +z edge and from 0.286 to 0.243 on the +x edge,
    // where a Mario on the platform would have raised it 0.05. The aim counted those frames
    // as frames on the platform until then, so it took the edge at the catch to stand
    // about 10 units lower than it does, and the recovers landed where the edge was too
    // high: half of the landings on the +z edge and three quarters on the +x edge, where
    // no dive recover was ever caught (ROADMAP 4.27).
    static constexpr float RecoverFlightFrames = 5.0f;
    // The slide to the edge (the maintainer, 2026-11-24; ROADMAP 4.27). How far from the
    // squish edge its dive is first tried: a slide up the top from the dive's 46 of speed
    // stops within about 160 units on the +z edge's slope, and further on a gentler one.
    // From here in, every frame plays a dive and its slide in the game to see whether the
    // slide leaves the edge (SlideFromDive), so the figure only has to be generous.
    static constexpr float SlideDiveFrom = 240.0f;
    // How near the squish edge the slide is no longer offered. At its most a slide loses
    // about 8 of speed a frame, so from the dive's 44 or more it is under the 12 a leave may
    // have (maxLeaveSpeed) after five frames and 90 units, the dive's own frame not counted.
    static constexpr float SlideDiveNear = 80.0f;
    // The most frames a slide is played for: up the top it stops or leaves within ten.
    static constexpr int SlideFrames = 12;
    // The slide's sticks: a full stick in each of this many directions from the facing, and
    // neutral. A stick along the slide changes how fast it slows; one across it turns it,
    // by up to 3 degrees a frame.
    static constexpr int SlideYaws = 8;
    // The time budget on the platform (the maintainer, 2026-10-11): the fall from the edge to
    // the catch, in frames of the tilt flattening (the first solutions' 7, the uscz movie's
    // 8), the slowest a leave moves (a walk off from a stop), and the frames allowed over
    // the budget, so that the bound, computed, refuses a little less than it could: at 8
    // with the catch's tilt taken without its slack the 8,000-shot runs found nothing where
    // they had found three squish cancels, a fifth of the departures left (2026-10-11).
    static constexpr int FallFrames = 7;
    // The frames from the edge's reach to the leave, between the run and the fall: a brake
    // or a landing stop, the quickturn and the step off (the squish cancels of 2026-10-11 and
    // 2026-10-13 leave two to three frames after their brake).
    static constexpr int LeaveFrames = 3;
    static constexpr float WalkOffSpeed = 4.0f;
    static constexpr float BudgetSlack = 2.0f;
    // Where the strain in the air holds Mario once he is deep enough for the squish: this far
    // past the squish edge as it will stand a frame on, for the next sweep to cover him;
    // before that it holds him a sweep further out, clear of the edge.
    static constexpr float StrainTarget = 1.0f;
    // The shortest fall a leave can have: a step leaves the ground only over a drop of more
    // than 100 units, and a fall from rest covers 84 in six frames and 112 in seven.
    static constexpr int MinFallFrames = 7;
    // The most hover frames a fall has (BitfsScEndingMetrics::MaxHoverFrames has what they
    // are and how the number was measured). The rule for falls that cannot be squished in
    // time (FallInTime) allows every state this many, less those its fall has had.
    static constexpr int MaxHoverFrames = BitfsScEndingMetrics::MaxHoverFrames;
    // How far inside the squish edge a stop may be for NutStop to be offered: one frame of a
    // walk at up to 8 and the deceleration after it cover 36 units at most.
    static constexpr float NutStopReach = 40.0f;
    // How far inside the squish edge a stop may be for LeaveSlow to be offered
    // (BitfsScEndingMetrics::LeaveSlowReach has why). The metric script plays the move's
    // walks from idle within the same reach.
    static constexpr float LeaveSlowReach = BitfsScEndingMetrics::LeaveSlowReach;
    // What a full stick across Mario's facing moves him sideways in a frame of air
    // (update_air_without_turn: 10 times the stick's magnitude), the strain that gets a fall
    // clear of the sweep or back over the platform; along the facing a full stick is 1.5.
    static constexpr float SidewaysStrain = 10.0f;
    // The air's other controls, for what a fall can still reach (ReachAlongEdge): what a full
    // stick along his facing adds to his forward speed in a frame, what the air's drag takes
    // off it, and what B on a fall, the dive in the air, adds to it at once.
    static constexpr float ForwardStrain = 1.5f;
    static constexpr float AirDrag = 0.35f;
    static constexpr float AirDiveSpeed = BitfsScEndingMetrics::AirDiveSpeed;
    // The fall's sticks and the cells its catch is drawn over are the search's, in the
    // metric script (BitfsScEndingMetrics::FallYaws, FallMagnitudes, FallDrawAlong and
    // FallDrawSpeed).
    // The catches played in the game before the move gives up, should the game not squish
    // him on one. The search's squish is the game's own test, so the first is the catch
    // as a rule: one a call, on every call measured.
    static constexpr int FallAttempts = 6;
    // The searched run off along the edge (RunOff; ROADMAP 4.34). How far from the squish
    // edge it is offered: a run turns 2048 a frame, so a run that heads for the edge needs
    // up to seven frames of the stick to face far up it, about 25 units each, of which up
    // to three quarters go toward the edge.
    static constexpr float RunOffReach = 150.0f;
    // The frames of the stick held back it tries before the stick up the edge: none, one
    // or two. Each takes about 4.5 off the run's speed, and a third would leave a run
    // from 30 under the 16 that make a leave a run off.
    static constexpr int RunOffBrakes = 2;
    // The sticks up the edge it tries: a full stick this far from straight off the squish
    // edge, turned toward the edge's rising end, in steps of RunOffStep up to the edge's
    // own line. A stick nearer straight off leaves faster off the edge than a leave may.
    static constexpr int RunOffFirst = 6144;
    static constexpr int RunOffStep = 2048;
    static constexpr int RunOffSticks = 6;
    // The most frames the stick up the edge is held for: a run that has not left by then
    // is running along the edge, not off it.
    static constexpr int RunOffFrames = 10;
    // The leave along the edge (LeaveAlong). Its stick from idle is drawn from this far off
    // straight off the squish edge to the edge's own line, toward either end of the edge.
    // A departure that faces this far from straight off or more has the fall as its next
    // move, which the metric script says of a frame (BitfsScEndingMetrics::LeaveAlongFirst
    // has why a dive needs such a facing).
    static constexpr int LeaveAlongFirst = BitfsScEndingMetrics::LeaveAlongFirst;
    // The stick's magnitudes, one drawn: those a walk from idle starts at, which is the
    // stick's magnitude up to 8, and a full stick, which gains speed where the walk takes
    // more than a frame to leave.
    static constexpr float LeaveAlongMagnitudes[8] = { 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 32.0f };
    // The most frames the stick is held for, and how far inside the squish edge the move is
    // offered: a walk from idle begins at 8 at the most, and at the stick nearest straight
    // off, 45 degrees from it, it then moves about 6 a frame toward the edge.
    static constexpr int LeaveAlongFrames = 4;
    static constexpr float LeaveAlongReach = 24.0f;
    // The camera's movement flags the C-up move reads (BitfsScEndingMetrics has what they
    // are).
    static constexpr int16_t CamMoveZoomedOut = BitfsScEndingMetrics::CamMoveZoomedOut;
    static constexpr int16_t CamMoveCUpMode = BitfsScEndingMetrics::CamMoveCUpMode;
    // The C-up NUT spot trick's move (CUpDecel). The most speed its press's walk may have,
    // and with it the most frames of the first-person slowdown after it: the slowdown
    // takes 1 a frame, so a walk at 4 is at 1 after three. And how far inside the squish
    // edge the move is offered from a stop or from idle: a walk at that speed and the
    // slowdown after it cover 4 + 3 + 2 + 1 units along the tilted top, about eight toward
    // the edge. From a walk or a slowdown it is offered within the reach of the speed
    // Mario has (SelectMovementOptions).
    static constexpr float CUpSpeed = 4.0f;
    static constexpr int CUpFrames = 3;
    static constexpr float CUpReach = 8.0f;
    // The neutral frames it may stand before the press, from idle. A NUT spot is there on
    // few frames, and each frame stood is another frame's spot to walk onto. No more than
    // these: every frame on the platform takes a step of the tilt the squish needs.
    static constexpr int CUpWaits = 3;
    // The largest stick, on either axis, among the presses: a walk from a stop or from
    // idle begins at the stick's magnitude, and a larger stick than this begins it over
    // CUpSpeed.
    static constexpr int CUpStick = 30;
    // The presses played in the game at the most, of those found, and the facings they are
    // told apart by when they are put in order: this many equal parts of a full turn,
    // counted from straight off the squish edge.
    static constexpr int CUpTries = 16;
    static constexpr int CUpFacings = 16;

    Scattershot_BitfsScEnding(Alias_Scattershot_BitfsScEnding& scattershot, const BitfsScEndingArgs& args)
        : Alias_ScattershotThread_BitfsScEnding(scattershot), _args(args),
        _roughTargetAngle(BitfsScEndingMetrics::RoughTargetAngle(args.oscQuadrant, args.targetQuadrant)) {}

    void SelectMovementOptions() override;
    bool ApplyMovement() override;
    BinaryStateBin<16> GetStateBin() override;
    bool ValidateState() override;
    float GetStateFitness() override;

    // The CSV's last column, Move, names the move that made the row, by its enumerator
    // above; "-" on the first row, which no move made. The search writes a row where a
    // move ends in a new block, so a multi-frame move has one row, on its last frame.
    std::string GetCsvLabels() override;
    bool ForceAddToCsv() override;
    std::string GetCsvRow() override;
    bool IsSolution() override;
    BitfsScEndingSolution GetSolutionState() override;

private:
    // A dive recover's steering, set where its move begins (Rollout, Landing): whether it
    // aims at a landing spot and which, as the height above the lava the squish edge is to
    // stand at there when the catch comes; the landing zone, how far inside the squish edge
    // the landing may be, drawn for the leave it suits (LandingZones: the maintainer,
    // 2026-10-21, the zone adjusted to what comes after); and whether it takes only the
    // band's flights, which it does wherever a held stick's flight from there keeps the
    // band and lands in reach.
    //
    // A boost's recover (`boost`) is one from whose slide no held stick lands in the zone at
    // the edge: the boost's dive is taken only where that is so, and the dive recover's only
    // where one does, so the state itself says which it is. Its zone is wherever the landing
    // has the room its speed needs (SlideRoom), and the stick it aims for is the one after
    // whose landing the run is at the squish edge soonest.
    //
    // After a boost there may be a second dive recover (the maintainer, 2026-12-01), and
    // both recovers steer for it. A boost's recover that is to be followed by one
    // (`secondDive`) takes only the sticks whose landing leaves a dive recover from it room
    // to land before the squish edge, where there is one. And the second recover itself, a
    // dive recover to the edge on a boosted run, aims further up the edge (`wait`): it is
    // at the edge sooner than the tilt allows a squish, so the catch comes later, and by
    // then the edge has sunk and stands in the catch's window further up. `wait` is the
    // share of the frames the tilt still has that the catch is taken to wait for, from
    // none, the dive recover's own aim, to all of them.
    struct Recover
    {
        bool targeted = false;
        bool bandOnly = false; // only sticks whose flight keeps the band on every frame
        bool boost = false;
        bool secondDive = false;
        float wait = 0;
        float targetHeight = 0;
        float insideMax = DrLandingReach;
    };
    // What a held stick's flight comes to at its landing: the height above the lava the
    // squish edge will stand at there when the catch comes, and the frames until a run from
    // the landing, at the landing's speed, is at the squish edge, the flight's own counted.
    // And, for a boost's landing, whether a second dive recover has room from it: the
    // shortest one, a dive straight ahead on the landing's frame and a rollout with the
    // stick held ahead, comes down on the platform before the squish edge.
    struct HeldFlight
    {
        float catchHeight = 0;
        float arrival = 0;
        bool diveRoom = false;
    };
    // The landing zones, as the most a landing may be inside the squish edge: what the
    // punch's first frame reaches outward at the dive's heading (10 along the facing, 65 to
    // 75 degrees off the edge's line), the punch cancel's two frames, and the whole reach for
    // the walk after a quickturn.
    static constexpr float LandingZones[3] = { 10.0f, 21.0f, DrLandingReach };

    // What the stage was configured with. The script has no other data: it keeps nothing
    // from one move to the next, and nothing from one pellet to the next (hard rule 3).
    BitfsScEndingArgs _args;
    int16_t _roughTargetAngle = 0;

    Object* Pyramid();
    // The name of the move this step applied, for the CSV: the one of this step's options
    // that is set. The search clears the options only when it selects the next step's, so
    // they still say which move it was when the row is written.
    const char* AppliedMove();
    void EdgeDirections(float& edgeX, float& edgeZ, float& outX, float& outZ) const; // the run's edge
    void SquishDirections(float& outX, float& outZ, float& alongX, float& alongZ) const; // the squish edge
    int16_t SquishEdgeYaw() const; // straight off the squish edge
    // How far inside the squish edge a point is, along its outward direction, by the face
    // (negative outside it); Mario's by the pyramid's face.
    float SquishEdgeDistance(float x, float z, const BitfsScEndingMetrics::Face& face) const;
    float SquishEdgeDistance(const MarioState* marioState, const Object* pyramid) const;
    // The pushes the probe's bully can give Mario, from its radii and his: the object's when
    // there is a bully, a small bully's 73 and 63 else.
    BitfsScEndingMetrics::PushRange Pushes(const MarioState* marioState) const;
    // The least the squish edge may stand above the lava at a catch: the top must still
    // stand over LeaveGroundHeight where the shortest push lands him, downhill along the
    // edge.
    float LeastEdgeHeight(const BitfsScEndingMetrics::Face& face, const BitfsScEndingMetrics::PushRange& pushes) const;
    // The point on the squish edge at a coordinate along it from the home, and the point
    // where the edge stands at a fraction of the catch's window of heights (LeastEdgeHeight
    // to SquishSpace) from its low end, the middle by default: the aim of the run to the
    // edge, and of the dive recover's turn.
    void EdgePoint(const BitfsScEndingMetrics::Face& face, float along, float& x, float& z) const;
    void AimPoint(const BitfsScEndingMetrics::Face& face, const BitfsScEndingMetrics::PushRange& pushes, float& x, float& z, float fraction = 0.5f) const;
    // What a Mario in the air can still reach along the squish edge in a number of frames, as
    // the lowest and highest coordinate along it from the home: where his forward speed
    // carries him, give or take what a stick along his facing changes of it and what a stick
    // across his facing moves him sideways, and, while he is in freefall, what a dive in the
    // air adds along his facing. The window rule asks whether the catch's window is in it.
    void ReachAlongEdge(const MarioState* marioState, const Object* pyramid, float frames, float& low, float& high) const;
    // The normal's component across the squish edge at the catch, and the face there, for
    // the aim, the landing and the time budget: with a target, the target's; without one,
    // the face's component flattened to the last value at which the side is still steep,
    // with the catch's slack, the latest catch the cancel allows (the run across the
    // platform flattens that component a step a frame, and a leave at this frame's tilt
    // aims where the edge will stand far too high). The face is the pyramid's now, or the
    // model's at a landing.
    float CatchAcross(const BitfsScEndingMetrics::Face& face) const;
    // Whether a fall can still be squished while the squish can be cancelled (ROADMAP 4.27).
    // A squish cancel has Mario no higher above the lava than the edge may stand there less
    // the top's reach above him (SquishSpace and SweepDepthSlack, less FloorReach, with the
    // catch's slack: 89), and free fall is the soonest he gets that low. On the frame after,
    // the side under the squish edge must still be steep. The tilt across the edge on that
    // frame is known, whatever he does; the tilt along it and the normal's y are taken at
    // their most favorable, with every hover frame the fall can still have (MaxHoverFrames).
    // A landing on a NUT spot starts the fall again, a frame later at the least and with two
    // platform frames more, and that is asked as well. False only when the side is steep in
    // neither, so nothing is refused that hover frames or a NUT spot could still save.
    bool FallInTime(const MarioState* marioState, const Object* pyramid, const BitfsScEndingMetrics::CustomScriptStatus& state) const;
    BitfsScEndingMetrics::Face CatchFace(const BitfsScEndingMetrics::Face& face) const;
    // The face at the catch a dive recover from here is heading for, for its aim, and the
    // face a departed Mario's fall ends on, for the window rule (the run
    // to the edge aims at the latest catch's on half its draws and at this one on the
    // other half, RunToEdge): this frame's component across the squish edge stepped
    // toward flat once a frame for the frames the catch is away, and no further than
    // CatchAcross (the
    // maintainer, 2026-10-13: the aim at the latest catch the cancel allows put the dive
    // recover's landings 20 to 40 units nearer the corner than the catches that cancel,
    // where the edge was too low by the time the fall was caught); and the component
    // along it stepped as the game will step it, toward the goal Mario's position sets
    // while he is on the platform (it grows while he is on the edge's half of the run's
    // axis: 0.27 at the dive and 0.40 at the catches that cancel, so an aim on this
    // frame's value stood 40 to 60 units nearer the corner than the window, 2026-10-13)
    // and toward flat once he is off it. FramesToCatch is that count: the frames to the
    // edge from a distance inside it at the run's speed or a walk-off's, LeaveFrames for
    // the stop and the step off, and the fall's; a departed Mario's count is what the fall
    // has left. He is off the platform on the fall's frames and on `flightFrames` more,
    // the frames a dive recover still ahead of him flies above the band
    // (RecoverFlightFrames; none for a run, a stop or a recover held to the band). The
    // position and the face are Mario's and the pyramid's now, or a model's at a landing;
    // the second form reads them from Mario.
    float FramesToCatch(float edgeDistance, float forwardVel) const;
    BitfsScEndingMetrics::Face ExpectedCatchFace(float x, float z, const BitfsScEndingMetrics::Face& face, float framesToCatch, float flightFrames = 0.0f) const;
    BitfsScEndingMetrics::Face ExpectedCatchFace(const MarioState* marioState, const Object* pyramid, float flightFrames = 0.0f) const;
    // The steps the normal's axis (0 x, 2 z) is further from flat than the target, from the
    // metric's count of steps to the target: negative when it is nearer flat than the target.
    int StepsToFlat(const BitfsScEndingMetrics::CustomScriptStatus& state, int axis) const;

    // The pyramid's goal and whether its next tilt is a full step on both axes, as
    // Scattershot_BitfsDr has them (ROADMAP 4.11 notes the duplication).
    static void PyramidGoal(const MarioState* marioState, const Object* pyramid, float& goalX, float& goalZ);
    static bool Steps(const MarioState* marioState, const Object* pyramid);

    // A frame of the run (SWING): the stick asked for, or the nearest variant that keeps the
    // pyramid stepping on both axes; false, with nothing written, when none does. The frames
    // of the approach and the leave are written as they are, the stick the scenario asked
    // for: the validation holds the error exact on every frame, so a partial step ends the
    // lineage a frame later instead, and the variants would blur what the move was.
    bool StepFrame(int16_t intendedYaw, float intendedMag, uint16_t buttons = 0, Rotation bias = Rotation::NONE);
    bool StepInputs(Inputs inputs);

    bool RunDownhill_1f(bool min = true);
    bool TurnUphill_1f();
    bool RunRandom();
    bool RunToEdge();
    // The snake (the maintainer's name for the movement, 2026-12-14; ROADMAP 4.53): a climb
    // before the downhill run. The run to the squish edge is downhill along the low edge, and
    // it has to stay above the lava, so how long Mario can run downhill depends on how high he
    // begins. A few frames up the slope first gain that height. The downhill run after them is
    // longer, and Mario is faster where the approach begins. Each frame of the climb is a frame
    // of tilt across the squish edge, which the ending has next to none of to spare, so the
    // climb pays only where the speed makes a later step shorter: a fall of four frames in
    // place of five, or a dive recover's rollout that stays in the band.
    //
    // The move plays the climb and the turn back down, as one move: a walk turns 2048 a
    // frame, so both are several frames of the same stick, which one-frame draws seldom string
    // together. The climb is a full stick held for one to six frames. Its heading is drawn
    // between the minimum downhill angle on the target corner's side and straight up the
    // slope, at least one frame's turn past the first. The hold ends early where no stick
    // near the heading leaves both of the pyramid's leads a full step long: the stage keeps
    // no other frame (StepInputs). Then the stick is the minimum downhill angle until the
    // game counts the facing as downhill again (ClimbedOnFrame), ten frames at the most.
    // False, the frames reverted, when no frame of the hold climbed (its first frame has no
    // such stick, or the facing began too far round on the downhill side to reach the uphill
    // half), when Mario stops walking, or when the turn back does not end.
    bool Snake();
    // Whether the frame just played was a frame of climbing: the game slowed the walk for the
    // slope, since the facing was in the uphill half of the floor it began the frame on.
    static bool ClimbedOnFrame(const MarioState* marioState);
    // The dive recover (the maintainer's BitFsScApproach_AttemptDr logic, 2026-10-11), as
    // three moves, so that the CSV has a row on the slide, one in the rollout and one at the
    // landing stop (the maintainer, 2026-10-13: while the recover was one move, the viewer
    // showed none of it). Dive: the turn toward the aim, drawn across the catch's window,
    // its stick kept within the game's turnaround threshold of the facing, then the dive
    // straight ahead on the first frame from which the model lands a rollout in reach
    // (RecoverReachable; for the landingBand share of the dives, which the move draws, a
    // rollout that keeps the pyramid his platform on every frame, within 4 of the top), and
    // the pause buffer; false, the frames reverted,
    // when the speed falls under the dive's 29 or the edge comes too near before any frame
    // has such a rollout.
    // Rollout: the rollout's press and its first frame. Landing: the rest of its flight,
    // to the landing stop. Each of the two sets its steering where it begins (StartRecover)
    // and plays its frames by the model (RecoverFrame): the sticks whose held flight lands
    // in the zone are the frame's range, and only those that keep the band wherever one
    // does; the one whose landing has the squish edge nearest the drawn height at the catch,
    // or one drawn from the range, is written, and the move is false when the range is
    // empty, the game's frame leaves the pyramid's floor, or the landing is out of reach
    // (LandedInReach).
    //
    // The boost's dive is the same move with another gate (`boost`; the maintainer,
    // 2026-11-30): it is taken where no rollout reaches the zone at the edge and one lands
    // with the room its speed needs (SlideRoom). A flight gains on the run only by what it
    // covers toward the squish edge, so the turn comes first, as far as the speed allows.
    // The dive is taken when a rollout from it keeps the band on every frame, when the turn
    // is done, or when another frame of the turn would leave the speed under the dive's 29
    // or the edge nearer than BoostDiveNear. False when no rollout from that frame lands
    // with room.
    //
    // The second dive recover's dive is the same move again (the maintainer, 2026-12-01):
    // after a boost, from the landing stop's first frame, where a stick and B are the run
    // at the landing's speed and its dive on the same frame, or from the boosted run after
    // it. It asks no turn: every frame at that speed is 45 units nearer the edge, so the
    // dive is taken on the first frame from which a rollout lands in the zone at the edge,
    // and until then the run goes on toward the aim. The aim is further up the squish edge
    // than the dive recover's own, by a drawn share of the frames the tilt still has
    // (Recover has why).
    enum class DiveKind { TO_EDGE, BOOST, SECOND };
    bool Dive(DiveKind kind = DiveKind::TO_EDGE);
    bool Rollout();
    bool Landing();
    Recover StartRecover(int framesLeft);
    bool RecoverFrame(const Recover& recover, int framesLeft);
    // A stick held from a model state to the end of the flight, the dive's air and the
    // slide's press included: true when it lands within the zone, and, with `band`, every
    // frame keeps the pyramid his platform; with the height above the lava the squish edge
    // will stand at when the catch comes, at the landing's place along it. The model has
    // flown the flight, so the face at the landing is the game's, steps toward flat and
    // all; the catch's face follows from it by the leave's frames and the fall's
    // (ExpectedCatchFace). The zone is the dive recover's, up to insideMax inside the squish
    // edge, or with `boost` the boost's. `wait` is the share of the frames the tilt still
    // has at the landing that the catch is taken to wait for (Recover).
    bool HeldLanding(BitfsScEndingMetrics::AirStep::Mario mario, BitfsScEndingMetrics::AirStep::Pyramid pyramid, int16_t intendedYaw, float intendedMag, bool boost, float insideMax, float wait, bool band, int framesLeft, HeldFlight& flight) const;
    // Whether any of the recover's sticks, held, lands in the zone from a model state (the
    // dive recover's whole zone, or with `boost` the boost's), and, with `band`, keeps the
    // pyramid his platform on every frame of the way.
    bool RecoverReachable(const BitfsScEndingMetrics::AirStep::Mario& mario, const BitfsScEndingMetrics::AirStep::Pyramid& pyramid, bool boost, bool band, int framesLeft) const;
    // A landing within the zone inside the squish edge: a model's, and Mario's now (a
    // landing stop). Where the edge stands at the landing is not asked (it was, from
    // 2026-10-11 to 2026-10-21, the catch's window of heights at Mario's position along
    // the edge): the maintainer's third example lands at the edge's low end, 65 from the
    // corner, where the edge is about 105 above the lava, and reaches the window by a dive
    // in the air along the rising edge, 100 units on; the rules on the fall judge where
    // the catch will come.
    bool LandedInReach(float x, float z, float speed, const BitfsScEndingMetrics::Face& face, bool boost, float insideMax) const;
    bool LandedInReach(bool boost, float insideMax);
    // The room a boost's landing needs at a speed: how far a crouch slide from it goes up the
    // top before it is down to the speed a leave may have.
    float SlideRoom(float speed) const;
    // The frames the tilt across the squish edge still has on a face: its steps down to the
    // last value at which the side under the edge is steep (CatchAcross).
    float LatestCatchFrames(const BitfsScEndingMetrics::Face& face) const;
    // The frames to the catch a recover's aim is taken on: those of the leave and the fall
    // after `framesToEdge` more, and `wait` of whatever the tilt has left beyond them.
    float AimFrames(const BitfsScEndingMetrics::Face& face, float framesToEdge, float wait) const;
    // The slide to the edge (the maintainer, 2026-11-24; ROADMAP 4.27): a dive that is held
    // on its slide until the slide carries Mario off the squish edge. The slide runs up the
    // slope there and slows by itself, so there is no rollout, no landing stop and no leave,
    // and no pause, since no second B press follows. Measured on the southwest example a
    // brake can leave on the same frame at the same speed, two frames after the dive
    // recover. But the slide arrives slow without a run of choices, and the search reaches
    // such leaves far more often through it: most of a run's squish cancels on the +z edge.
    // Two moves, so that the CSV has a row on the slide, as the dive recover's moves do.
    // DiveSlide: the turn toward an aim on the squish edge, as Dive turns, and the dive on
    // the first frame from which a slide leaves the edge (SlideFromDive); false, the frames
    // reverted, when the speed falls under the dive's 29, the edge comes too near, or every
    // slide from a frame is lost. Slide: the slide to the departure with one stick held,
    // the first of the slide's sticks, tried in an order that starts at a drawn one, whose
    // slide leaves the edge.
    bool DiveSlide();
    bool Slide();
    // How a slide ends. LEAVES: it carries Mario off the squish edge into a fall, no faster
    // off the edge than a leave may be (maxLeaveSpeed), with the pyramid stepping fully on
    // every frame, as the validation asks. SHORT: it stops before the edge, or is still on
    // the top after SlideFrames. LOST: anything else. He leaves too fast, he steps down onto
    // the lava where the edge stands under 100 above it, the dive flies past the platform,
    // or a frame's tilt is short of a full step.
    enum class SlideEnd { LEAVES, SHORT, LOST };
    // The slide's stick of an index, as the game reads it: 0 the facing, 1 and 2 an eighth
    // of a turn either side of it, 3 and 4 a quarter turn, 5 neutral, 6 and 7 three eighths,
    // 8 against the facing. The sticks toward the facing come first: they carry the slide
    // furthest.
    std::pair<int8_t, int8_t> SlideStick(int index);
    // The slide from where Mario is, on the dive or its slide, with the stick held: its
    // frames are written until it ends. The caller reverts them or keeps them.
    SlideEnd PlaySlide(std::pair<int8_t, int8_t> stick);
    // Whether a dive from here can be slid off the squish edge: the dive and then each of
    // the slide's sticks held, played in the game and reverted. LEAVES as soon as one does.
    // SHORT when the three sticks toward the facing all stop short, since no other carries
    // the slide further, or when none leaves and some stops short: a dive a frame later may
    // reach. LOST when every slide is lost: no later dive is slower at the edge.
    SlideEnd SlideFromDive(std::pair<int8_t, int8_t> diveStick);
    // The crouch slide (the maintainer, 2026-11-30; ROADMAP 4.33): Z on a run. It is the
    // dive's slide without the dive: the same slide up the slope, which each frame loses
    // about a twelfth of its speed and what the slope takes along its path, and leaves the
    // platform into a fall. It needs no stop and no leave after it. How hard it brakes
    // depends on its speed and its heading: at 45.7 straight up the slope its first frame
    // takes 6.0 where a turnaround takes 4.9, and at 33.9 across the slope it takes 4.0,
    // then less each frame (bitfs-turn --test pins both). Z is a crouch slide only with the
    // stick held and not back: a neutral stick on a run is the brake, and a stick back at 16
    // of speed or more the turnaround. On a dive recover's landing stop's first frame a
    // stick and Z are the run at the landing's speed and its crouch slide on the same frame.
    // It is offered after a boost only. Offered from the plain run as well, it made 88,000
    // slides in a run of 250,000 shots, 13 of whose falls were caught and none cancelled,
    // and took two of the other approaches' lineages in three (ROADMAP 4.33).
    // Two moves, as the slide to the edge is. CrouchSlide: frames of the run toward an aim on
    // the squish edge, and Z on the first frame from which a slide leaves the edge
    // (SlideFromCrouch); false, the frames reverted, when every slide from a frame is lost
    // or Mario stops running. Slide is the second.
    bool CrouchSlide();
    // Whether a crouch slide from here can be slid off the squish edge: Z and then each of
    // the slide's sticks held, played in the game and reverted, as SlideFromDive plays the
    // dive's. `press` is the stick of the Z frame for the first that leaves: the held stick
    // where Z takes it, the facing's else.
    SlideEnd SlideFromCrouch(std::pair<int8_t, int8_t>& press);
    // How far from the squish edge a boosted run's brake is offered: the distance a
    // turnaround from this speed covers before it is down to the speed a leave may have.
    float BoostBrakeReach(float speed) const;
    // The leave from a landing stop that keeps its facing (the maintainer, 2026-10-21): the
    // punch cancel, B on the stop (its first frame too: the landing's speed is overwritten
    // by the punch's own, 10 on its first frame), then a full stick at the facing, which
    // cancels the punch into a walk that keeps the 10 and gains about 0.9 a frame, until
    // the walk steps off the edge; false when four frames have not. The punch alone does
    // not leave: a ground step past an edge more than 100 above the lava takes one quarter
    // step and stops, the punch ignores that it left the ground, and the edge, sweeping
    // outward 3.5 a frame, is under him again by the next frame, so he moves 2 to 4 a
    // frame beside it at the platform's height and never falls (bitfs-turn --test pins
    // it); the walk falls at once because walking handles the leaving of the ground.
    bool PunchCancel();
    bool HoldBack();
    bool WalkOff();
    // The leave along the edge (the maintainer, 2026-12-05; ROADMAP 4.27). From a stop at
    // the squish edge: the quickturn to idle, so that a walk starts the way the stick
    // points, then a walk off the edge that faces far from straight off it. It is the
    // leave the dive in the air needs (the maintainer's third example: a dive recover to
    // the edge, the quickturn, a walk off along the edge, the dive). A landing stop keeps
    // the rollout's facing, which is toward the corner the run heads for, the edge's low
    // end. A dive that way runs past that end, where no push fits. Facing up the edge, a
    // dive brings Mario under the rising top sooner, which pays for the quickturn's two
    // frames. Facing down it, a dive from further up the edge reaches the stretch where
    // the edge is the right height.
    //
    // One leave is drawn and played: a stick from LeaveAlongFirst off straight off the
    // edge to the edge's own line, toward either end of the edge, each end as likely as
    // the other, at a magnitude drawn from LeaveAlongMagnitudes, held until Mario is in
    // the air. The magnitude matters: a walk from idle starts at it, and the dive adds 15.
    // In the runs of 2026-12-06 every leave up the edge that was kept left at 1 to 4 of
    // speed, and those down the edge at 1 to 9. The leave is kept where its fall has a
    // catch ahead, with a dive in the air or without (FallFrom): a leave with none
    // would be a block with nothing to find from it. No kind of fall is asked for. The
    // fall's move is the only move offered on such a departure (SelectMovementOptions),
    // and it plays one of the falls the metric script found there. From idle the
    // quickturn is left out. False, nothing kept, when the quickturn does not reach idle,
    // the walk does not leave the platform off the squish edge, or its fall has no catch.
    //
    // Until 2026-12-06 the move was the quickturn and one frame of a full or a half stick
    // within 45 degrees of the edge's line, toward the catch window. No squish cancel of
    // a run ended in a dive then (ROADMAP 4.27).
    bool LeaveAlong();
    // The leave's frames, written: the stick held from idle until Mario is in the air,
    // LeaveAlongFrames at the most. True when that is a fall off the squish edge, no
    // faster off it than a leave may be, the pyramid stepping fully on every frame.
    bool PlayLeaveAlong(std::pair<int8_t, int8_t> stick);
    // The low-speed departure (the maintainer, 2026-11-22): from a stop at the squish edge,
    // the stop's own frame where it still carries the landing's speed, then one frame of a
    // walk off. A walk from a stop starts at the stick's magnitude, so of small sticks from
    // straight off the edge to 60 degrees either side, each played in the game, the one
    // that leaves the platform slowest is kept. A dive recover that lands close to the edge
    // has this leave in time: every squish cancel it made in the runs of 2026-11-23 left one
    // to three frames after its landing at 8 a frame or less, where the stage's other leaves
    // took five to eight frames (ROADMAP 4.11). False, nothing written, when no stick leaves.
    bool LeaveSlow();
    bool Parallel();
    // The run off along the edge, searched (the maintainer, 2026-12-01; ROADMAP 4.34). A run
    // that leaves the squish edge at 16 to 30 of speed, facing far up the edge, has falls
    // no slow leave has. Its fall moves 90 units and more up the rising edge, so the top
    // is far enough above Mario after five air frames, where a slow leave's needs six: the
    // squish comes a frame sooner, with a frame of tilt to spare, or it still comes from a
    // leave two frames later than a slow leave's can be. And the same fall, slowed in the
    // air to 16 or under, can end in a ceiling stop: on its last frame a quarter step
    // would take Mario in under the squish edge, the game does not take it, and his speed
    // is set to 0. He is then right at the edge, further in than a Mario the sweep comes
    // over, and squished a frame later with no speed.
    //
    // Such a leave was made by chance until this move: a brake frame or none, then the
    // same stick up the edge on three to five frames, from the right place (the Parallel
    // move's draws). A run of 500,000 shots had 2 to 55 squish cancels where those two
    // kinds of fall end, from 2 to 5 lineages. With the move it has 450 to 480, from 37
    // to 50.
    //
    // So the leave is searched, as the slide to the edge searches its slide. Each of the
    // leaves is played in the game and reverted: none, one or two frames of the stick held
    // back, then one of the sticks up the edge held until Mario is in the air. A leave is
    // one where he falls off the squish edge from a run at over 16, no faster off the edge
    // than a leave may be, the pyramid stepping fully on every frame. Two sticks that end
    // in the same leave count once. The leaves are then taken in a drawn order, and the
    // first whose fall has a catch ahead is kept, by the fall's own search (FallFrom):
    // each leave that has one is as likely as another. No kind of fall is asked for. A
    // leave's falls are whatever the game allows from it, and the fall's move draws among
    // them afterwards: it is the only move offered on a run off's departure
    // (SelectMovementOptions), and it plays one of the falls the metric script found
    // there. False, nothing written, when no leave has a catch, which is 99 calls in 100.
    bool RunOff();
    // One leave of the run off, its frames written: the frames of the stick held back, then
    // the stick up the edge until Mario is in the air. True when that is a run off the
    // squish edge as RunOff asks it. The caller reverts the frames or keeps them.
    bool PlayRunOff(int brakeFrames, std::pair<int8_t, int8_t> stick);
    // The falls from the current frame that end in a catch, `state` being this frame's
    // metrics: null where there is none. On a frame the fall is the next move from, they
    // are the ones the metric script found (CustomScriptStatus::fall). On any other frame
    // they are searched here, for this call (BitfsScEndingMetrics::SearchFall), and
    // nothing of that search outlasts the call.
    std::shared_ptr<const BitfsScEndingMetrics::Fall> FallFrom(const BitfsScEndingMetrics::CustomScriptStatus& state);
    bool Quickturn();
    // The C-up NUT spot trick (the glossary; the maintainer, 2026-12-16), searched. In
    // first person a walk becomes a slowdown of 1 a frame that no stick ends. Where Mario
    // begins a frame of it on a NUT spot at 1 of speed or under, the slowdown stops him
    // and he falls on that same frame, with no step of his own: the fall's first step is
    // that frame's, and the frame's stick strains it. Faster, he takes his step first,
    // and steps off the edge as any walk does.
    //
    // A NUT spot is narrow, and few frames have one. The game's floor test is on whole
    // numbers, so Mario is on the top up to the edge's place cut to a whole number. The
    // edge sweeps outward every frame, and the pyramid carries Mario with it, a little
    // less far. He is off his floor on the next frame only where the carry takes him past
    // the edge's new whole number: a strip a few tenths of a unit wide at the most, just
    // inside the edge, on the frames whose whole numbers allow one (ROADMAP 4.11).
    //
    // So the move finds its presses before it plays any (CUpPresses). The pyramid's model
    // says which of the next frames have a NUT spot near him. For those, every stick's
    // walk and the slowdown after it are played in the game's own arithmetic, and the
    // sticks that end on the spot are the presses. Most calls end there, with none. The
    // presses are then played in the game, CUpTries at the most, and the first is kept
    // that the game ends on a NUT spot with a catch ahead of the fall from it
    // (PressCUp, PlayCUpPress). The game decides what a press came to, never the model.
    //
    // The fall from a NUT spot begins with no speed, right at the edge, and the edge
    // sweeps outward after it. A Mario who faces off the edge cannot keep beside it: the
    // stick along his facing changes his speed by 1.5 a frame, and the edge moves about 3.
    // One who faces along the edge can, since the stick across his facing moves him 10 at
    // once (the glossary, "Strain"). Of the 383 NUT spots the presses of two runs came to,
    // 313 faced within 22.5 degrees of straight off the edge, and 2 of those had a catch.
    // Of the 70 that faced further along it 17 had one, all at the one step of the tilt
    // that left the fall its seven frames, where 17 of 23 had one (ROADMAP 4.11). So the
    // presses are tried by facing: one of each facing they have, then a second of each,
    // so that a facing few presses have is tried as soon as one that many have. And from
    // a stop, where a walk keeps the stop's facing to within a sixteenth of a turn, the
    // move goes on to the quickturn when none of the stop's own presses is kept: two
    // frames to idle, and from idle a walk faces the way its stick points (Quickturn).
    //
    // The move ends on the last frame before the fall. The fall's move is the only move
    // offered there (SelectMovementOptions), and it plays one of the falls the metric
    // script found from that frame: the trick's own frame is the first frame of each, so
    // its stick, a hover on it and a dive on it are searched with the rest of the fall.
    // False where no press ends on a NUT spot, or none of those played has a catch ahead.
    bool CUpDecel();
    // The presses from the frame the game is on, found and played: the first that is kept
    // (PlayCUpPress), of CUpTries at the most. Where the camera is zoomed out, or C-up was
    // held on the frame before, the two frames before this one are rewritten first, so
    // that the press's C-up turns the C-up mode on (the glossary, "First person"). False,
    // no frame played, where no press is kept; the rewrite may then have been made.
    bool PressCUp();
    // One press of the C-up move: the neutral frames stood before it, from idle, the stick
    // of the press, and the way Mario faces once the press's walk has turned him.
    struct CUpPress
    {
        int waits = 0;
        int8_t stickX = 0;
        int8_t stickY = 0;
        int16_t facing = 0;
    };
    // The presses of one call, found with no frame played. A press is a number of frames
    // stood first, CUpWaits at the most and only from idle, and a stick up to CUpStick,
    // or from a walk or a slowdown no stick. It is kept where its walk and the slowdown
    // after it end on a NUT spot (CUpPressLands). The frames that have a NUT spot near
    // him are found first (CUpSpotAhead), and only the sticks whose walk ends on one of
    // those frames are played.
    std::vector<CUpPress> CUpPresses(const MarioState* marioState, const Object* pyramid, int16_t cameraYaw) const;
    // Whether the pyramid's next tilt makes a NUT spot near a Mario who stands at a place
    // on its top: on a line out toward the squish edge through him, or through a place
    // CUpReach to either side of him along the edge, the last place on the top is one the
    // tilt carries off it, with the floor there over 100 below. By the pyramid's model
    // (AirStep::Pyramid: the game's tilt, carry and floor test).
    static bool CUpSpotAhead(const BitfsScEndingMetrics::AirStep::Pyramid& model, float x, float y, float z, float outX, float outZ, float alongX, float alongZ);
    // Whether a press ends on a NUT spot, played without the game. From a Mario at a place
    // on the pyramid, in `action` at `speed` and `facing`: the press's frame with the stick
    // given, then the first-person slowdown while he is over CUpNutSpeed, then the tilt
    // after it. Every frame is the pyramid's tilt and carry in its model, then his speed
    // (CUpWalk, or 1 less) and his step on the ground in the game's arithmetic: four
    // quarter steps over the top's triangles (perform_ground_step). False where a tilt
    // is short of a full step, a step leaves the top, the walk is over CUpSpeed or does
    // not move him, or the tilt after the last frame leaves him on his floor. `facing` is
    // his facing before the press, and after the call the facing the press's walk left him.
    static bool CUpPressLands(BitfsScEndingMetrics::AirStep::Pyramid model, float x, float y, float z, uint32_t action, float speed, int16_t& facing, int16_t intendedYaw, float intendedMag);
    // The pyramid's next tilt in its model, with Mario its platform: he is carried, his
    // position changed in place. False where the tilt is short of a full step on the
    // normal's x or z, which the stage keeps no frame after (ValidateState).
    static bool CUpTilt(BitfsScEndingMetrics::AirStep::Pyramid& model, float& x, float& y, float& z);
    // Mario's speed and facing after one frame of a stick, from a stop, idle, a slowdown or
    // a walk, on a floor with the unit normal given: the stick's start of a walk
    // (set_mario_action_moving), the walk's speed and turn (update_walking_speed) and the
    // slope's part (apply_slope_accel). With no stick, a walk or a slowdown loses 1.
    static void CUpWalk(uint32_t action, float& speed, int16_t& facing, int16_t intendedYaw, float intendedMag, float normalX, float normalY, float normalZ);
    // One press played in the game, its frames written: the neutral frames, the press,
    // and neutral frames while he walks or slows down faster than CUpNutSpeed. True where
    // that ends on the last frame before the trick's fall, by the metric script
    // (cUpNutNext), and a fall from there has a catch (FallFrom). The caller reverts the
    // frames or keeps them.
    bool PlayCUpPress(const CUpPress& press);
    // The strain's frame, with the buttons given: B on a freefall frame is the dive in the air
    // (AirDive), which adds 15 to the forward speed, 48 at most, keeps the fall's vertical
    // speed and the facing, and leaves the stick's effect as in any air frame; the
    // maintainer's third example leaves a landing stop at 8 and dives in the air to 22,
    // along the edge, where a leave at 5 to 8 is overtaken by the sweep.
    bool StrainBack(uint16_t buttons = 0);
    bool AirDive();
    // Neutral frames stopped on the platform until the tilt across the squish edge has just
    // the steps the leave and the fall need (the time budget's frames left down to
    // LeaveFrames): the dive recover lands with the tilt still 0.30 across where the squish
    // cancels' leaves have 0.26 (the maintainer's run of 2026-10-13), and a fall from there
    // is covered by the sweep 45 under the top, where the game lands Mario back on it. The
    // sampled draws never strung the waiting frames together. False, the frames written,
    // when Mario is not stopped, leaves the platform, or was already at the budget.
    bool WaitForTilt();
    // From a stop near the squish edge: a one-frame stick toward the edge and the neutral
    // frames to the stop after it, the magnitude searched in the game for a stop the next
    // frame's carry takes off the platform with no step of Mario's own (a NUT spot: the
    // glossary; measured 2026-10-17, ROADMAP 4.11), then StrainBack's stick on that frame.
    // Two drops come sooner and are taken as well, each told by his vertical speed falling
    // on the frame. Where he stands on a NUT spot as the move begins, the next frame drops
    // him whatever is written on it, and it takes StrainBack's stick. Where the slowdown's
    // last frame begins on a NUT spot, the game drops him on that frame already, with no
    // stick on it: the move ends there, the fall begun. False, nothing written, when no
    // stop within reach falls.
    bool NutStop();
    // In the air beside the squish edge: among the sticks on the line in and out of the
    // platform, the gentlest that gives a frame with the pyramid Mario's platform, a hover
    // within the band of 4 over the top first, else a touch down on a NUT spot, which the
    // next frame drops him from; the pyramid tilts toward him on those frames (the
    // maintainer, 2026-10-17 and 2026-11-22). False, nothing written, when none does.
    bool NutLand();
    // Whether a grounded Mario is on a NUT spot: a neutral frame from here, played and
    // reverted, drops him with no step of his own. After the departure a landing anywhere
    // else ends the lineage (ValidateState).
    bool OnNutSpot();
    // The whole fall as one move, to a catch (the maintainer's fourth example, 2026-11-20;
    // searched since 2026-11-30, ROADMAP 4.27). Every fall from here is played in the air
    // model on a grid of sticks (BitfsScEndingMetrics::FallSearch), hover frames among
    // them, and the falls that end in a catch are collected: a frame after which the
    // pyramid squishes Mario where a push can cancel it. A fall may also dive: the search
    // plays B, the dive in the air, on any one of its frames (2026-12-05). The falls are
    // the metric script's on a frame the fall is the next move from, and searched for this
    // call on any other (FallFrom). One catch is drawn. First whether the fall dives, by the dive's weight (weightAirDive)
    // where it has catches both ways, and the frame it dives on, each frame as likely as
    // another. Then evenly over where along the squish edge the catches are and how fast
    // he is at them. Its sticks are played in the game, with B on the dive's frame. The
    // game is asked whether the next frame squishes him; a catch it refuses is dropped and
    // another drawn. The move ends on the catch, where the probe tries the bully. It looks
    // for no place and no speed of its own: what one departure has is what it draws from.
    // False, nothing written, when this fall has no catch. On the last frame before the
    // C-up NUT spot trick's fall (cUpNutNext) the move is the same: the falls begin with
    // the trick's own frame, and that frame is the first it plays.
    bool FallToCatch();
};
