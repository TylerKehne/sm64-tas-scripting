#pragma once
#include <cstdint>
#include <vector>
#include <Scattershot_BitfsScEnding.hpp>

// The export's probe (ROADMAP 4.31; docs/solutions-database.md, "The bully pushes are
// stored"): which pushes of the bully cancel a squish. The ending's probe stops at the first
// push that does, so a solution records only that one. This metric script plays them all.
//
// It is derived from the ending's metric script and used by the pipeline's export only. On
// the frame it is asked about, the frame before a squish, it plays every placement of the
// bully that CatchPlacements offers, each through the ending probe's own step for one
// placement (ProbeOnce), and records each with its number in the table of pushes and
// whether it cancels the squish (Cancels, the ending probe's own test). So the write into
// game memory is the ending probe's, through the same code and under the same rules: hard
// rule 1 allows it here as it does there (AGENTS.md).
//
// It reads nothing of the frames before the one it is asked about, so the ending's own
// status, which those frames build, is not computed. That status is not read either: this
// script's CustomStatus is its own.
class BitfsScEndingPushes : public BitfsScEndingMetrics
{
public:
    // A push's number in the table of pushes (bully_pushes): its distance's step times
    // AnglesPerStep, plus the angle of collision's HAU. The knockback reads only an angle's
    // HAU, its top 12 bits, so 4096 angles are all it tells apart.
    static constexpr int32_t AnglesPerStep = 4096;

    // One placement, played: the push, where the bully was written, whether the push
    // cancels the squish, and Mario after it, on the frame the probe reads.
    struct Push
    {
        int32_t number = -1;   // in the table of pushes
        int step = 0;          // the distance's step among the PushCount, 0 the shortest
        float distance = 0;    // how far the knockback moves Mario
        int16_t angle = 0;     // the angle of collision, the game's pushAngle
        float bullyX = 0;
        float bullyY = 0;
        float bullyZ = 0;
        int16_t bullyYaw = 0;  // the way the bully was written moving: along the push
        bool cancels = false;
        uint32_t action = 0;
        float speed = 0;
        float height = 0;
        int16_t faceYaw = 0;
        int32_t trackPlatformContact = -1; // the resource's record of Mario's last contact with the track platform after the push's frame (ProbeResult); -1 for none, or where the resource keeps none
    };

    class CustomScriptStatus
    {
    public:
        // The pyramid was Mario's platform on this frame. Nothing is played then: the game
        // would carry him with the pyramid before the bully touches him, so the angle of
        // collision would not be the one worked out here.
        bool onPlatform = false;
        std::vector<Push> played; // every placement CatchPlacements offers on this frame, in its order
    };
    CustomScriptStatus CustomStatus = CustomScriptStatus();

    BitfsScEndingPushes() = default;
    BitfsScEndingPushes(const BitfsScEndingArgs& args) : BitfsScEndingMetrics(args), _endingArgs(args) {}

    // From the stage's start frame on, as the ending's own. A top-level script records its
    // metric script at the frame the resource is on when it starts, which for a copy of the
    // game nothing has played yet is the movie's first, before Mario exists.
    bool validation() override { return BitfsScEndingMetrics::validation(); }
    bool execution() override;
    bool assertion() override { return true; }

    // The number of the push of a distance's step and an angle of collision.
    static int32_t Number(int step, int16_t angle) { return int32_t(step) * AnglesPerStep + int32_t(uint16_t(angle) >> 4); }

private:
    BitfsScEndingArgs _endingArgs; // the ending's arguments; its own are private to it
};
