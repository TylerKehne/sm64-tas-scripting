#include <doctest/doctest.h>
#include <BitFsObjects.hpp>
#include <BitfsCorner.hpp>
#include <LibSm64.hpp>
#include <MarioDeath.hpp>
#include <sm64/Camera.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/Trig.hpp>
#include <sm64/Types.hpp>
#include <tasfw/Inputs.hpp>
#include <tasfw/M64.hpp>

#include "libsm64_env.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

// ROADMAP 4.13: the parity harness. Two resources from the same state take the same inputs
// every frame, and after each, everything the search reads of the game is compared: Mario
// (every value field of gMarioStates, his object's fields, his platform, and the floor,
// ceiling and wall under, over and beside him), the objects of the pyramid corner (slots
// 84, 83, 85 and 27: their fields and their transform), the camera, the global timer and
// the RNG seed. Identical after every frame of a fuzz that walks, dives and falls from the
// anchor frame, or the second resource is not the game for the search's purposes: a
// mismatch is a bug, never a rate (AGENTS.md, hard rule 1). Pointers are compared as what
// they point at (a pool slot, a surface's fields), since two instances of the game live at
// different addresses; an object's rawData holds no pointer on this build (ptrData is
// separate), so it is compared whole.
//
// The pairs: the game against a second copy of itself first (the comparator must find
// nothing between two copies of the DLL, or it compares something that is not state), then
// the game against the game with every object but the corner's unloaded, the cut that
// `dllcheck --keep-objects` measures at 2.4x on a frame; then the game against the corner
// resource, BitfsCorner, under neutral inputs (the stationary frame) and under the fuzz. For
// that pair what the corner does not model is left out: the camera's position and focus
// (its yaw is what Mario's inputs read, and the corner holds it), and the particles (Mario's
// oActiveParticleFlags follows objects the corner does not spawn). A frame the corner
// refuses (a reach into what it has not got) ends the run and is reported with where.
//
// The fuzz: segments of up to 150 frames from a save at the anchor, each ending early on
// the frame Mario touches the lava (the search's boundary, so the fuzz's: past it the boosts
// carry him across the lava sea, out of the corner), both resources loaded back between them
// so the cut stays cut, the stick a random walk with B presses and the odd Z, never A (the
// setup is an ABC run) and never a C button (the camera mode turns on them, and the corner
// refuses them); 6,000 frames by default, TASFW_PARITY_FRAMES the total for a long run. The
// game pairs need two DLL copies (res/sm64_jp_0.dll and sm64_jp_1.dll) and skip without the
// second. The test drives the resources directly, as the other tests whose subject is the
// resource do (hard rule 9).
//
// The second input set: solution movies (the fixer's dive and rollout, the oscillations'
// turnarounds, the ending's leaves with their C-up), inputs a random walk seldom makes.
// The pipeline wrote them into analysis/m64 until 2026-12-07; the database viewer and
// scripts/sc_db.py m64 make them since. Every movie under TASFW_PARITY_MOVIES (analysis/m64, which
// scripts/test.ps1 names when it is there) is played on the corner and on the game cut to
// the corner's objects, from the earliest frame any of them leaves the source movie, and
// compared after every frame; TASFW_PARITY_MOVIE_LIMIT says how many (40 unless set, 0 for
// all). A movie is played to its end, or to the first frame on which Mario is dying
// (MarioDeath::IsDying): the game then plays the death out and reloads the level, which the
// corner refuses. A movie made from the solutions database ends with five seconds of no
// input after the squish (ExportRow), in which Mario can land in the lava and die. The
// cut, not the whole game, because the way onto the pyramid passes a yellow coin (slot 23)
// the corner has not got: on the whole game it changes Mario's coin count and heals him,
// nothing the search reads. That the coin is all the whole game adds along the movies is
// its own case: the whole game with its yellow coins unloaded against the cut game,
// everything compared, on the same movies.

using namespace tasfw::tests;

namespace
{
	// A value field of a game struct: where it is, how to read it, how many elements.
	struct FieldSpec
	{
		enum Kind { Float, Signed, Unsigned };
		const char* name;
		size_t offset;
		size_t elemSize;
		size_t count;
		Kind kind;
	};

	// MarioState without its pointers (wall, ceil, floor, the objects, the area, the
	// controller, the animation: compared through what they point at, or not state).
	const FieldSpec MarioFields[] = {
		{"unk00", offsetof(MarioState, unk00), 2, 1, FieldSpec::Unsigned},
		{"input", offsetof(MarioState, input), 2, 1, FieldSpec::Unsigned},
		{"flags", offsetof(MarioState, flags), 4, 1, FieldSpec::Unsigned},
		{"particleFlags", offsetof(MarioState, particleFlags), 4, 1, FieldSpec::Unsigned},
		{"action", offsetof(MarioState, action), 4, 1, FieldSpec::Unsigned},
		{"prevAction", offsetof(MarioState, prevAction), 4, 1, FieldSpec::Unsigned},
		{"terrainSoundAddend", offsetof(MarioState, terrainSoundAddend), 4, 1, FieldSpec::Unsigned},
		{"actionState", offsetof(MarioState, actionState), 2, 1, FieldSpec::Unsigned},
		{"actionTimer", offsetof(MarioState, actionTimer), 2, 1, FieldSpec::Unsigned},
		{"actionArg", offsetof(MarioState, actionArg), 4, 1, FieldSpec::Unsigned},
		{"intendedMag", offsetof(MarioState, intendedMag), 4, 1, FieldSpec::Float},
		{"intendedYaw", offsetof(MarioState, intendedYaw), 2, 1, FieldSpec::Signed},
		{"invincTimer", offsetof(MarioState, invincTimer), 2, 1, FieldSpec::Signed},
		{"framesSinceA", offsetof(MarioState, framesSinceA), 1, 1, FieldSpec::Unsigned},
		{"framesSinceB", offsetof(MarioState, framesSinceB), 1, 1, FieldSpec::Unsigned},
		{"wallKickTimer", offsetof(MarioState, wallKickTimer), 1, 1, FieldSpec::Unsigned},
		{"doubleJumpTimer", offsetof(MarioState, doubleJumpTimer), 1, 1, FieldSpec::Unsigned},
		{"faceAngle", offsetof(MarioState, faceAngle), 2, 3, FieldSpec::Signed},
		{"angleVel", offsetof(MarioState, angleVel), 2, 3, FieldSpec::Signed},
		{"slideYaw", offsetof(MarioState, slideYaw), 2, 1, FieldSpec::Signed},
		{"twirlYaw", offsetof(MarioState, twirlYaw), 2, 1, FieldSpec::Signed},
		{"pos", offsetof(MarioState, pos), 4, 3, FieldSpec::Float},
		{"vel", offsetof(MarioState, vel), 4, 3, FieldSpec::Float},
		{"forwardVel", offsetof(MarioState, forwardVel), 4, 1, FieldSpec::Float},
		{"slideVelX", offsetof(MarioState, slideVelX), 4, 1, FieldSpec::Float},
		{"slideVelZ", offsetof(MarioState, slideVelZ), 4, 1, FieldSpec::Float},
		{"ceilHeight", offsetof(MarioState, ceilHeight), 4, 1, FieldSpec::Float},
		{"floorHeight", offsetof(MarioState, floorHeight), 4, 1, FieldSpec::Float},
		{"floorAngle", offsetof(MarioState, floorAngle), 2, 1, FieldSpec::Signed},
		{"waterLevel", offsetof(MarioState, waterLevel), 2, 1, FieldSpec::Signed},
		{"collidedObjInteractTypes", offsetof(MarioState, collidedObjInteractTypes), 4, 1, FieldSpec::Unsigned},
		{"numCoins", offsetof(MarioState, numCoins), 2, 1, FieldSpec::Signed},
		{"numStars", offsetof(MarioState, numStars), 2, 1, FieldSpec::Signed},
		{"numKeys", offsetof(MarioState, numKeys), 1, 1, FieldSpec::Signed},
		{"numLives", offsetof(MarioState, numLives), 1, 1, FieldSpec::Signed},
		{"health", offsetof(MarioState, health), 2, 1, FieldSpec::Signed},
		{"unkB0", offsetof(MarioState, unkB0), 2, 1, FieldSpec::Signed},
		{"hurtCounter", offsetof(MarioState, hurtCounter), 1, 1, FieldSpec::Unsigned},
		{"healCounter", offsetof(MarioState, healCounter), 1, 1, FieldSpec::Unsigned},
		{"squishTimer", offsetof(MarioState, squishTimer), 1, 1, FieldSpec::Unsigned},
		{"fadeWarpOpacity", offsetof(MarioState, fadeWarpOpacity), 1, 1, FieldSpec::Unsigned},
		{"capTimer", offsetof(MarioState, capTimer), 2, 1, FieldSpec::Unsigned},
		{"prevNumStarsForDialog", offsetof(MarioState, prevNumStarsForDialog), 2, 1, FieldSpec::Signed},
		{"peakHeight", offsetof(MarioState, peakHeight), 4, 1, FieldSpec::Float},
		{"quicksandDepth", offsetof(MarioState, quicksandDepth), 4, 1, FieldSpec::Float},
		{"unkC4", offsetof(MarioState, unkC4), 4, 1, FieldSpec::Float},
	};

	// An object's value fields beside its rawData: its graph node's position, angle, scale
	// and animation (the frame and timer an action's end is read from), the flags, the
	// behavior stack's depth and delay, the hitboxes and the transform (the pyramid's is its
	// surfaces' frame).
	const FieldSpec ObjectFields[] = {
		{"gfx.angle", offsetof(Object, header.gfx.angle), 2, 3, FieldSpec::Signed},
		{"gfx.pos", offsetof(Object, header.gfx.pos), 4, 3, FieldSpec::Float},
		{"gfx.scale", offsetof(Object, header.gfx.scale), 4, 3, FieldSpec::Float},
		{"gfx.animInfo.animID", offsetof(Object, header.gfx.animInfo.animID), 2, 1, FieldSpec::Signed},
		{"gfx.animInfo.animYTrans", offsetof(Object, header.gfx.animInfo.animYTrans), 2, 1, FieldSpec::Signed},
		{"gfx.animInfo.animFrame", offsetof(Object, header.gfx.animInfo.animFrame), 2, 1, FieldSpec::Signed},
		{"gfx.animInfo.animTimer", offsetof(Object, header.gfx.animInfo.animTimer), 2, 1, FieldSpec::Unsigned},
		{"gfx.animInfo.animFrameAccelAssist", offsetof(Object, header.gfx.animInfo.animFrameAccelAssist), 4, 1, FieldSpec::Signed},
		{"gfx.animInfo.animAccel", offsetof(Object, header.gfx.animInfo.animAccel), 4, 1, FieldSpec::Signed},
		{"activeFlags", offsetof(Object, activeFlags), 2, 1, FieldSpec::Signed},
		{"numCollidedObjs", offsetof(Object, numCollidedObjs), 2, 1, FieldSpec::Signed},
		{"collidedObjInteractTypes", offsetof(Object, collidedObjInteractTypes), 4, 1, FieldSpec::Unsigned},
		{"bhvStackIndex", offsetof(Object, bhvStackIndex), 4, 1, FieldSpec::Unsigned},
		{"bhvDelayTimer", offsetof(Object, bhvDelayTimer), 2, 1, FieldSpec::Signed},
		{"respawnInfoType", offsetof(Object, respawnInfoType), 2, 1, FieldSpec::Signed},
		{"hitboxRadius", offsetof(Object, hitboxRadius), 4, 1, FieldSpec::Float},
		{"hitboxHeight", offsetof(Object, hitboxHeight), 4, 1, FieldSpec::Float},
		{"hurtboxRadius", offsetof(Object, hurtboxRadius), 4, 1, FieldSpec::Float},
		{"hurtboxHeight", offsetof(Object, hurtboxHeight), 4, 1, FieldSpec::Float},
		{"hitboxDownOffset", offsetof(Object, hitboxDownOffset), 4, 1, FieldSpec::Float},
		{"transform", offsetof(Object, transform), 4, 16, FieldSpec::Float},
	};

