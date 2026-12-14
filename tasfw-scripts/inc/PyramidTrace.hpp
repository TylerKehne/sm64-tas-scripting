#pragma once

#include <Sm64Resource.hpp>
#include <tasfw/Script.hpp>

#include <cstdint>
#include <string>
#include <vector>

// The two tilting pyramids as the game stores them, and Mario's floor and ceiling, one sample
// per frame of a frame range of the source movie: each pyramid's normal, the two triangles of
// its top (its floors) and its four sides (its ceilings) as the game made them that frame, and
// the order find_floor and find_ceil test them in; Mario's place, action, platform, floor and
// floor height, ceiling and ceiling height. scripts/sc_db_pyramid_test.py compares the
// solutions database's pyramid macros with these, value for value (docs/solutions-database.md,
// "The pyramid on a frame"); `dllcheck --pyramid` prints them. Reads through ReadState(), each
// symbol resolved once. Not a hot path.
class PyramidTrace : public TopLevelScript<Sm64Resource>
{
public:
	struct Triangle
	{
		int16_t vertices[3][3] = {}; // vertex1, vertex2 and vertex3, each x, y, z
		float normal[3] = {};
		float originOffset = 0;
	};

	struct Pyramid
	{
		int slot = 0;                  // its gObjectPool slot (BitFsExpectedObjects)
		float normal[3] = {};          // oTiltingPyramidNormalX, Y and Z
		Triangle top[2];               // the top's two triangles, its floors, in the order the game loaded them
		int floors = 0;                // the floors of the pyramid that the surface pool holds: the top's two
		std::vector<int> floorOrder;   // the top's triangles (0, 1: as loaded) in the order the floor list of the cell holding the pyramid's home has them
		Triangle sides[4];             // its four sides, its ceilings, in the order the game loaded them
		int ceilings = 0;              // the ceilings of the pyramid that the surface pool holds: the four sides
		std::vector<int> ceilingOrder; // the sides (0 to 3: as loaded) in the order the ceiling list of that cell has them
	};

	struct Sample
	{
		int64_t frame = 0;
		float marioPos[3] = {};
		uint32_t action = 0;
		int platform = -1;           // Mario's platform: a pyramid's slot, 0 for another object, -1 for none
		int floorSlot = -1;          // Mario's floor: the slot of the pyramid whose top it is, 0 for another surface, -1 for none
		int floorTriangle = -1;      // and which of that top's triangles, as loaded
		float floorHeight = 0;
		int ceilSlot = -1;           // Mario's ceiling: the slot of the pyramid whose side it is, 0 for another surface, -1 for none
		int ceilSide = -1;           // and which of that pyramid's sides, as loaded
		float ceilHeight = 0;
		Pyramid pyramids[2];

		std::string Describe() const;
	};

	class CustomScriptStatus
	{
	public:
		std::vector<Sample> samples; // one per frame, firstFrame..lastFrame
	};
	CustomScriptStatus CustomStatus = CustomScriptStatus();

	PyramidTrace(int64_t firstFrame, int64_t lastFrame) : _firstFrame(firstFrame), _lastFrame(lastFrame) {}

	bool validation() override { return _firstFrame >= 0 && _lastFrame >= _firstFrame; }
	bool execution() override;
	bool assertion() override { return true; }

private:
	int64_t _firstFrame;
	int64_t _lastFrame;

	// A surface of the game's as a Triangle.
	static Triangle Copied(const Surface& surface);
};
