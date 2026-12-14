#include <PyramidTrace.hpp>

#include <BitFsObjects.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/SurfaceLoad.hpp>
#include <sm64/Types.hpp>

#include <iomanip>
#include <sstream>

// One line, key=value fields separated by spaces, lists by commas, every float with the nine
// digits that tell it from its neighbours: what scripts/sc_db_pyramid_test.py reads.
std::string PyramidTrace::Sample::Describe() const
{
	std::ostringstream out;
	out << std::setprecision(9);
	out << "frame=" << frame << " marioPos=" << marioPos[0] << "," << marioPos[1] << "," << marioPos[2] << " action=0x" << std::hex
		<< std::uppercase << std::setw(8) << std::setfill('0') << action << std::dec << std::setfill(' ') << " platform=" << platform
		<< " floor=" << floorSlot << ":" << floorTriangle << " floorHeight=" << floorHeight << " ceil=" << ceilSlot << ":" << ceilSide
		<< " ceilHeight=" << ceilHeight;
	auto put = [&out](const Triangle& tri)
	{
		for (int v = 0; v < 3; v++)
			out << tri.vertices[v][0] << "," << tri.vertices[v][1] << "," << tri.vertices[v][2] << ",";
		out << tri.normal[0] << "," << tri.normal[1] << "," << tri.normal[2] << "," << tri.originOffset;
	};
	auto list = [&out](const std::vector<int>& order)
	{
		for (size_t i = 0; i < order.size(); i++)
			out << (i == 0 ? "" : ",") << order[i];
	};
	for (const Pyramid& pyramid : pyramids)
	{
		const std::string key = " p" + std::to_string(pyramid.slot) + ".";
		out << key << "normal=" << pyramid.normal[0] << "," << pyramid.normal[1] << "," << pyramid.normal[2] << key << "floors="
			<< pyramid.floors;
		for (int t = 0; t < 2; t++)
		{
			out << key << "top" << t << "=";
			put(pyramid.top[t]);
		}
		out << key << "floorOrder=";
		list(pyramid.floorOrder);
		out << key << "ceilings=" << pyramid.ceilings;
		for (int t = 0; t < 4; t++)
		{
			out << key << "side" << t << "=";
			put(pyramid.sides[t]);
		}
		out << key << "ceilingOrder=";
		list(pyramid.ceilingOrder);
	}
	return out.str();
}