	// A surface without its object pointer (compared as a slot beside it).
	const FieldSpec SurfaceFields[] = {
		{"type", offsetof(Surface, type), 2, 1, FieldSpec::Signed},
		{"force", offsetof(Surface, force), 2, 1, FieldSpec::Signed},
		{"flags", offsetof(Surface, flags), 1, 1, FieldSpec::Signed},
		{"room", offsetof(Surface, room), 1, 1, FieldSpec::Signed},
		{"lowerY", offsetof(Surface, lowerY), 2, 1, FieldSpec::Signed},
		{"upperY", offsetof(Surface, upperY), 2, 1, FieldSpec::Signed},
		{"vertex1", offsetof(Surface, vertex1), 2, 3, FieldSpec::Signed},
		{"vertex2", offsetof(Surface, vertex2), 2, 3, FieldSpec::Signed},
		{"vertex3", offsetof(Surface, vertex3), 2, 3, FieldSpec::Signed},
		{"normal", offsetof(Surface, normal), 4, 3, FieldSpec::Float},
		{"originOffset", offsetof(Surface, originOffset), 4, 1, FieldSpec::Float},
	};

	const FieldSpec CameraFields[] = {
		{"mode", offsetof(Camera, mode), 1, 1, FieldSpec::Unsigned},
		{"defMode", offsetof(Camera, defMode), 1, 1, FieldSpec::Unsigned},
		{"yaw", offsetof(Camera, yaw), 2, 1, FieldSpec::Signed},
		{"focus", offsetof(Camera, focus), 4, 3, FieldSpec::Float},
		{"pos", offsetof(Camera, pos), 4, 3, FieldSpec::Float},
		{"areaCenX", offsetof(Camera, areaCenX), 4, 1, FieldSpec::Float},
		{"areaCenZ", offsetof(Camera, areaCenZ), 4, 1, FieldSpec::Float},
		{"cutscene", offsetof(Camera, cutscene), 1, 1, FieldSpec::Unsigned},
		{"nextYaw", offsetof(Camera, nextYaw), 2, 1, FieldSpec::Signed},
		{"doorStatus", offsetof(Camera, doorStatus), 1, 1, FieldSpec::Unsigned},
		{"areaCenY", offsetof(Camera, areaCenY), 4, 1, FieldSpec::Float},
	};
	const FieldSpec CameraYawField[] = {
		{"yaw", offsetof(Camera, yaw), 2, 1, FieldSpec::Signed},
	};

	// The rawData index of oActiveParticleFlags, found through the accessor itself.
	size_t ActiveParticleFlagsIndex()
	{
		Object probe{};
		probe.oActiveParticleFlags = 0x5EEDF1A6;
		for (size_t i = 0; i < std::size(probe.rawData.asU32); i++)
			if (probe.rawData.asU32[i] == 0x5EEDF1A6)
				return i;
		return size_t(-1);
	}

	// What a comparison leaves out, for a pair whose second resource does not model it.
	struct Options
	{
		bool cameraYawOnly = false;	 // the corner holds the camera; its yaw is what Mario reads
		bool particles = true;		 // false: Mario's oActiveParticleFlags, which follows particle objects
		bool unmodelledAbsent = false; // a pointer to an object outside the compared set (and Mario) counts as null
		// Mario's wall compared only as set or not. The game refreshes his floor and ceiling
		// every frame, but his wall only when he takes a step, so a standing Mario keeps a
		// pointer into the objects' triangles as some earlier frame loaded them. Every action
		// reads the wall after a step of the same frame, so what an old pointer points at
		// changes nothing. Between two resources that load different objects it can differ.
		bool wallAsSetOnly = false;
		// A refusal whose message contains this ends the segment rather than the run: what
		// the corner declines by design and the search never reaches (the bully's death,
		// which spawns smoke and a coin), so the fuzz goes on from the anchor.
		const char* refusalEndsSegment = nullptr;
	};

	// What the search reads of the game, through the resource's addr() as a script would
	// (the pointers cached once, as ReadState's contract asks).
	struct GameView
	{
		Object* pool = nullptr;
		MarioState* mario = nullptr;
		Camera* camera = nullptr;
		const uint32_t* globalTimer = nullptr;
		const uint16_t* randomSeed = nullptr; // null on a build that does not export it
		const int16_t* cameraMovementFlags = nullptr; // gCameraMovementFlags, the C-up mode's flag among them; null likewise

		template <class TResource>
		static GameView Read(TResource& resource)
		{
			GameView v;
			v.pool = static_cast<Object*>(resource.addr("gObjectPool"));
			v.mario = *static_cast<MarioState**>(resource.addr("gMarioState"));
			v.camera = *static_cast<Camera**>(resource.addr("gCamera"));
			v.globalTimer = static_cast<const uint32_t*>(resource.addr("gGlobalTimer"));
			try
			{
				v.randomSeed = static_cast<const uint16_t*>(resource.addr("gRandomSeed16"));
			}
			catch (const std::exception&)
			{
				v.randomSeed = nullptr;
			}
			try
			{
				v.cameraMovementFlags = static_cast<const int16_t*>(resource.addr("gCameraMovementFlags"));
			}
			catch (const std::exception&)
			{
				v.cameraMovementFlags = nullptr;
			}
			return v;
		}

		// A pool pointer as its slot: -1 for null, -2 for a pointer outside the pool.
		int Slot(const Object* o) const
		{
			if (o == nullptr)
				return -1;
			std::ptrdiff_t i = o - pool;
			return (i >= 0 && i < LibSm64ObjectPoolCapacity && pool + i == o) ? int(i) : -2;
		}
	};

	// The first difference between two views as one line, or empty.
	class Parity
	{
	public:
		// What a comparison is of: the objects compared, Mario's slot, and the options.
		struct Context
		{
			std::initializer_list<int> objects;
			int marioSlot;
			Options options;
			bool Modelled(int slot) const
			{
				return slot == marioSlot || std::find(objects.begin(), objects.end(), slot) != objects.end();
			}
		};

		static std::string Diff(const GameView& a, const GameView& b, std::initializer_list<int> objects, const Options& options)
		{
			std::string out;
			Context c{objects, a.Slot(a.mario->marioObj), options};
			if (Fields("mario", MarioFields, std::size(MarioFields), a.mario, b.mario, out))
				return out;
			if (Slot("mario.marioObj", a, b, a.mario->marioObj, b.mario->marioObj, c, out)
				|| Slot("mario.interactObj", a, b, a.mario->interactObj, b.mario->interactObj, c, out)
				|| Slot("mario.usedObj", a, b, a.mario->usedObj, b.mario->usedObj, c, out)
				|| Slot("mario.riddenObj", a, b, a.mario->riddenObj, b.mario->riddenObj, c, out)
				|| Slot("mario.heldObj", a, b, a.mario->heldObj, b.mario->heldObj, c, out))
				return out;
			if (SurfaceAt("mario.floor", a, b, a.mario->floor, b.mario->floor, c, out)
				|| SurfaceAt("mario.ceil", a, b, a.mario->ceil, b.mario->ceil, c, out))
				return out;
			if (options.wallAsSetOnly ? Value("mario.wall is set", a.mario->wall != nullptr, b.mario->wall != nullptr, out)
									  : SurfaceAt("mario.wall", a, b, a.mario->wall, b.mario->wall, c, out))
				return out;
			if (a.mario->marioObj != nullptr && b.mario->marioObj != nullptr
				&& ObjectAt("mario.marioObj", a, b, *a.mario->marioObj, *b.mario->marioObj, c, out))
				return out;
			for (int slot : objects)
			{
				char name[32];
				std::snprintf(name, sizeof(name), "obj%d", slot);
				if (ObjectAt(name, a, b, a.pool[slot], b.pool[slot], c, out))
					return out;
			}
			if (options.cameraYawOnly ? Fields("camera", CameraYawField, std::size(CameraYawField), a.camera, b.camera, out)
									  : Fields("camera", CameraFields, std::size(CameraFields), a.camera, b.camera, out))
				return out;
			if (Value("gGlobalTimer", (long long)*a.globalTimer, (long long)*b.globalTimer, out))
				return out;
			if (a.randomSeed != nullptr && b.randomSeed != nullptr
				&& Value("gRandomSeed16", (long long)*a.randomSeed, (long long)*b.randomSeed, out))
				return out;
			if (a.cameraMovementFlags != nullptr && b.cameraMovementFlags != nullptr
				&& Value("gCameraMovementFlags", (long long)*a.cameraMovementFlags, (long long)*b.cameraMovementFlags, out))
				return out;
			return out;
		}

	private:
		static bool Value(const char* name, long long x, long long y, std::string& out)
		{
			if (x == y)
				return false;
			char buf[192];
			std::snprintf(buf, sizeof(buf), "%s: %lld vs %lld", name, x, y);
			out = buf;
			return true;
		}

		// One element of a field read as the kind says, for the message.
		static std::string Element(const FieldSpec& f, const void* base, size_t i)
		{
			const unsigned char* p = static_cast<const unsigned char*>(base) + f.offset + i * f.elemSize;
			char buf[64];
			if (f.kind == FieldSpec::Float)
			{
				float v;
				std::memcpy(&v, p, 4);
				std::snprintf(buf, sizeof(buf), "%.9g", double(v));
			}
			else
			{
				unsigned long long u = 0;
				std::memcpy(&u, p, f.elemSize); // little-endian, as the game's x64 build is
				if (f.kind == FieldSpec::Signed)
				{
					long long s = (long long)(u << (64 - 8 * f.elemSize)) >> (64 - 8 * f.elemSize);
					std::snprintf(buf, sizeof(buf), "%lld", s);
				}
				else
					std::snprintf(buf, sizeof(buf), "0x%llX", u);
			}
			return buf;
		}

		// Every element of every field, bit for bit; the first that differs names the line.
		static bool Fields(const char* prefix, const FieldSpec* specs, size_t n, const void* a, const void* b, std::string& out)
		{
			for (size_t k = 0; k < n; k++)
			{
				const FieldSpec& f = specs[k];
				for (size_t i = 0; i < f.count; i++)
				{
					const unsigned char* x = static_cast<const unsigned char*>(a) + f.offset + i * f.elemSize;
					const unsigned char* y = static_cast<const unsigned char*>(b) + f.offset + i * f.elemSize;
					if (std::memcmp(x, y, f.elemSize) == 0)
						continue;
					char buf[256];
					if (f.count > 1)
						std::snprintf(buf, sizeof(buf), "%s.%s[%zu]: %s vs %s", prefix, f.name, i, Element(f, a, i).c_str(), Element(f, b, i).c_str());
					else
						std::snprintf(buf, sizeof(buf), "%s.%s: %s vs %s", prefix, f.name, Element(f, a, i).c_str(), Element(f, b, i).c_str());
					out = buf;
					return true;
				}
			}
			return false;
		}

