#include <BitfsScEndingPushes.hpp>

#include <array>

bool BitfsScEndingPushes::execution()
{
    MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
    Object* objectPool = (Object*)(ReadState("gObjectPool"));
    Object* pyramid = &objectPool[_endingArgs.platform];

    // On the probe's frame the game moves the pyramid first, and carries Mario with it if it
    // was his platform. Then it finds which objects touch, and Mario's interactions run
    // before anything else moves him or the bully. Off the platform, as under the squish
    // edge, the bully's push therefore starts from Mario where he is now and the bully where
    // ProbeOnce writes it.
    CustomStatus.onPlatform = marioState->marioObj->platform == pyramid;
    if (CustomStatus.onPlatform || _endingArgs.bully < 0)
        return true;

    Object* bully = &objectPool[_endingArgs.bully];
    const float x = marioState->pos[0];
    const float y = marioState->pos[1];
    const float z = marioState->pos[2];
    const PushRange pushes = PushRange::Of(bully->hitboxRadius, bully->hurtboxRadius, marioState->marioObj);
    std::array<Placement, MaxPlacements> placements;
    const int count = CatchPlacements(NextFace(pyramid), _endingArgs.squishEdgeX, _endingArgs.squishEdgeZ, x, y, z, pushes, placements);
    if (count <= 0)
        return true;

    // The clean state of this frame, before any write: every placement's sandbox loads it
    // back, and nothing after this point saves (as in the ending's probe).
    Save();
    CustomStatus.played.reserve(size_t(count));
    for (int index = 0; index < count; index++)
    {
        const Placement& placement = placements[index];
        const float behind = pushes.longest - placement.push;
        const float offsetX = -placement.dirX * behind;
        const float offsetZ = -placement.dirZ * behind;
        const int16_t bullyYaw = atan2s(placement.dirZ, placement.dirX);
        const ProbeResult result = ProbeOnce(marioState, bully, offsetX, offsetZ, bullyYaw);

        // The bully where ProbeOnce writes it, in the same 32-bit floats, and the angle the
        // game's push_mario_out_of_object takes from Mario's offset from it: the decomp's
        // atan2s, of which the knockback keeps the HAU.
        Push push;
        push.bullyX = x + offsetX;
        push.bullyY = y;
        push.bullyZ = z + offsetZ;
        push.bullyYaw = bullyYaw;
        push.angle = atan2s(z - push.bullyZ, x - push.bullyX);
        push.step = placement.step;
        push.distance = placement.push;
        push.number = Number(placement.step, push.angle);
        push.cancels = Cancels(result);
        push.action = result.action;
        push.speed = result.speed;
        push.height = result.height;
        push.faceYaw = result.faceYaw;
        push.trackPlatformContact = result.trackPlatformContact;
        CustomStatus.played.push_back(push);
    }
    return true;
}