bool PyramidTrace::execution()
{
	MarioState* const* marioState = static_cast<MarioState* const*>(ReadState("gMarioState"));
	const Object* objectPool = static_cast<const Object*>(ReadState("gObjectPool"));
	Surface* const* surfacePool = static_cast<Surface* const*>(ReadState("sSurfacePool"));
	const int32_t* numStatic = static_cast<const int32_t*>(ReadState("gNumStaticSurfaces"));
	const int32_t* allocated = static_cast<const int32_t*>(ReadState("gSurfacesAllocated"));
	const SpatialPartitionCell* cells = static_cast<const SpatialPartitionCell*>(ReadState("gDynamicSurfacePartition"));
	const int slots[2] = { BitFsExpectedObjects[1].slot, BitFsExpectedObjects[0].slot }; // 83, then 84

	LongLoad(_firstFrame);
	CustomStatus.samples.reserve(size_t(_lastFrame - _firstFrame + 1));
	for (int64_t frame = _firstFrame; frame <= _lastFrame; frame++)
	{
		Sample s;
		s.frame = frame;
		const Surface* floors[2][2] = {};
		const Surface* ceilings[2][4] = {};
		for (int p = 0; p < 2; p++)
		{
			Pyramid& pyramid = s.pyramids[p];
			const Object& object = objectPool[slots[p]];
			pyramid.slot = slots[p];
			pyramid.normal[0] = object.oTiltingPyramidNormalX;
			pyramid.normal[1] = object.oTiltingPyramidNormalY;
			pyramid.normal[2] = object.oTiltingPyramidNormalZ;
			// The objects' surfaces follow the level's in the pool, in the order they were loaded
			// this frame. The pyramid's floors are its top's two triangles, and its ceilings its
			// four sides, which face down: told apart as add_surface_to_cell tells them, by the
			// normal's y against 0.01 in 64 bits.
			for (int32_t i = *numStatic; i < *allocated; i++)
			{
				const Surface& surface = (*surfacePool)[i];
				if (surface.object != &object)
					continue;
				if (surface.normal.y > 0.01)
				{
					if (pyramid.floors < 2)
					{
						pyramid.top[pyramid.floors] = Copied(surface);
						floors[p][pyramid.floors] = &surface;
					}
					pyramid.floors++;
				}
				else if (surface.normal.y < -0.01)
				{
					if (pyramid.ceilings < 4)
					{
						pyramid.sides[pyramid.ceilings] = Copied(surface);
						ceilings[p][pyramid.ceilings] = &surface;
					}
					pyramid.ceilings++;
				}
			}
			// find_floor and find_ceil test a cell's floors and ceilings in the order of its lists.
			// Every triangle of the pyramid is in the cell that holds its home: its tip is there,
			// and its top is over it.
			int cellX = ((int(object.oHomeX) + LEVEL_BOUNDARY_MAX) / CELL_SIZE) & NUM_CELLS_INDEX;
			int cellZ = ((int(object.oHomeZ) + LEVEL_BOUNDARY_MAX) / CELL_SIZE) & NUM_CELLS_INDEX;
			const SpatialPartitionCell& cell = cells[cellZ * NUM_CELLS + cellX];
			for (const SurfaceNode* node = cell[SPATIAL_PARTITION_FLOORS].next; node != nullptr; node = node->next)
				for (int t = 0; t < 2; t++)
					if (floors[p][t] != nullptr && node->surface == floors[p][t])
						pyramid.floorOrder.push_back(t);
			for (const SurfaceNode* node = cell[SPATIAL_PARTITION_CEILS].next; node != nullptr; node = node->next)
				for (int t = 0; t < 4; t++)
					if (ceilings[p][t] != nullptr && node->surface == ceilings[p][t])
						pyramid.ceilingOrder.push_back(t);
		}
		if (const MarioState* m = *marioState)
		{
			for (int i = 0; i < 3; i++)
				s.marioPos[i] = m->pos[i];
			s.action = m->action;
			s.floorHeight = m->floorHeight;
			s.ceilHeight = m->ceilHeight;
			if (m->marioObj != nullptr && m->marioObj->platform != nullptr)
			{
				s.platform = 0;
				for (int p = 0; p < 2; p++)
					if (m->marioObj->platform == &objectPool[slots[p]])
						s.platform = slots[p];
			}
			if (m->floor != nullptr)
			{
				s.floorSlot = 0;
				for (int p = 0; p < 2; p++)
					for (int t = 0; t < 2; t++)
						if (m->floor == floors[p][t])
						{
							s.floorSlot = slots[p];
							s.floorTriangle = t;
						}
			}
			if (m->ceil != nullptr)
			{
				s.ceilSlot = 0;
				for (int p = 0; p < 2; p++)
					for (int t = 0; t < 4; t++)
						if (m->ceil == ceilings[p][t])
						{
							s.ceilSlot = slots[p];
							s.ceilSide = t;
						}
			}
		}
		CustomStatus.samples.push_back(std::move(s));
		if (frame < _lastFrame)
			AdvanceFrameRead();
	}
	return true;
}

PyramidTrace::Triangle PyramidTrace::Copied(const Surface& surface)
{
	Triangle tri;
	const Vec3s* vertices[3] = { &surface.vertex1, &surface.vertex2, &surface.vertex3 };
	for (int v = 0; v < 3; v++)
		for (int a = 0; a < 3; a++)
			tri.vertices[v][a] = (*vertices[v])[a];
	tri.normal[0] = surface.normal.x;
	tri.normal[1] = surface.normal.y;
	tri.normal[2] = surface.normal.z;
	tri.originOffset = surface.originOffset;
	return tri;
}