		// Two object pointers as slots; a slot outside the compared set counts as none when the
		// second resource does not model it (the game keeps, say, the last object Mario touched).
		static bool Slot(const char* name, const GameView& a, const GameView& b, const Object* x, const Object* y, const Context& c, std::string& out)
		{
			int sa = a.Slot(x);
			int sb = b.Slot(y);
			if (c.options.unmodelledAbsent)
			{
				if (sa >= 0 && !c.Modelled(sa))
					sa = -1;
				if (sb >= 0 && !c.Modelled(sb))
					sb = -1;
			}
			return Value(name, sa, sb, out);
		}

		static bool ObjectAt(const char* name, const GameView& a, const GameView& b, const Object& x, const Object& y, const Context& c, std::string& out)
		{
			static const size_t particleFlags = ActiveParticleFlagsIndex();
			for (size_t i = 0; i < std::size(x.rawData.asU32); i++)
			{
				if (x.rawData.asU32[i] == y.rawData.asU32[i])
					continue;
				if (!c.options.particles && i == particleFlags)
					continue;
				char buf[192];
				std::snprintf(buf, sizeof(buf), "%s.rawData[0x%02zX]: 0x%08X (%.9g) vs 0x%08X (%.9g)", name, i,
					unsigned(x.rawData.asU32[i]), double(x.rawData.asF32[i]), unsigned(y.rawData.asU32[i]), double(y.rawData.asF32[i]));
				out = buf;
				return true;
			}
			if (Fields(name, ObjectFields, std::size(ObjectFields), &x, &y, out))
				return true;
			std::string platform = std::string(name) + ".platform";
			std::string parent = std::string(name) + ".parentObj";
			return Slot(platform.c_str(), a, b, x.platform, y.platform, c, out)
				|| Slot(parent.c_str(), a, b, x.parentObj, y.parentObj, c, out);
		}

		static bool SurfaceAt(const char* name, const GameView& a, const GameView& b, const Surface* x, const Surface* y, const Context& c, std::string& out)
		{
			if (Value((std::string(name) + " is set").c_str(), x != nullptr, y != nullptr, out))
				return true;
			if (x == nullptr)
				return false;
			if (Fields(name, SurfaceFields, std::size(SurfaceFields), x, y, out))
				return true;
			return Slot((std::string(name) + ".object").c_str(), a, b, x->object, y->object, c, out);
		}
	};

	// The fuzz's inputs: the stick a random walk (a new direction one frame in seven, a
	// third of them neutral, the magnitude with it), B one frame in twenty, Z one in fifty,
	// C-up one in fifty (the camera's C-up mode: Mario brakes into it from a walk, stands
	// looking in it, and leaves it on B), a pause one in fifty (START, then the three
	// frames the game does not update the level on: neutral, START again to close the
	// menu, neutral; the stick neutral through them, since a stick pushed on the menu's
	// frame moves its cursor to the exit from the course when Mario stands idle, which the
	// corner refuses; ROADMAP 4.22), never A and never another C button (they turn or zoom
	// the camera, which the corner refuses). The generator's raw words rather than a
	// distribution, so the sequence is the same on every standard library.
	struct FuzzInputs
	{
		int pauseStep = 0; // frames of a pause sequence still to write
		Inputs operator()(std::mt19937& rng, const Inputs& previous)
		{
		auto pct = [&]() { return int(rng() % 100); };
		if (pauseStep > 0)
		{
			pauseStep--;
			return Inputs(pauseStep == 1 ? Buttons::START : 0, 0, 0);
		}
		int8_t x = previous.stick_x;
		int8_t y = previous.stick_y;
		if (pct() < 15)
		{
			if (pct() < 33)
				x = y = 0;
			else
			{
				double angle = double(rng() % 3600) * (3.14159265358979323846 / 1800.0);
				double magnitude = double(8 + rng() % 113);
				x = int8_t(std::lround(magnitude * std::cos(angle)));
				y = int8_t(std::lround(magnitude * std::sin(angle)));
			}
		}
		uint16_t buttons = 0;
		if (pct() < 5)
			buttons |= Buttons::B;
		if (pct() < 2)
			buttons |= Buttons::Z;
		if (pct() < 2)
			buttons |= Buttons::C_UP;
		if (pct() < 2)
		{
			buttons |= Buttons::START;
			pauseStep = 3;
		}
		return Inputs(buttons, x, y);
		}
	};

	// The stationary frame: nothing pressed, so Mario stands where he is.
	Inputs NeutralInputs(std::mt19937&, const Inputs&)
	{
		return Inputs();
	}

	struct ParityRun
	{
		int segments = 0;
		int frames = 0;
		int framesOnPyramid = 0;   // Mario's platform is slot 84
		int framesOnTrackPlatform = 0; // Mario's platform is slot 85
		int framesAtTrackPlatform = 0; // his floor, wall or ceiling at the frame's end is one of its triangles
		int framesAirborne = 0;
		int framesOnLedge = 0;	   // Mario hangs from a ledge he grabbed, or climbs it
		int framesAsleep = 0;	   // he falls asleep, or sleeps
		int framesLyingAsleep = 0; // of those, the frames he sleeps lying down, the last of sleep's three parts
		int segmentsReloaded = 0;  // slot 84 stopped being the pyramid: Mario died and the level reloaded
		int segmentsEndedInLava = 0;
		int segmentsEndedByRefusal = 0; // the refusal the options let end a segment
		int framesCameraTurned = 0; // the camera's yaw is not the anchor's (the resource of 4.13 holds it constant)
		int pausePresses = 0;       // START presses the fuzz wrote, each the start or the end of a pause (ROADMAP 4.22)
		std::string mismatch;      // the first difference and where, or empty
		std::string refusal;       // what the second resource refused to run, and where, or empty
	};

	void NoSetup(std::mt19937&, GameView&, GameView&);

	// Whether Mario's floor, wall or ceiling, as the game leaves them at a frame's end, is
	// one of the track platform's triangles.
	bool AtTrackPlatform(const GameView& v)
	{
		for (const Surface* surface : { v.mario->floor, v.mario->wall, v.mario->ceil })
			if (surface != nullptr && v.Slot(surface->object) == 85)
				return true;
		return false;
	}

	// The fuzz from the state both resources are in: segments of `segmentFrames` from a
	// save of it, every frame compared, the save loaded back between segments; `setup`
	// writes a segment's start on both sides after the load (the bully's placement).
	template <class TA, class TB, class TInputs, class TSetup = void (*)(std::mt19937&, GameView&, GameView&)>
	ParityRun Fuzz(TA& a, TB& b, int totalFrames, int segmentFrames, std::initializer_list<int> objects, const Options& options, TInputs inputsFor,
		TSetup setup = NoSetup)
	{
		GameView va = GameView::Read(a);
		GameView vb = GameView::Read(b);
		const void* pyramidBehavior = va.pool[84].behavior;
		const int16_t anchorYaw = va.camera->yaw;
		int64_t slotA = a.SaveState();
		int64_t slotB = b.SaveState();
		std::mt19937 rng(20261011u);
		ParityRun run;
		while (run.frames < totalFrames && run.mismatch.empty() && run.refusal.empty())
		{
			setup(rng, va, vb);
			Inputs inputs;
			bool reloaded = false;
			// A fresh copy of the generator each segment: a pause sequence cut by the segment's
			// end would otherwise go on from the reloaded save, its closing press opening a pause.
			TInputs segmentInputs = inputsFor;
			for (int f = 0; f < segmentFrames && run.frames < totalFrames; f++, run.frames++)
			{
				inputs = segmentInputs(rng, inputs);
				run.pausePresses += (inputs.buttons & Buttons::START) != 0;
				a.setInputs(inputs);
				a.FrameAdvance();
				b.setInputs(inputs);
				try
				{
					b.FrameAdvance();
				}
				catch (const std::exception& e)
				{
					if (options.refusalEndsSegment != nullptr && std::string(e.what()).find(options.refusalEndsSegment) != std::string::npos)
					{
						run.segmentsEndedByRefusal++;
						run.frames++;
						break;
					}
					char buf[400];
					std::snprintf(buf, sizeof(buf), "segment %d, frame %lld (%d into the segment), inputs 0x%04X (%d, %d), Mario at (%.9g, %.9g, %.9g) in 0x%08X: %s",
						run.segments, (long long)a.getCurrentFrame(), f + 1, unsigned(inputs.buttons), int(inputs.stick_x), int(inputs.stick_y),
						double(va.mario->pos[0]), double(va.mario->pos[1]), double(va.mario->pos[2]), unsigned(va.mario->action), e.what());
					run.refusal = buf;
					break;
				}
				if (va.mario->marioObj != nullptr && va.Slot(va.mario->marioObj->platform) == 84)
					run.framesOnPyramid++;
				if (va.mario->marioObj != nullptr && va.Slot(va.mario->marioObj->platform) == 85)
					run.framesOnTrackPlatform++;
				if (AtTrackPlatform(va))
					run.framesAtTrackPlatform++;
				if (va.mario->action & ACT_FLAG_AIR)
					run.framesAirborne++;
				if (va.mario->action == ACT_LEDGE_GRAB || (va.mario->action >= ACT_LEDGE_CLIMB_SLOW_1 && va.mario->action <= ACT_LEDGE_CLIMB_FAST))
					run.framesOnLedge++;
				if (va.mario->action == ACT_START_SLEEPING || va.mario->action == ACT_SLEEPING)
					run.framesAsleep++;
				if (va.mario->action == ACT_SLEEPING && va.mario->actionState == 2)
					run.framesLyingAsleep++;
				if (va.camera->yaw != anchorYaw)
					run.framesCameraTurned++;
				reloaded = reloaded || va.pool[84].behavior != pyramidBehavior;
				std::string diff = Parity::Diff(va, vb, objects, options);
				if (!diff.empty())
				{
					char buf[400];
					std::snprintf(buf, sizeof(buf), "segment %d, frame %lld (%d into the segment), inputs 0x%04X (%d, %d), Mario at (%.9g, %.9g, %.9g) in 0x%08X: %s",
						run.segments, (long long)a.getCurrentFrame(), f + 1, unsigned(inputs.buttons), int(inputs.stick_x), int(inputs.stick_y),
						double(va.mario->pos[0]), double(va.mario->pos[1]), double(va.mario->pos[2]), unsigned(va.mario->action), diff.c_str());
					run.mismatch = buf;
					break;
				}
				// The lava is the search's boundary (a shot that touches it is dead), so it is
				// the fuzz's: compared on the frame it is touched, then the segment ends. Past
				// it the boosts carry Mario across the lava sea, where the whole game has
				// floors the cut one has not (the sinking platforms, 3,000 units from the
				// corner), which the first million-frame run found.
				if (va.mario->action == ACT_LAVA_BOOST)
				{
					run.segmentsEndedInLava++;
					run.frames++;
					break;
				}
			}
			run.segments++;
			run.segmentsReloaded += reloaded;
			a.LoadState(slotA);
			b.LoadState(slotB);
		}
		a.DisposeState(slotA);
		b.DisposeState(slotB);
		return run;
	}

	// Every active object but the listed slots and Mario deactivated the way
	// obj_mark_for_deletion does it; the game unloads them at the end of the next update.
	int UnloadAllBut(LibSm64& resource, std::initializer_list<int> keep)
	{
		GameView v = GameView::Read(resource);
		int unloaded = 0;
		for (int i = 0; i < LibSm64ObjectPoolCapacity; i++)
		{
			Object& o = v.pool[i];
			if (o.activeFlags == 0 || &o == v.mario->marioObj || std::find(keep.begin(), keep.end(), i) != keep.end())
				continue;
			o.activeFlags = 0; // ACTIVE_FLAG_DEACTIVATED
			unloaded++;
		}
		return unloaded;
	}

	int ActiveObjects(LibSm64& resource)
	{
		GameView v = GameView::Read(resource);
		int active = 0;
		for (int i = 0; i < LibSm64ObjectPoolCapacity; i++)
			active += v.pool[i].activeFlags != 0;
		return active;
	}

	// The bully placed on Mario the way the ending's squish probe places it
	// (BitfsScEndingMetrics::ProbeOnce): `behind` units from him, against the direction
	// `yaw` (his facing turned by an offset), moving that way at `speed` in the action
	// given (its knockback, which pushes, or its chase). The same writes on both views.
	constexpr int32_t BullyActChaseMario = 1; // BULLY_ACT_CHASE_MARIO, object_constants.h
	constexpr int32_t BullyActKnockback = 2;  // BULLY_ACT_KNOCKBACK
	void PlaceBully(GameView& v, float behind, int16_t yawOffset, float speed, int32_t action)
	{
		Object& bully = v.pool[27];
		int16_t yaw = int16_t(v.mario->faceAngle[1] + yawOffset);
		float dirX = sins(yaw);
		float dirZ = coss(yaw);
		bully.oPosX = v.mario->pos[0] - dirX * behind;
		bully.oPosY = v.mario->pos[1];
		bully.oPosZ = v.mario->pos[2] - dirZ * behind;
		bully.oBullyPrevX = bully.oPosX;
		bully.oBullyPrevY = bully.oPosY;
		bully.oBullyPrevZ = bully.oPosZ;
		bully.oVelX = 0.0f;
		bully.oVelY = 0.0f;
		bully.oVelZ = 0.0f;
		bully.oForwardVel = speed;
		bully.oMoveAngleYaw = yaw;
		bully.oFaceAngleYaw = yaw;
		bully.oAction = action;
		bully.oBullyKBTimerAndMinionKOCounter = 0;
		bully.oInteractStatus = 0;
		bully.oIntangibleTimer = 0;
	}

	// A segment's placement of the bully, drawn from the fuzz's generator: 40 to 200 units
	// away, up to a quarter turn off Mario's facing either way, at up to the probe's speed,
	// pushing or chasing.
	void PlaceBullyAtRandom(std::mt19937& rng, GameView& a, GameView& b)
	{
		float behind = 40.0f + float(rng() % 161);
		int16_t yawOffset = int16_t(int(rng() % 0x8000) - 0x4000);
		float speed = float(rng() % 101);
		int32_t action = rng() % 2 ? BullyActKnockback : BullyActChaseMario;
		PlaceBully(a, behind, yawOffset, speed, action);
		PlaceBully(b, behind, yawOffset, speed, action);
	}

	// The track platform put beside Mario, drawn from the fuzz's generator: its position up
	// to 400 units from his on x and z, and from 300 under him to 200 over him. It goes on
	// along its track from there, 10 units a frame toward its next waypoint. Its box reaches
	// 307 units to each side and 205 up, so Mario begins on its top, against a wall of it,
	// inside it, under it or clear of it. The same write on both views.
	void PlaceTrackPlatformAtRandom(std::mt19937& rng, GameView& a, GameView& b)
	{
		const float dx = float(int(rng() % 801) - 400);
		const float dy = float(int(rng() % 501) - 300);
		const float dz = float(int(rng() % 801) - 400);
		for (GameView* v : { &a, &b })
		{
			Object& platform = v->pool[85];
			platform.oPosX = v->mario->pos[0] + dx;
			platform.oPosY = v->mario->pos[1] + dy;
			platform.oPosZ = v->mario->pos[2] + dz;
		}
	}

	// The ending's probe with the platform near: the track platform put beside Mario and the
	// bully placed on him, both drawn again at every segment's start.
	void PlaceBullyAndTrackPlatformAtRandom(std::mt19937& rng, GameView& a, GameView& b)
	{
		PlaceTrackPlatformAtRandom(rng, a, b);
		PlaceBullyAtRandom(rng, a, b);
	}

	void NoSetup(std::mt19937&, GameView&, GameView&) {}

	constexpr std::initializer_list<int> PyramidsAndBully = {84, 83, 27}; // the corner's objects but the track platform
	constexpr std::initializer_list<int> Pyramids = {84, 83};			  // and without the bully

	// What the corner's record of Mario's contacts with the track platform is for
	// (BitfsCornerMem.hpp, trackPlatformContactIndex): where no contact is recorded, the
	// platform made no difference. Two corners from one state of the game take the same
	// fuzz, one with the platform, written beside Mario at each segment's start, and one
	// without it. Mario, the pyramids, the bully and the camera are compared after every
	// frame up to the first on which the corner with the platform records a contact. From
	// that frame on the two may differ, and the segment only counts whether they do.
	//
	// The record is also checked against what the corner has when a frame ends: where the
	// platform is Mario's floor, his ceiling or the platform he stands on, a contact must
	// be recorded at the platform's index on that frame.
	//
	// With `bullyOnLastFrame` the run plays what the ending's squish probe plays: a segment
	// is 1 to 40 frames, and before its last frame the bully is placed on Mario in both
	// corners, as the probe places it. The record counts Mario's checks only. The bully
	// makes checks of its own, after Mario's update, and they are not Mario's: on that
	// frame the bully may meet the platform and differ between the two corners while Mario
	// does not. So after the bully's frame Mario, the pyramids and the camera are compared,
	// and the bully is left out. A contact before the bully's frame ends the segment.
	struct ContactRun
	{
		int segments = 0;
		int frames = 0;
		int framesCompared = 0;			   // frames with no contact recorded up to their end, each compared
		int segmentsWithContact = 0;
		int segmentsApartAfterContact = 0; // of those, the segments whose corners differ at the end: the contact changed what followed
		int segmentsEndedInLava = 0;
		int framesAtPlatform = 0;		   // frames at whose end the platform is under Mario or over him
		int bullyFrames = 0;			   // frames played with the bully placed on Mario
		int bullyHits = 0;				   // of those, the frames on which the bully knocked Mario back
		int bullyFramesWithContact = 0;	   // of those, the frames with a contact recorded; the others are compared
		int bullyFramesApart = 0;		   // of the frames with a contact, those after which the two Marios differ
		std::string mismatch;			   // the first difference with no contact recorded, and where
		std::string unrecorded;			   // the first frame the platform was under or over Mario with no contact recorded on it
		std::string refusal;			   // what a corner refused to run, and where
	};

	ContactRun FuzzUntilContact(BitfsCorner& with, BitfsCorner& without, int totalFrames, int segmentFrames, bool bullyOnLastFrame)
	{
		GameView vw = GameView::Read(with);
		GameView vo = GameView::Read(without);
		const int32_t* contact = static_cast<const int32_t*>(with.addr("trackPlatformContactIndex"));
		Object& platform = vw.pool[85];
		Options options;
		options.wallAsSetOnly = true;
		int64_t slotW = with.SaveState();
		int64_t slotO = without.SaveState();
		std::mt19937 rng(20261206u);
		ContactRun run;
		auto where = [&](int f, const Inputs& inputs, const std::string& what)
		{
			char buf[400];
			std::snprintf(buf, sizeof(buf), "segment %d, frame %lld (%d into the segment), inputs 0x%04X (%d, %d), Mario at (%.9g, %.9g, %.9g) in 0x%08X, the platform at (%.9g, %.9g, %.9g): %s",
				run.segments, (long long)with.getCurrentFrame(), f + 1, unsigned(inputs.buttons), int(inputs.stick_x), int(inputs.stick_y),
				double(vw.mario->pos[0]), double(vw.mario->pos[1]), double(vw.mario->pos[2]), unsigned(vw.mario->action),
				double(platform.oPosX), double(platform.oPosY), double(platform.oPosZ), what.c_str());
			return std::string(buf);
		};
		while (run.frames < totalFrames && run.mismatch.empty() && run.unrecorded.empty() && run.refusal.empty())
		{
			// The platform beside Mario, as PlaceTrackPlatformAtRandom draws it.
			platform.oPosX = vw.mario->pos[0] + float(int(rng() % 801) - 400);
			platform.oPosY = vw.mario->pos[1] + float(int(rng() % 501) - 300);
			platform.oPosZ = vw.mario->pos[2] + float(int(rng() % 801) - 400);
			const int length = bullyOnLastFrame ? 1 + int(rng() % 40) : segmentFrames;
			Inputs inputs;
			FuzzInputs segmentInputs;
			bool contacted = false;
			for (int f = 0; f < length && run.frames < totalFrames; f++, run.frames++)
			{
				const bool bullyFrame = bullyOnLastFrame && f == length - 1;
				if (bullyFrame)
					PlaceBullyAtRandom(rng, vw, vo);
				inputs = segmentInputs(rng, inputs);
				with.setInputs(inputs);
				without.setInputs(inputs);
				try
				{
					with.FrameAdvance();
					without.FrameAdvance();
				}
				catch (const std::exception& e)
				{
					run.refusal = where(f, inputs, e.what());
					break;
				}
				const bool atPlatform = (vw.mario->floor != nullptr && vw.Slot(vw.mario->floor->object) == 85)
					|| (vw.mario->ceil != nullptr && vw.Slot(vw.mario->ceil->object) == 85)
					|| (vw.mario->marioObj != nullptr && vw.Slot(vw.mario->marioObj->platform) == 85);
				run.framesAtPlatform += atPlatform;
				if (atPlatform && *contact != BitFsTrackPlatformIndex(platform))
				{
					run.unrecorded = where(f, inputs, "the record is " + std::to_string(*contact) + ", the platform's index " + std::to_string(BitFsTrackPlatformIndex(platform)));
					break;
				}
				if (!contacted && *contact >= 0)
				{
					contacted = true;
					run.segmentsWithContact++;
				}
				if (bullyFrame)
				{
					run.bullyFrames++;
					run.bullyHits += vw.mario->invincTimer > 0;
					run.bullyFramesWithContact += contacted;
				}
				if (!contacted)
				{
					run.framesCompared++;
					std::string diff = Parity::Diff(vw, vo, bullyFrame ? Pyramids : PyramidsAndBully, options);
					if (!diff.empty())
					{
						run.mismatch = where(f, inputs, diff);
						break;
					}
				}
				else if (bullyOnLastFrame)
				{
					// The two corners part at a contact, so the bully's frame is always the
					// first frame after which they may differ.
					run.bullyFramesApart += bullyFrame && !Parity::Diff(vw, vo, Pyramids, options).empty();
					run.frames++;
					break;
				}
				if (vw.mario->action == ACT_LAVA_BOOST || vo.mario->action == ACT_LAVA_BOOST)
				{
					run.segmentsEndedInLava++;
					run.frames++;
					break;
				}
			}
			if (!bullyOnLastFrame && contacted && !Parity::Diff(vw, vo, PyramidsAndBully, options).empty())
				run.segmentsApartAfterContact++;
			run.segments++;
			with.LoadState(slotW);
			without.LoadState(slotO);
		}
		with.DisposeState(slotW);
		without.DisposeState(slotO);
		return run;
	}

	// The frames the fuzz plays: TASFW_PARITY_FRAMES, or 6,000 (under a second).
	int ParityFrames()
	{
		std::string frames = Env("TASFW_PARITY_FRAMES");
		return frames.empty() ? 6000 : std::stoi(frames);
	}

	constexpr int SegmentFrames = 150;
	constexpr std::initializer_list<int> CornerObjects = {84, 83, 85, 27}; // what the cut keeps and the corner can run
	constexpr std::initializer_list<int> PyramidAlone = {84};			   // a corner asked for the pyramid only

	// Three frames of the track movie (TrackMovie, libsm64_env.hpp) the fuzz starts from. At
	// the first Mario has stood on the waiting platform for 15 frames, and it starts 7 frames
	// later if he stays. At the second he walks on the level's own ground, the plateau before
	// the first pyramid. At the third he stands on the pyramid and the platform, on its way
	// along the track, is about to pass the pyramid's +z side, its top coming up out of the
	// lava.
	constexpr int64_t TrackFrameOnPlatform = 3110;
	constexpr int64_t TrackFrameOnGround = 3157;
	constexpr int64_t TrackFramePassing = 3480;

	// The game at a frame of a movie: the anchor frame of the tests' own movie unless told.
	struct GameAtAnchor
	{
		LibSm64 game;
		explicit GameAtAnchor(LibSm64Config config) : GameAtAnchor(config, Env("TASFW_M64"), TestFrame()) {}
		GameAtAnchor(LibSm64Config config, const std::filesystem::path& movie, int64_t frame) : game(config)
		{
			M64 m64(movie);
			REQUIRE(m64.load() == 1);
			PlayFrames(game, m64, frame);
		}
	};

	// Two copies of the game at the anchor frame.
	struct GamePair
	{
		GameAtAnchor a;
		GameAtAnchor b;
		GamePair() : a(DllConfig(LibSm64SaveMode::Dirty)), b(CopyConfig()) {}

		static LibSm64Config CopyConfig()
		{
			LibSm64Config config = DllConfig(LibSm64SaveMode::Dirty);
			config.dllPath = DllCopyPath(1);
			return config;
		}
	};

	// The game at the anchor, and the corner resource with the state imported from it, with
	// the objects asked for.
	struct GameAndCorner
	{
		GameAtAnchor at;
		std::shared_ptr<const BitfsCornerLevel> level;
		BitfsCorner corner;
		explicit GameAndCorner(BitfsCornerObjects objects)
			: at(DllConfig(LibSm64SaveMode::Dirty)), level(std::make_shared<const BitfsCornerLevel>(at.game)), corner(level)
		{
			corner.load(BitfsCornerMem(at.game, *level, objects));
		}
		// At a frame of another movie, with the game cut to the corner's objects over that
		// frame when asked: away from the pyramid the whole game has objects the corner has
		// not, and the cut game is what the corner is compared with there.
		GameAndCorner(BitfsCornerObjects objects, const std::filesystem::path& movie, int64_t frame, bool cut)
			: at(DllConfig(LibSm64SaveMode::Dirty), movie, frame - 1), level(Level(at.game, movie, cut)), corner(level)
		{
			corner.load(BitfsCornerMem(at.game, *level, objects));
		}

	private:
		// The frame before the anchor is played here: cut first when asked, since the game
		// removes a deactivated object at the end of the next update.
		static std::shared_ptr<const BitfsCornerLevel> Level(LibSm64& game, const std::filesystem::path& movie, bool cut)
		{
			if (cut)
				CHECK(UnloadAllBut(game, CornerObjects) > 0);
			M64 m64(movie);
			REQUIRE(m64.load() == 1);
			PlayFrames(game, m64, 1);
			return std::make_shared<const BitfsCornerLevel>(game);
		}
	};

	void Report(const ParityRun& run)
	{
		MESSAGE("frames: " << run.frames << " in " << run.segments << " segments, on the pyramid " << run.framesOnPyramid
			<< ", on the track platform " << run.framesOnTrackPlatform << ", at one of its triangles " << run.framesAtTrackPlatform
			<< ", airborne " << run.framesAirborne << ", on a ledge " << run.framesOnLedge << ", asleep " << run.framesAsleep
			<< " (lying down " << run.framesLyingAsleep << "), camera turned " << run.framesCameraTurned
			<< ", START presses " << run.pausePresses
			<< ", segments ended in the lava " << run.segmentsEndedInLava << ", by the accepted refusal " << run.segmentsEndedByRefusal
			<< ", with a level reload " << run.segmentsReloaded);
		if (!run.mismatch.empty())
			MESSAGE(run.mismatch);
		if (!run.refusal.empty())
			MESSAGE("refused: " << run.refusal);
		CHECK(run.mismatch.empty());
		CHECK(run.refusal.empty());
	}

	// The exported solution movies as the harness's second input set (ROADMAP 4.13). A
	// movie under TASFW_PARITY_MOVIES is the source movie up to the frame its stage started
	// at and the solution's inputs from there, so the game plays the source once to the
	// earliest such frame among the movies chosen, is cut to the corner's objects there,
	// the corner is imported from it, and each movie's frames from there are played on
	// both from a load of that state and compared after every frame. A movie stops at the
	// first frame on which Mario is dying, before the death the game plays out.
	struct MovieRun
	{
		int movies = 0; // played to their end, or to the first frame on which Mario is dying, with no difference
		int dying = 0;  // of those, the movies that stopped where Mario is dying
		int frames = 0;
		int framesOnPyramid = 0;
		int64_t base = 0; // the frame every movie starts from on both resources
		std::string mismatch;
		std::string refusal;
	};

	// The movies under a directory in sorted order: all of them, or `limit` taken evenly
	// over that order, so that every stage's directory is among them.
	std::vector<std::filesystem::path> SolutionMovies(const std::filesystem::path& directory, size_t limit)
	{
		std::vector<std::filesystem::path> all;
		for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
			if (entry.is_regular_file() && entry.path().extension() == ".m64")
				all.push_back(entry.path());
		std::sort(all.begin(), all.end());
		if (limit == 0 || all.size() <= limit)
			return all;
		std::vector<std::filesystem::path> chosen;
		for (size_t i = 0; i < limit; i++)
			chosen.push_back(all[i * all.size() / limit]);
		return chosen;
	}

	// The first frame at which a movie's inputs differ from the source's, or -1 when none does.
	int64_t FirstDifference(const M64& movie, const M64& source)
	{
		for (const auto& [frame, inputs] : movie.frames)
		{
			auto s = source.frames.find(frame);
			if (!(inputs == (s != source.frames.end() ? s->second : Inputs())))
				return int64_t(frame);
		}
		return -1;
	}

	size_t MovieLimit()
	{
		std::string limit = Env("TASFW_PARITY_MOVIE_LIMIT");
		return limit.empty() ? 40 : size_t(std::stoull(limit));
	}

	template <class TA, class TB>
	MovieRun PlayMovies(TA& a, int64_t slotA, TB& b, int64_t slotB, const std::vector<std::pair<std::filesystem::path, M64>>& movies, int64_t base,
		std::initializer_list<int> objects, const Options& options)
	{
		GameView va = GameView::Read(a);
		GameView vb = GameView::Read(b);
		MovieRun run;
		run.base = base;
		for (const auto& [path, movie] : movies)
		{
			a.LoadState(slotA);
			b.LoadState(slotB);
			const int64_t last = int64_t(movie.frames.rbegin()->first);
			for (int64_t f = base; f <= last; f++)
			{
				// No frame is played from a dying Mario: the game never starts the death's
				// warp on the frame that leaves him dying, so the reload is not reached.
				if (MarioDeath::IsDying(*va.mario))
				{
					run.dying++;
					break;
				}
				auto it = movie.frames.find(uint64_t(f));
				const Inputs inputs = it != movie.frames.end() ? it->second : Inputs();
				a.setInputs(inputs);
				a.FrameAdvance();
				b.setInputs(inputs);
				bool refused = false;
				std::string what;
				try
				{
					b.FrameAdvance();
				}
				catch (const std::exception& e)
				{
					refused = true;
					what = e.what();
				}
				if (!refused)
				{
					run.frames++;
					if (va.mario->marioObj != nullptr && va.Slot(va.mario->marioObj->platform) == 84)
						run.framesOnPyramid++;
					what = Parity::Diff(va, vb, objects, options);
					if (what.empty())
						continue;
				}
				char buf[400];
				std::snprintf(buf, sizeof(buf), "%s, frame %lld (%lld into the movie), inputs 0x%04X (%d, %d), Mario at (%.9g, %.9g, %.9g) in 0x%08X: %s",
					path.filename().string().c_str(), (long long)f, (long long)(f - base), unsigned(inputs.buttons), int(inputs.stick_x), int(inputs.stick_y),
					double(va.mario->pos[0]), double(va.mario->pos[1]), double(va.mario->pos[2]), unsigned(va.mario->action), what.c_str());
				(refused ? run.refusal : run.mismatch) = buf;
				return run;
			}
			run.movies++;
		}
		return run;
	}
	// The movies chosen that were made from one source movie, loaded, with the earliest
	// frame any of them leaves that source.
	struct MovieSet
	{
		std::string name; // the source movie's file name
		M64 source;
		std::vector<std::pair<std::filesystem::path, M64>> movies;
		int64_t base = -1;
	};

	// The movies chosen, by the source movie each was made from. A pipeline run exports
	// movies made from the movie its config names: the tests' own movie (TASFW_M64), or the
	// track movie beside it, movies/bitfs-pyramid-track-jp.m64, which is the same movie with
	// the track platform started (ROADMAP 4.28). A movie belongs to the source it follows
	// longest; the two part at the platform, long before any stage's start. In the track
	// movie the platform moves along its track, on the corner as on the game.
	std::vector<MovieSet> LoadMovieSets()
	{
		std::vector<MovieSet> sets(1);
		const std::filesystem::path own = Env("TASFW_M64");
		sets[0].name = own.filename().string();
		sets[0].source = M64(own);
		REQUIRE(sets[0].source.load() == 1);
		if (const std::filesystem::path track = TrackMovie(); !track.empty())
		{
			sets.emplace_back();
			sets[1].name = track.filename().string();
			sets[1].source = M64(track);
			REQUIRE(sets[1].source.load() == 1);
		}

		int skipped = 0; // a source itself, or not a movie
		for (const auto& path : SolutionMovies(Env("TASFW_PARITY_MOVIES"), MovieLimit()))
		{
			M64 movie(path);
			MovieSet* from = nullptr;
			int64_t latest = -1;
			if (movie.load() == 1 && !movie.frames.empty())
			{
				for (MovieSet& set : sets)
				{
					const int64_t first = FirstDifference(movie, set.source);
					if (first < 0)
					{
						from = nullptr; // the source itself
						break;
					}
					if (first > latest)
					{
						latest = first;
						from = &set;
					}
				}
			}
			if (from == nullptr)
			{
				skipped++;
				continue;
			}
			from->base = from->base < 0 ? latest : std::min(from->base, latest);
			from->movies.emplace_back(path, std::move(movie));
		}
		std::erase_if(sets, [](const MovieSet& set) { return set.movies.empty(); });
		for (const MovieSet& set : sets)
		{
			MESSAGE("movies: " << set.movies.size() << " made from " << set.name << " under " << Env("TASFW_PARITY_MOVIES")
				<< ", every one the source's to frame " << set.base);
			REQUIRE(set.base >= 1);
		}
		if (skipped > 0)
			MESSAGE(skipped << " skipped: no difference from a source");
		REQUIRE(!sets.empty());
		return sets;
	}

	// Every active object with the behavior named deactivated the way obj_mark_for_deletion
	// does it (the game unloads it at the end of the next update); the slots they had.
	std::vector<int> UnloadBehavior(LibSm64& resource, const char* behavior)
	{
		GameView v = GameView::Read(resource);
		const void* script = resource.addr(behavior);
		std::vector<int> slots;
		for (int i = 0; i < LibSm64ObjectPoolCapacity; i++)
		{
			Object& o = v.pool[i];
			if (o.activeFlags == 0 || static_cast<const void*>(o.behavior) != script)
				continue;
			o.activeFlags = 0; // ACTIVE_FLAG_DEACTIVATED
			slots.push_back(i);
		}
		return slots;
	}

	void ReportMovies(const MovieRun& run, size_t movies)
	{
		MESSAGE("played " << run.movies << " of " << movies << " movies to their end (" << run.dying << " to the first frame on which Mario is dying), "
			<< run.frames << " frames from " << run.base << ", on the pyramid " << run.framesOnPyramid);
		if (!run.mismatch.empty())
			MESSAGE(run.mismatch);
		if (!run.refusal.empty())
			MESSAGE("refused: " << run.refusal);
		CHECK(run.mismatch.empty());
		CHECK(run.refusal.empty());
		CHECK(run.movies == int(movies));
	}
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game on the exported solution movies"
	* doctest::skip(!HaveDll() || Env("TASFW_PARITY_MOVIES").empty()))
{
	// Once for the movies made from each source movie (LoadMovieSets).
	for (const MovieSet& set : LoadMovieSets())
	{
		CAPTURE(set.name);
		// The game to the frame before the base, cut to the corner's objects over that frame
		// (the game removes a deactivated object at the end of the next update; every movie
		// still follows the source through it), the corner imported at the base, a save of
		// each. Cut, because the way onto the pyramid passes a yellow coin (slot 23, on the
		// pyramid's top; the fixer's movies collect it at frame 3277 of the tests' movie),
		// which the corner has not got: on the whole game Mario's coin count and the heal a
		// coin gives would differ from the corner's from there on. The next case shows that
		// coin is all the whole game adds along the movies; the fuzz pairs start on the
		// pyramid, after the source movie has collected it, and compare the whole game.
		LibSm64 game(DllConfig(LibSm64SaveMode::Dirty));
		PlayFrames(game, set.source, set.base - 1);
		int unloaded = UnloadAllBut(game, CornerObjects);
		PlayFrames(game, set.source, 1);
		MESSAGE("the game cut to the corner's objects at frame " << set.base << ": " << ActiveObjects(game) << " objects (" << unloaded << " unloaded)");
		auto level = std::make_shared<const BitfsCornerLevel>(game);
		BitfsCorner corner(level);
		corner.load(BitfsCornerMem(game, *level, BitfsCornerObjects::All()));
		int64_t slotA = game.SaveState();
		int64_t slotB = corner.SaveState();
		Options options;
		options.cameraYawOnly = true;
		options.particles = false;
		options.unmodelledAbsent = true;
		MovieRun run = PlayMovies(game, slotA, corner, slotB, set.movies, set.base, CornerObjects, options);
		game.DisposeState(slotA);
		corner.DisposeState(slotB);
		ReportMovies(run, set.movies.size());
	}
}

TEST_CASE("libsm64 parity: the whole game less its yellow coins agrees with the game cut to the corner's objects on the exported solution movies"
	* doctest::skip(!HaveDllCopy(1) || Env("TASFW_PARITY_MOVIES").empty()))
{
	// What the whole game has beyond the corner's objects along the solutions' paths: with
	// its yellow coins gone (slot 23 among them, the one the corner case found Mario
	// collecting), it and the cut game must agree frame for frame, or another object
	// touches Mario on the way and the difference names it. Everything is compared here,
	// the camera and the particles included: both are the game.
	for (const MovieSet& set : LoadMovieSets())
	{
		CAPTURE(set.name);
		LibSm64 whole(DllConfig(LibSm64SaveMode::Dirty));
		LibSm64 cut(GamePair::CopyConfig());
		PlayFrames(whole, set.source, set.base - 1);
		PlayFrames(cut, set.source, set.base - 1);
		std::vector<int> coins = UnloadBehavior(whole, "bhvYellowCoin");
		int unloaded = UnloadAllBut(cut, CornerObjects);
		PlayFrames(whole, set.source, 1);
		PlayFrames(cut, set.source, 1);
		std::string slots;
		for (int slot : coins)
			slots += (slots.empty() ? "" : ", ") + std::to_string(slot);
		MESSAGE("at frame " << set.base << ": the whole game " << ActiveObjects(whole) << " objects, its " << coins.size()
			<< " yellow coin(s) unloaded (slot " << slots << "); the cut game " << ActiveObjects(cut) << " (" << unloaded << " unloaded)");
		CHECK(!coins.empty());
		int64_t slotA = whole.SaveState();
		int64_t slotB = cut.SaveState();
		MovieRun run = PlayMovies(whole, slotA, cut, slotB, set.movies, set.base, CornerObjects, Options{});
		whole.DisposeState(slotA);
		cut.DisposeState(slotB);
		ReportMovies(run, set.movies.size());
	}
}

TEST_CASE("libsm64 parity: two copies of the game agree under the fuzz"
	* doctest::skip(!HaveDllCopy(1)))
{
	GamePair games;
	ParityRun run = Fuzz(games.a.game, games.b.game, ParityFrames(), SegmentFrames, CornerObjects, Options{}, FuzzInputs{});
	Report(run);
	CHECK(run.framesOnPyramid > 0);
	CHECK(run.framesAirborne > 0);
}

TEST_CASE("libsm64 parity: the game with only the pyramid corner's objects agrees with the whole game"
	* doctest::skip(!HaveDllCopy(1)))
{
	GamePair games;
	int unloaded = UnloadAllBut(games.b.game, CornerObjects);
	CHECK(unloaded > 0);
	// The unload frame, on both: the game removes the deactivated objects at its end.
	games.a.game.setInputs(Inputs());
	games.a.game.FrameAdvance();
	games.b.game.setInputs(Inputs());
	games.b.game.FrameAdvance();
	MESSAGE("objects: " << ActiveObjects(games.a.game) << " in the whole game, " << ActiveObjects(games.b.game) << " in the cut one (" << unloaded << " unloaded)");
	CHECK(ActiveObjects(games.b.game) == int(CornerObjects.size()) + 1);
	ParityRun run = Fuzz(games.a.game, games.b.game, ParityFrames(), SegmentFrames, CornerObjects, Options{}, FuzzInputs{});
	Report(run);
	CHECK(run.framesOnPyramid > 0);
	CHECK(run.framesAirborne > 0);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game under neutral inputs"
	* doctest::skip(!HaveDll()))
{
	GameAndCorner pair(BitfsCornerObjects::All());
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	Report(Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, NeutralInputs));
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game under the fuzz"
	* doctest::skip(!HaveDll()))
{
	GameAndCorner pair(BitfsCornerObjects::All());
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, FuzzInputs{});
	Report(run);
	CHECK(run.framesOnPyramid > 0);
}

TEST_CASE("BitfsCorner parity: the corner with the pyramid alone agrees with the game cut to the pyramid"
	* doctest::skip(!HaveDll()))
{
	// The other three objects left out of the corner and unloaded from the game: the two
	// must agree under the fuzz. (Against the whole game they would not, and rightly: the
	// boosts carry Mario to the other pyramid, which one side has and the other has not.)
	BitfsCornerObjects objects;
	objects.pyramid = true;
	GameAndCorner pair(objects);
	int unloaded = UnloadAllBut(pair.at.game, PyramidAlone);
	CHECK(unloaded > 0);
	// The unload frame on both: the game removes its objects at the end of it.
	pair.at.game.setInputs(Inputs());
	pair.at.game.FrameAdvance();
	pair.corner.setInputs(Inputs());
	pair.corner.FrameAdvance();
	CHECK(ActiveObjects(pair.at.game) == 2);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, PyramidAlone, options, FuzzInputs{});
	Report(run);
	CHECK(run.framesOnPyramid > 0);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game with the bully on Mario, under neutral inputs"
	* doctest::skip(!HaveDll()))
{
	// The bully placed as the ending's probe places it, every segment somewhere else: its
	// push and what follows, or its chase, Mario doing nothing himself. The bully's death
	// (into the lava) is what the corner refuses, by design, and ends a segment.
	GameAndCorner pair(BitfsCornerObjects::All());
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	options.refusalEndsSegment = "spawning";
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, NeutralInputs, PlaceBullyAtRandom);
	Report(run);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game with the bully on Mario, under the fuzz"
	* doctest::skip(!HaveDll()))
{
	GameAndCorner pair(BitfsCornerObjects::All());
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	options.refusalEndsSegment = "spawning";
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, FuzzInputs{}, PlaceBullyAtRandom);
	Report(run);
}

TEST_CASE("BitfsCorner parity: the bully knocks Mario back from within 63 units and no further, on the game and the corner"
	* doctest::skip(!HaveDll()))
{
	// What the ending's probe takes its shortest push from (BitfsScEndingMetrics::PushRange,
	// ROADMAP 4.30). interact_bully knocks Mario back only when the bully's centre is within
	// the two hurtbox radii of his: the small bully's 63, and none of his own. It then sets
	// him the two hitbox radii and 5 from the bully, 115. So a bully placed just inside the
	// 63 knocks him back, which sets his invincibility timer, and one just outside does
	// nothing, though the two hitboxes overlap out to 110. The corner agrees on every one.
	GameAndCorner pair(BitfsCornerObjects::All());
	GameView game = GameView::Read(pair.at.game);
	GameView corner = GameView::Read(pair.corner);
	CHECK(game.pool[27].hitboxRadius == 73.0f);
	CHECK(game.pool[27].hurtboxRadius == 63.0f);
	CHECK(game.mario->marioObj->hitboxRadius == 37.0f);
	CHECK(game.mario->marioObj->hurtboxRadius == 0.0f);
	CHECK(game.mario->invincTimer == 0);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	int64_t slotA = pair.at.game.SaveState();
	int64_t slotB = pair.corner.SaveState();
	for (float behind : { 40.0f, 62.0f, 62.9f, 63.1f, 64.0f, 100.0f })
	{
		CAPTURE(behind);
		PlaceBully(game, behind, 0, 100.0f, BullyActKnockback);
		PlaceBully(corner, behind, 0, 100.0f, BullyActKnockback);
		pair.at.game.setInputs(Inputs());
		pair.at.game.FrameAdvance();
		pair.corner.setInputs(Inputs());
		pair.corner.FrameAdvance();
		CHECK((game.mario->invincTimer > 0) == (behind < 63.0f));
		CHECK(Parity::Diff(game, corner, CornerObjects, options) == "");
		pair.at.game.LoadState(slotA);
		pair.corner.LoadState(slotB);
	}
	pair.at.game.DisposeState(slotA);
	pair.corner.DisposeState(slotB);
}

// The track platform moving (ROADMAP 4.28): on the track movie Mario starts it, and it then
// goes along its track for good, past the pyramids and back. The cases below start the fuzz
// on that movie, where Mario is on the platform and where it passes him on the pyramid.

TEST_CASE("BitfsCorner parity: the corner agrees with the game as the track platform starts under Mario, under neutral inputs"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	// Mario does nothing: he stays on the platform, it starts on his 22nd frame there and
	// carries him along the track. Against the game cut to the corner's objects, since the
	// level's start has objects the corner has not.
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFrameOnPlatform, true);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, NeutralInputs);
	Report(run);
	CHECK(run.framesOnTrackPlatform > 0);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game as the track platform starts under Mario, under the fuzz"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	// Mario walks, dives and falls on and off the platform as it starts: he rides it, leaves
	// it before it starts, and meets its walls from the lava.
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFrameOnPlatform, true);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, FuzzInputs{});
	Report(run);
	CHECK(run.framesOnTrackPlatform > 0);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game as the track platform passes the pyramid, under the fuzz"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	// Mario on the pyramid, the platform passing its +z side on its way along the track, as
	// the search's stages meet it. Against the whole game.
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFramePassing, false);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, FuzzInputs{});
	Report(run);
	CHECK(run.framesOnPyramid > 0);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game with the moving track platform put beside Mario, under the fuzz"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	// The platform written beside Mario at every segment's start, somewhere else each time,
	// and moving on from there: its top and its four walls met from every side (its box has
	// no underside), far more often than its own track brings them to the pyramid.
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFramePassing, false);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, FuzzInputs{}, PlaceTrackPlatformAtRandom);
	Report(run);
	CHECK(run.framesOnTrackPlatform > 0);
	CHECK(run.framesAtTrackPlatform > run.framesOnTrackPlatform);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game with the bully on Mario and the moving track platform beside him, under the fuzz"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	// What the ending's probe plays when the platform is near: the bully placed on Mario as
	// the probe places it, and the platform's triangles there for his checks and for the
	// bully's own. The bully's death is what the corner refuses, and ends a segment.
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFramePassing, false);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	options.refusalEndsSegment = "spawning";
	ParityRun run = Fuzz(pair.at.game, pair.corner, ParityFrames(), SegmentFrames, CornerObjects, options, FuzzInputs{}, PlaceBullyAndTrackPlatformAtRandom);
	Report(run);
	CHECK(run.framesAtTrackPlatform > 0);
}

TEST_CASE("BitfsCorner parity: the corner agrees with the game as Mario falls asleep on the level's ground"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	// Mario stops on the plateau before the first pyramid and stands there, in one segment
	// long enough for him to fall asleep and to lie down in his sleep. He starts to fall
	// asleep after ten turns of his head, about 1,070 frames, and lies down after about
	// 3,080. He falls asleep only on the level's own ground, never on an object's surface,
	// so no other case gets there. Falling asleep and sleeping lying down are where the
	// game's versions set a sound flag differently, on frames the corner can reach
	// (BitfsCornerGame.hpp, gameIsJapanese): until 2026-12-06 the corner had the other
	// versions' form, and this case differed from the JP game at the first such frame.
	constexpr int Frames = 6000;
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFrameOnGround, true);
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	ParityRun run = Fuzz(pair.at.game, pair.corner, Frames, Frames, CornerObjects, options, NeutralInputs);
	Report(run);
	CHECK(run.framesAsleep > 0);
	CHECK(run.framesLyingAsleep > 0);
}

// Mario's contacts with the track platform, which the corner records and the game does not
// (ROADMAP 4.28). No game to compare with, then: the corner with the platform against the
// corner without it, both from the frame of the track movie at which Mario stands on the
// pyramid. No game is played, so these runs are twenty times the fuzz's frames.
namespace
{
	constexpr int ContactRunFactor = 20;

	struct CornerWithAndWithoutTrackPlatform
	{
		GameAtAnchor at;
		std::shared_ptr<const BitfsCornerLevel> level;
		BitfsCorner with;
		BitfsCorner without;
		CornerWithAndWithoutTrackPlatform()
			: at(DllConfig(LibSm64SaveMode::Dirty), TrackMovie(), TrackFramePassing), level(std::make_shared<const BitfsCornerLevel>(at.game)), with(level), without(level)
		{
			BitfsCornerObjects noPlatform = BitfsCornerObjects::All();
			noPlatform.trackPlatform = false;
			with.load(BitfsCornerMem(at.game, *level, BitfsCornerObjects::All()));
			without.load(BitfsCornerMem(at.game, *level, noPlatform));
		}
	};

	void ReportFailures(const ContactRun& run)
	{
		if (!run.mismatch.empty())
			MESSAGE("differs with no contact recorded: " << run.mismatch);
		if (!run.unrecorded.empty())
			MESSAGE("no contact recorded: " << run.unrecorded);
		if (!run.refusal.empty())
			MESSAGE("refused: " << run.refusal);
		CHECK(run.mismatch.empty());
		CHECK(run.unrecorded.empty());
		CHECK(run.refusal.empty());
	}
}

TEST_CASE("BitfsCorner: with no contact recorded, the corner with the track platform plays as the corner without it"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	CornerWithAndWithoutTrackPlatform corners;
	// The game keeps no such record, so a state imported from it has none.
	CHECK(*static_cast<const int32_t*>(corners.with.addr("trackPlatformContactIndex")) == -1);

	ContactRun run = FuzzUntilContact(corners.with, corners.without, ParityFrames() * ContactRunFactor, SegmentFrames, false);
	MESSAGE("frames: " << run.frames << " in " << run.segments << " segments, " << run.framesCompared << " of them before a contact and compared; segments with a contact "
		<< run.segmentsWithContact << ", of which the two corners differ at the end of " << run.segmentsApartAfterContact
		<< "; frames with the platform under or over Mario at their end " << run.framesAtPlatform << "; segments ended in the lava " << run.segmentsEndedInLava);
	ReportFailures(run);
	// Both kinds of segment are there, and a contact does change what follows.
	CHECK(run.framesCompared > 0);
	CHECK(run.segmentsWithContact > 0);
	CHECK(run.segmentsWithContact < run.segments);
	CHECK(run.segmentsApartAfterContact > 0);
	CHECK(run.framesAtPlatform > 0);
}

// The squish's own frame. The ending's probe places the bully on Mario and plays one frame,
// and a squish cancel's flag takes the record after that frame (BitfsScEndingMetrics,
// ProbeOnce). So the same holds there: with no contact recorded on the bully's frame, the
// push left Mario where it leaves him without the platform.
TEST_CASE("BitfsCorner: with no contact recorded, a bully's push beside the track platform leaves Mario as the corner without it has him"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	CornerWithAndWithoutTrackPlatform corners;
	ContactRun run = FuzzUntilContact(corners.with, corners.without, ParityFrames() * ContactRunFactor, SegmentFrames, true);
	MESSAGE("frames: " << run.frames << " in " << run.segments << " segments; frames with the bully placed on Mario " << run.bullyFrames << ", on which it knocked him back "
		<< run.bullyHits << "; of those frames, with a contact recorded " << run.bullyFramesWithContact << ", after which the two Marios differ " << run.bullyFramesApart
		<< "; segments ended by a contact before the bully's frame " << run.segmentsWithContact - run.bullyFramesWithContact);
	ReportFailures(run);
	CHECK(run.bullyHits > 0);
	CHECK(run.bullyFramesWithContact > 0);
	CHECK(run.bullyFramesWithContact < run.bullyFrames);
	CHECK(run.bullyFramesApart > 0);
}

// The first collision checks of Mario's update are not in a quarter step. Before his action
// runs, the game pushes him out of the walls within 50 units of him and finds his floor and
// his ceiling (mario.c, update_mario_geometry_inputs). An idle Mario takes no step, so on
// this frame those are the only checks his update makes. The track platform is written
// beside him with a wall of its box 30 units away. The game moves him out to 50 units from
// the wall, and its state shows nothing of the platform afterwards: his floor is the
// pyramid's, and his wall is set only by a step. The corner moves him the same way and
// records the contact. With the wall 80 units away no check reaches it, and nothing is
// recorded.
TEST_CASE("BitfsCorner: a wall of the track platform that pushes a standing Mario before his action runs is a contact"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFramePassing, false);
	LibSm64& game = pair.at.game;
	BitfsCorner& corner = pair.corner;
	GameView vg = GameView::Read(game);
	GameView vc = GameView::Read(corner);
	const int32_t* contact = static_cast<const int32_t*>(corner.addr("trackPlatformContactIndex"));
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	auto play = [&]()
	{
		game.setInputs(Inputs());
		corner.setInputs(Inputs());
		game.FrameAdvance();
		corner.FrameAdvance();
	};

	// Mario stands still until he is idle.
	for (int f = 0; f < 300 && (vg.mario->action != ACT_IDLE || vc.mario->action != ACT_IDLE); f++)
		play();
	REQUIRE(vg.mario->action == ACT_IDLE);
	REQUIRE(vc.mario->action == ACT_IDLE);
	REQUIRE(Parity::Diff(vg, vc, CornerObjects, options).empty());
	CHECK(*contact == -1);

	// The platform's box, from its collision data: the heights its walls stand between.
	const std::vector<int16_t>& box = pair.level->CollisionOf(BitFsTrackPlatformSlot)->data;
	int lowY = box[3];
	int highY = box[3];
	for (int vertex = 0; vertex < box[1]; vertex++)
	{
		lowY = std::min(lowY, int(box[size_t(2 + 3 * vertex + 1)]));
		highY = std::max(highY, int(box[size_t(2 + 3 * vertex + 1)]));
	}
	REQUIRE(highY - lowY > 100);
	// The wall on the box's -z side put at a distance from Mario on z, facing him. The wall
	// checks are made 30 and 60 units above his feet, and the wall's middle is put between
	// the two. The platform moves on 10 units before Mario's update, as on every frame.
	auto placeWall = [&](float distance)
	{
		for (GameView* v : { &vg, &vc })
		{
			Object& platform = v->pool[BitFsTrackPlatformSlot];
			platform.oPosX = v->mario->pos[0];
			platform.oPosY = v->mario->pos[1] + 45.0f - 0.5f * float(lowY + highY);
			platform.oPosZ = v->mario->pos[2] + BitFsTrackPlatformNearEdge + distance;
		}
	};
	auto wallDistance = [](const GameView& v)
	{
		return v.pool[BitFsTrackPlatformSlot].oPosZ - BitFsTrackPlatformNearEdge - v.mario->pos[2];
	};
	auto showsPlatform = [](const GameView& v)
	{
		return (v.mario->floor != nullptr && v.Slot(v.mario->floor->object) == BitFsTrackPlatformSlot)
			|| (v.mario->ceil != nullptr && v.Slot(v.mario->ceil->object) == BitFsTrackPlatformSlot)
			|| v.Slot(v.mario->marioObj->platform) == BitFsTrackPlatformSlot;
	};

	const int64_t slotG = game.SaveState();
	const int64_t slotC = corner.SaveState();
	const float zBefore = vg.mario->pos[2];
	const Surface* const wallBefore = vg.mario->wall;
	const uint16_t actionStateBefore = vg.mario->actionState;

	placeWall(30.0f);
	play();
	// He is still idle, and his action made no check of its own: the idle action's one
	// check, of the floor behind him, comes only on a frame that ends a turn of his head,
	// which changes the action's state.
	CHECK(vg.mario->action == ACT_IDLE);
	CHECK(vg.mario->actionState == actionStateBefore);
	// The game pushed him out to 50 units from the wall. The wall's triangles are loaded at
	// whole units, so the distance from the platform's position is within a unit of that.
	CHECK(vg.mario->pos[2] < zBefore - 5.0f);
	CHECK(std::fabs(wallDistance(vg) - 50.0f) < 1.5f);
	// Nothing the game keeps of Mario shows the platform: not his floor, his ceiling or the
	// platform he stands on, and the frame did not set his wall.
	CHECK(!showsPlatform(vg));
	CHECK(vg.mario->wall == wallBefore);
	// The corner's Mario is the game's, and the corner has the contact, at the platform's
	// index, which counts for a squish cancel.
	const std::string pushed = Parity::Diff(vg, vc, CornerObjects, options);
	if (!pushed.empty())
		MESSAGE("the corner differs from the game after the push: " << pushed);
	CHECK(pushed.empty());
	CHECK(!showsPlatform(vc));
	CHECK(*contact == BitFsTrackPlatformIndex(vc.pool[BitFsTrackPlatformSlot]));
	CHECK(*contact >= BitFsTrackPlatformContactFrom);
	MESSAGE("a wall of the track platform 30 units from an idle Mario: he moves " << zBefore - vg.mario->pos[2] << " units on z, to " << wallDistance(vg)
		<< " from the wall; the corner's record is " << *contact << ", the platform's index");

	// The same frame with the wall 80 units away.
	game.LoadState(slotG);
	corner.LoadState(slotC);
	placeWall(80.0f);
	play();
	CHECK(vg.mario->action == ACT_IDLE);
	CHECK(wallDistance(vg) > 60.0f);
	CHECK(std::fabs(vg.mario->pos[2] - zBefore) < 5.0f);
	const std::string clear = Parity::Diff(vg, vc, CornerObjects, options);
	if (!clear.empty())
		MESSAGE("the corner differs from the game with the wall out of reach: " << clear);
	CHECK(clear.empty());
	CHECK(*contact == -1);
	game.DisposeState(slotG);
	corner.DisposeState(slotC);
}

// A punch's wall check (interaction.c, check_kick_or_punch_wall; the maintainer, 2026-12-07).
// While Mario punches, the game looks for a wall around a point 50 units ahead of him and 80
// above his feet, within 5 units. No step makes this check: it comes before his action runs.
// A hit turns the standing punch into the moving punch and sends him backward at 48. The
// ending punches on purpose, in its PUNCH_CANCEL move, so this check can be a squish
// cancel's contact.
//
// An idle Mario punches. Before every frame the track platform is written, on the game and
// on the corner, with a wall of its box 2 units past that point on z, and the wall's lower
// edge 76 units above his feet. His own wall checks are made 60 units above his feet at the
// most and reach 50 units, so they pass under the wall while he stands and punches. On the
// frame of the hit he slides back up the slope, 13 units higher, and the test follows his
// quarter steps: each is still under the wall, or too far from it. So the punch's check is
// the only one that can find the wall. The platform is given a track of the test's own, along
// x, and the facing a platform moving that way turns to, so the wall stays where it is on
// z. The game turns the punch into the moving punch, the corner's Mario is the game's on
// every frame, and the corner has the contact from that frame on, not before. With the wall
// 12 units past the point the punch finds nothing and nothing is recorded.
TEST_CASE("BitfsCorner: a punch that finds a wall of the track platform is a contact"
	* doctest::skip(!HaveDll() || TrackMovie().empty()))
{
	GameAndCorner pair(BitfsCornerObjects::All(), TrackMovie(), TrackFramePassing, false);
	LibSm64& game = pair.at.game;
	BitfsCorner& corner = pair.corner;
	GameView vg = GameView::Read(game);
	GameView vc = GameView::Read(corner);
	const int32_t* contact = static_cast<const int32_t*>(corner.addr("trackPlatformContactIndex"));
	Options options;
	options.cameraYawOnly = true;
	options.particles = false;
	options.unmodelledAbsent = true;
	auto play = [&](const Inputs& inputs)
	{
		game.setInputs(inputs);
		corner.setInputs(inputs);
		game.FrameAdvance();
		corner.FrameAdvance();
	};

	// Mario stands still until he is idle.
	for (int f = 0; f < 300 && (vg.mario->action != ACT_IDLE || vc.mario->action != ACT_IDLE); f++)
		play(Inputs());
	REQUIRE(vg.mario->action == ACT_IDLE);
	REQUIRE(vc.mario->action == ACT_IDLE);
	REQUIRE(Parity::Diff(vg, vc, CornerObjects, options).empty());
	CHECK(*contact == -1);

	// The platform's box, from its collision data: its lowest y and its greatest z.
	const std::vector<int16_t>& box = pair.level->CollisionOf(BitFsTrackPlatformSlot)->data;
	int lowY = box[3];
	int highZ = box[4];
	for (int vertex = 0; vertex < box[1]; vertex++)
	{
		lowY = std::min(lowY, int(box[size_t(2 + 3 * vertex + 1)]));
		highZ = std::max(highZ, int(box[size_t(2 + 3 * vertex + 2)]));
	}

	// The platform written so that the wall of its box that faces -z is `past` units past
	// the punch's point on z, to the nearest unit, with its lower edge 76 units above
	// Mario's feet. The platform is turned half a turn, so that wall is the side of the box
	// with the greatest z. It moves 10 units along x before Mario's update, as on every
	// frame, and the wall is 614 units long on x. Returns the wall's lower edge and its z.
	struct Wall
	{
		float lowerEdge;
		float z;
	};
	Waypoint track[3] = {};
	auto placeWall = [&](float past)
	{
		const MarioState* m = vg.mario;
		const float pointX = m->pos[0] + 50.0f * sins(uint16_t(m->faceAngle[1]));
		const float pointZ = m->pos[2] + 50.0f * coss(uint16_t(m->faceAngle[1]));
		const int16_t x = int16_t(std::lround(pointX));
		const int16_t lowerEdge = int16_t(std::lround(m->pos[1] + 76.0f));
		const int16_t z = int16_t(std::lround(pointZ + past) + highZ);
		track[0] = Waypoint { 0, { x, int16_t(lowerEdge - lowY), z } };
		track[1] = Waypoint { 1, { int16_t(x + 4000), int16_t(lowerEdge - lowY), z } };
		track[2] = Waypoint { -1, { 0, 0, 0 } };
		for (GameView* v : { &vg, &vc })
		{
			Object& platform = v->pool[BitFsTrackPlatformSlot];
			platform.oPosX = float(x);
			platform.oPosY = float(lowerEdge - lowY);
			platform.oPosZ = float(z);
			platform.oFaceAnglePitch = 0;
			platform.oFaceAngleYaw = -0x8000;
			platform.oFaceAngleRoll = 0;
			platform.oPlatformOnTrackPrevWaypoint = track;
		}
		return Wall { float(lowerEdge), float(z - highZ) };
	};
	auto showsPlatform = [](const GameView& v)
	{
		return (v.mario->floor != nullptr && v.Slot(v.mario->floor->object) == BitFsTrackPlatformSlot)
			|| (v.mario->ceil != nullptr && v.Slot(v.mario->ceil->object) == BitFsTrackPlatformSlot)
			|| (v.mario->wall != nullptr && v.Slot(v.mario->wall->object) == BitFsTrackPlatformSlot)
			|| v.Slot(v.mario->marioObj->platform) == BitFsTrackPlatformSlot;
	};

	// A standing punch, B on its first frame, with the wall written before every frame. Returns
	// the frame, counted from the B press, on which the game turned it into the moving punch;
	// -1 for none. `recordedBefore` is whether the corner had a contact before that frame.
	const int frames = 12;
	auto punch = [&](float past, bool& recordedBefore)
	{
		recordedBefore = false;
		for (int f = 0; f < frames; f++)
		{
			CAPTURE(f);
			const Wall wall = placeWall(past);
			const float yBefore = vg.mario->pos[1];
			const float zBefore = vg.mario->pos[2];
			play(f == 0 ? Inputs(Buttons::B, 0, 0) : Inputs());
			const std::string diff = Parity::Diff(vg, vc, CornerObjects, options);
			if (!diff.empty())
				MESSAGE("the corner differs from the game on frame " << f << " of the punch: " << diff);
			CHECK(diff.empty());
			// His own wall checks: before his action where the frame began, then at each of
			// his four quarter steps, which lie on a line on the slope. The highest is made
			// 60 units above his feet and reaches 50 units. A check finds a wall only at a
			// height on its triangles, so each is under the wall's lower edge or out of reach.
			for (int step = 0; step <= 4; step++)
			{
				CAPTURE(step);
				const float y = yBefore + (vg.mario->pos[1] - yBefore) * float(step) / 4.0f;
				const float z = zBefore + (vg.mario->pos[2] - zBefore) * float(step) / 4.0f;
				CHECK((y + 60.0f < wall.lowerEdge || std::fabs(wall.z - z) > 50.0f));
			}
			CHECK(!showsPlatform(vg));
			CHECK(!showsPlatform(vc));
			if (vg.mario->action == ACT_MOVE_PUNCHING)
				return f;
			recordedBefore = recordedBefore || *contact != -1;
		}
		return -1;
	};

	const int64_t slotG = game.SaveState();
	const int64_t slotC = corner.SaveState();
	bool recordedBefore = false;
	const int hit = punch(2.0f, recordedBefore);
	REQUIRE(hit > 0);
	CHECK(!recordedBefore);
	CHECK(vc.mario->action == ACT_MOVE_PUNCHING);
	CHECK(vg.mario->forwardVel < 0.0f);
	CHECK(*contact == BitFsTrackPlatformIndex(vc.pool[BitFsTrackPlatformSlot]));
	CHECK(*contact >= BitFsTrackPlatformContactFrom);
	MESSAGE("a wall of the track platform 2 units past the punch's point: the game turns the punch into the moving punch on frame " << hit
		<< " after the B press, at a speed of " << vg.mario->forwardVel << ", facing " << vg.mario->faceAngle[1] << "; the corner's record is " << *contact << ", the platform's index");

	// The same punch with the wall 12 units past the point.
	game.LoadState(slotG);
	corner.LoadState(slotC);
	CHECK(*contact == -1);
	CHECK(punch(12.0f, recordedBefore) == -1);
	CHECK(!recordedBefore);
	CHECK(*contact == -1);
	game.DisposeState(slotG);
	corner.DisposeState(slotC);
}
