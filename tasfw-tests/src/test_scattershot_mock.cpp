#include <doctest/doctest.h>
#include <Scattershot.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <tasfw/testing/MockResource.hpp>
#include <tasfw/testing/PerfAccess.hpp>

// A scattershot on the mock resource (ROADMAP 3.13): the search machinery without the game,
// in milliseconds and deterministically. Pinned here: a seed reproduces its search (the same
// shots, scripts, blocks and solutions, and the same resource work), single-threaded and on
// two threads in deterministic mode; a tight savestate limit changes replays and nothing
// else; a state bin that is not a function of state is caught by the base-block
// validation of ROADMAP 4.5; and the CSV: with the period below 0 there is none and no row
// is asked for (ROADMAP 4.37), at 0 it holds the rows a script forces and no others, above
// 0 the sampled rows as well, and in all three the search is the same; two searches that
// start in the same second write a CSV each (ROADMAP 4.51).

namespace fs = std::filesystem;

namespace
{
	using Bin = BinaryStateBin<4>;
	using SS = Scattershot<Bin, MockResource, DefaultMetricScript<MockResource>, DefaultState>;
	using Thread = ScattershotThread<Bin, MockResource, DefaultMetricScript<MockResource>, DefaultState>;
	using Solution = ScattershotSolution<DefaultState>;

	// The run's totals, copied out by every thread when it finishes (assertion runs after
	// execution), so the last thread to finish leaves the final values.
	struct Counts
	{
		uint64_t shots = 0;
		uint64_t scripts = 0;
		uint64_t blocks = 0;
		uint64_t validationFailures = 0;
		uint64_t forcedChecks = 0; // the times a CsvShot was asked whether to force its row into the CSV
		uint64_t csvRows = 0;      // the rows a CsvShot was asked for
	};

	class MockShot : public Thread
	{
	public:
		// `binDependsOnHistory` makes GetStateBin count its own calls, a bin that is not a
		// function of state: what hard rule 3 forbids and the base-block validation catches.
		MockShot(SS& scattershot, Counts& counts, bool binDependsOnHistory)
			: Thread(scattershot), _scattershot(&scattershot), _counts(&counts), _binDependsOnHistory(binDependsOnHistory) {}

		bool assertion() override
		{
			#pragma omp critical (mockshotcounts)
			{
				_counts->shots = PerfAccess::TotalShots(*_scattershot);
				_counts->scripts = PerfAccess::ScriptCount(*_scattershot);
				_counts->blocks = PerfAccess::BlockCount(*_scattershot);
				_counts->validationFailures = PerfAccess::ValidationFailures(*_scattershot);
			}
			return true;
		}

		void SelectMovementOptions() override { AddMovementOption(BasicMoves::RANDOM_YAW); }

		// One frame of a stick from the pellet's RNG. Buttons stay zero: ValidateCourseAndArea
		// reads two symbols through addr, which the mock answers with its pad, so a button
		// change would read as a level change.
		bool ApplyMovement() override
		{
			uint64_t r = GetTempRng();
			AdvanceFrameWrite(Inputs(0, int8_t(int(r % 121) - 60), int8_t(int((r >> 8) % 121) - 60)));
			return true;
		}

		Bin GetStateBin() override
		{
			Bin bin;
			uint8_t cursor = 0;
			bin.AddValueBits(cursor, 16, uint64_t(GetCurrentFrame() - uint64_t(config.StartFrame)));
			bin.AddValueBits(cursor, 8, *(uint64_t*)ReadState("checksum") >> 56);
			if (_binDependsOnHistory && GetCurrentFrame() > uint64_t(config.StartFrame))
				bin.AddValueBits(cursor, 8, uint64_t(++_calls & 0xFF));
			return bin;
		}

		bool ValidateState() override { return true; }
		float GetStateFitness() override { return float(*(uint64_t*)ReadState("checksum") % 1000); }
		bool IsSolution() override { return GetCurrentFrame() >= uint64_t(config.StartFrame) + 6; }

	private:
		SS* _scattershot;
		Counts* _counts;
		bool _binDependsOnHistory;
		uint32_t _calls = 0;
	};

	// A script with moves of its own: a public nested `enum class CustomMoves`, the magic name,
	// goes through the same three calls as BasicMoves and is typed to this class
	// (ROADMAP 3.8, Phase 5 "Per-scenario movement options").
	class CustomShot : public MockShot
	{
	public:
		using MockShot::MockShot;

		enum class CustomMoves
		{
			DASH,
			WAIT
		};

		void SelectMovementOptions() override
		{
			AddMovementOption(BasicMoves::RANDOM_YAW);
			AddRandomMovementOption({ { CustomMoves::DASH, 3 }, { CustomMoves::WAIT, 1 } });
		}

		bool ApplyMovement() override
		{
			uint64_t r = GetTempRng();
			if (CheckMovementOptions(CustomMoves::DASH))
				AdvanceFrameWrite(Inputs(0, int8_t(int(r % 121) - 60), int8_t(int((r >> 8) % 121) - 60)));
			else
				AdvanceFrameWrite(Inputs(0, int8_t(int(r % 11) - 5), int8_t(int((r >> 8) % 11) - 5)));
			return true;
		}
	};

	// A script that forces every new block's row into the CSV, as the ending forces its
	// departures and catches, and counts what the export asks of it.
	class CsvShot : public MockShot
	{
	public:
		CsvShot(SS& scattershot, Counts& counts, bool binDependsOnHistory)
			: MockShot(scattershot, counts, binDependsOnHistory), _csvCounts(&counts) {}

		std::string GetCsvLabels() override { return "MockFrame"; }

		bool ForceAddToCsv() override
		{
			#pragma omp critical (mockshotcounts)
			{
				_csvCounts->forcedChecks++;
			}
			return true;
		}

		std::string GetCsvRow() override
		{
			#pragma omp critical (mockshotcounts)
			{
				_csvCounts->csvRows++;
			}
			return std::to_string(GetCurrentFrame());
		}

	private:
		Counts* _csvCounts;
	};

	enum class ForeignOption
	{
		Other
	};

	// The calls are typed to the script's own enum: another script's enum, or an enum of a
	// script that has none, is a compile error rather than a silent mismatch. Checked from
	// a class derived from the script, where scripts make the calls (they are protected;
	// a requires-expression outside a template is also ill-formed when its call is).
	template <class TShot>
	struct Probe : TShot
	{
		template <class TOption>
		static constexpr bool Checks = requires(Probe& s, TOption option) { s.CheckMovementOptions(option); };
		template <class TOption>
		static constexpr bool Draws = requires(Probe& s, TOption option) { s.AddRandomMovementOption({ { option, 1.0 } }); };
	};

	static_assert(Probe<CustomShot>::Checks<CustomShot::CustomMoves>);
	static_assert(Probe<CustomShot>::Checks<BasicMoves>);
	static_assert(!Probe<CustomShot>::Checks<ForeignOption>);
	static_assert(!Probe<MockShot>::Checks<CustomShot::CustomMoves>);
	static_assert(Probe<CustomShot>::Draws<CustomShot::CustomMoves>);
	static_assert(!Probe<CustomShot>::Draws<ForeignOption>);

	struct Run
	{
		Counts counts;
		std::vector<Solution> solutions;
		uint64_t frameAdvances = 0;
		uint64_t saves = 0;
		uint64_t loads = 0;
		uint64_t evictions = 0;
	};

	// A movie of four neutral-ish frames before the start frame, written once per process,
	// and the directory the diagnostics' error.m64 goes to.
	const fs::path& ScratchDirectory()
	{
		static fs::path dir = [] {
			fs::path d = fs::temp_directory_path() / "tasfw-tests-scattershot-mock";
			fs::create_directories(d);
			M64 movie(d / "start.m64");
			for (uint64_t i = 0; i < 4; i++)
				movie.frames[i] = Inputs(0, int8_t(10 + i), int8_t(-10));
			REQUIRE(movie.save() == 1);
			return d;
		}();
		return dir;
	}

	Configuration MakeConfig(int threads, int seed, bool deterministic, long long maxShots)
	{
		Configuration cfg {};
		cfg.StartFrame = 4;
		cfg.PelletMaxScripts = 3;
		cfg.PelletMaxFrameDistance = 8;
		cfg.MaxBlocks = 4096;
		cfg.TotalThreads = threads;
		cfg.MaxShots = maxShots;
		cfg.PelletsPerShot = 4;
		cfg.ShotsPerUpdate = 1000000; // no progress lines
		cfg.StartFromRootEveryNShots = 8;
		cfg.MaxConsecutiveFailedPellets = 4;
		cfg.MaxSolutions = 1000; // never reached, so every shot runs; zero would record no solution at all
		cfg.Seed = seed;
		cfg.FitnessTieGoesToNewBlock = false;
		cfg.Deterministic = deterministic;
		cfg.CsvSamplePeriod = -1; // no CSV
		cfg.M64Path = ScratchDirectory() / "start.m64";
		cfg.CsvOutputDirectory = ScratchDirectory().string() + std::string(1, char(fs::path::preferred_separator));
		cfg.SetResourcePaths(std::vector<std::string>(size_t(threads), "mock")); // one resource per thread; the names are not used
		return cfg;
	}

	template <class TShot = MockShot>
	Run RunSearch(int threads, int seed, bool deterministic, long long maxShots = 24, bool binDependsOnHistory = false, int64_t slotLimitBytes = 0,
		const std::vector<Solution>* inputs = nullptr, int csvSamplePeriod = -1)
	{
		Configuration cfg = MakeConfig(threads, seed, deterministic, maxShots);
		cfg.CsvSamplePeriod = csvSamplePeriod;
		std::vector<MockResource> resources(static_cast<size_t>(threads));
		for (MockResource& resource : resources)
		{
			resource.useCostModel = false; // no timing-dependent saves: every count is exact (as Tier C runs)
			if (slotLimitBytes > 0)
				PerfAccess::SetSlotLimit(resource, slotLimitBytes);
		}

		Run run;
		auto builder = inputs ? TShot::ConfigureScattershot(cfg).PipeFrom(*inputs) : TShot::ConfigureScattershot(cfg);
		run.solutions = builder
			.ImportResourcePerThread([&](int threadId) { return &resources[size_t(threadId)]; })
			.template Run<TShot>(run.counts, binDependsOnHistory); // `template`: dependent object (docs/compilers.md)
		for (const MockResource& resource : resources)
		{
			run.frameAdvances += resource.work.frameAdvances;
			run.saves += resource.work.saves;
			run.loads += resource.work.loads;
			run.evictions += resource.work.evictions;
		}
		return run;
	}

	bool SameSolutions(const std::vector<Solution>& a, const std::vector<Solution>& b)
	{
		if (a.size() != b.size())
			return false;
		for (size_t i = 0; i < a.size(); i++)
			if (a[i].m64Diff.frames != b[i].m64Diff.frames)
				return false;
		return true;
	}

	void CheckSameSearch(const Run& a, const Run& b)
	{
		CHECK(a.counts.shots == b.counts.shots);
		CHECK(a.counts.scripts == b.counts.scripts);
		CHECK(a.counts.blocks == b.counts.blocks);
		CHECK(a.counts.validationFailures == b.counts.validationFailures);
		CHECK(SameSolutions(a.solutions, b.solutions));
	}

	// The CSVs a search with the CSV on has written into the scratch directory: csv_ and the
	// time it started.
	std::vector<fs::path> CsvFiles()
	{
		std::vector<fs::path> files;
		for (const fs::directory_entry& entry : fs::directory_iterator(ScratchDirectory()))
		{
			if (entry.path().filename().string().starts_with("csv_") && entry.path().extension() == ".csv")
				files.push_back(entry.path());
		}
		return files;
	}

	// What a CSV holds: its rows, the labels' line not counted, and how many of them the
	// period chose. A row's third column, Sampled, is 1 for those and 0 for a forced row.
	struct CsvContents
	{
		uint64_t rows = 0;
		uint64_t sampled = 0;
	};

	CsvContents ReadCsv(const fs::path& file)
	{
		std::ifstream in(file);
		CsvContents contents;
		std::string line;
		std::getline(in, line); // the labels
		while (std::getline(in, line))
		{
			contents.rows++;
			size_t second = line.find(',', line.find(',') + 1);
			if (second != std::string::npos && line.compare(second + 1, 2, "1,") == 0)
				contents.sampled++;
		}
		return contents;
	}

	// The one CSV a run wrote, read and then removed, so that the next run's is the only one.
	CsvContents TakeCsv()
	{
		std::vector<fs::path> files = CsvFiles();
		REQUIRE(files.size() == 1);
		CsvContents contents = ReadCsv(files[0]);
		fs::remove(files[0]);
		return contents;
	}
}

TEST_CASE("A seed reproduces its search on the mock resource, and another seed does not")
{
	Run first = RunSearch(1, 3, true);
	Run again = RunSearch(1, 3, true);
	REQUIRE(first.counts.shots > 0);
	REQUIRE(first.counts.scripts > 0);
	REQUIRE(first.counts.blocks > 1);
	CHECK(first.counts.validationFailures == 0);
	CheckSameSearch(first, again);
	CHECK(first.frameAdvances == again.frameAdvances);
	CHECK(first.saves == again.saves);
	CHECK(first.loads == again.loads);
	CHECK(first.evictions == 0);

	Run other = RunSearch(1, 4, true);
	CHECK((other.counts.scripts != first.counts.scripts || other.counts.blocks != first.counts.blocks
		|| !SameSolutions(other.solutions, first.solutions)));
}

TEST_CASE("Two threads in deterministic mode reproduce their search too")
{
	Run first = RunSearch(2, 3, true);
	Run again = RunSearch(2, 3, true);
	REQUIRE(first.counts.scripts > 0);
	CheckSameSearch(first, again);
	CHECK(first.frameAdvances == again.frameAdvances);
	CHECK(first.loads == again.loads);
}

// The deterministic queue serves every thread's k-th call in thread order (ROADMAP 3.8);
// with more threads than two and enough shots for them to finish at different times, the
// retirements come in a timing-dependent order that must not reach the search.
TEST_CASE("Four threads in deterministic mode reproduce their search, over several shots each")
{
	Run first = RunSearch(4, 3, true, 96);
	Run again = RunSearch(4, 3, true, 96);
	REQUIRE(first.counts.shots > 48);
	REQUIRE(first.counts.scripts > 0);
	CheckSameSearch(first, again);
	CHECK(first.frameAdvances == again.frameAdvances);
	CHECK(first.loads == again.loads);

	Run three = RunSearch(3, 3, true, 96);
	Run threeAgain = RunSearch(3, 3, true, 96);
	CheckSameSearch(three, threeAgain);
	CHECK(three.frameAdvances == threeAgain.frameAdvances);
}

TEST_CASE("A script's own CustomMoves enum goes through the same calls and its search reproduces")
{
	Run first = RunSearch<CustomShot>(1, 3, true);
	Run again = RunSearch<CustomShot>(1, 3, true);
	REQUIRE(first.counts.scripts > 0);
	CheckSameSearch(first, again);
	CHECK(first.frameAdvances == again.frameAdvances);

	// The custom draw changes the search: the same seed without it is a different search.
	Run plain = RunSearch<MockShot>(1, 3, true);
	CHECK((plain.counts.scripts != first.counts.scripts || plain.counts.blocks != first.counts.blocks
		|| !SameSolutions(plain.solutions, first.solutions)));

	Run four = RunSearch<CustomShot>(4, 3, true, 96);
	Run fourAgain = RunSearch<CustomShot>(4, 3, true, 96);
	CheckSameSearch(four, fourAgain);
	CHECK(four.frameAdvances == fourAgain.frameAdvances);
}

TEST_CASE("Piped-in solutions reproduce in deterministic mode, on three threads with two inputs")
{
	// The inputs are solutions of a single-thread search. They are handed out in rounds every
	// thread takes part in, so every thread makes the same number of queue calls and the
	// tickets pair up thread by thread (ROADMAP 3.14); with two inputs on three threads one
	// thread has none in the only round, with three on two threads the second round is short.
	Run source = RunSearch(1, 3, true, 96);
	REQUIRE(source.solutions.size() >= 3);
	std::vector<Solution> two(source.solutions.begin(), source.solutions.begin() + 2);
	std::vector<Solution> three(source.solutions.begin(), source.solutions.begin() + 3);

	Run first = RunSearch(3, 5, true, 24, false, 0, &two);
	Run again = RunSearch(3, 5, true, 24, false, 0, &two);
	REQUIRE(first.counts.scripts > 0);
	CheckSameSearch(first, again);
	CHECK(first.frameAdvances == again.frameAdvances);

	// The inputs change the search: the same seed without them is a different search.
	Run plain = RunSearch(3, 5, true);
	CHECK((plain.counts.blocks != first.counts.blocks || plain.counts.scripts != first.counts.scripts
		|| !SameSolutions(plain.solutions, first.solutions)));

	Run more = RunSearch(2, 5, true, 24, false, 0, &three);
	Run moreAgain = RunSearch(2, 5, true, 24, false, 0, &three);
	CheckSameSearch(more, moreAgain);
	CHECK(more.frameAdvances == moreAgain.frameAdvances);
}

TEST_CASE("A tight savestate limit evicts and replays, and changes nothing about the search")
{
	Run roomy = RunSearch(1, 3, true);
	// One slot at a time: the search keeps two alive (the start frame's and the shot's), so
	// the shot's save evicts the other and loads back to the start replay from the start save.
	Run tight = RunSearch(1, 3, true, 24, false, int64_t(2 * sizeof(MockState)) - 1);
	CheckSameSearch(roomy, tight);
	CHECK(tight.evictions > 0);
	CHECK(tight.frameAdvances > roomy.frameAdvances);
	CHECK(tight.loads <= roomy.loads);
}

TEST_CASE("A state bin that is not a function of state fails base-block validation and is counted")
{
	// Every decoded block's bin differs from the one recorded, so every shot from a decoded
	// block fails; shots from the root block, whose bin is honest, pass (ROADMAP 4.5).
	Run broken = RunSearch(1, 3, true, 6, true);
	CHECK(broken.counts.validationFailures > 0);
	CHECK(broken.counts.validationFailures < broken.counts.shots);
	CHECK(fs::exists(ScratchDirectory() / "error.m64")); // the diagnostics' dump of the failing block's inputs
}

TEST_CASE("The CSV period: below 0 no CSV, at 0 the forced rows alone, above 0 the sampled rows too, and the search is the same")
{
	for (const fs::path& file : CsvFiles())
		fs::remove(file);

	// The script forces every row. With the period below 0 no CSV is opened, so the export
	// asks the script nothing. Until 2026-12-09 a run without a CSV asked whether to force
	// each new block's row and tried to write every forced row to the file that was never
	// opened: five tries and nine lines of errors a row (ROADMAP 4.37).
	Run off = RunSearch<CsvShot>(2, 3, true);
	REQUIRE(off.counts.blocks > 1);
	CHECK(off.counts.forcedChecks == 0);
	CHECK(off.counts.csvRows == 0);
	CHECK(CsvFiles().empty());

	// The CSV is not part of the search: at every period the same seed finds the same with
	// the same work, and only the export's own calls differ.
	auto checkSameSearch = [&](const Run& with)
	{
		CheckSameSearch(off, with);
		CHECK(with.frameAdvances == off.frameAdvances);
		CHECK(with.saves == off.saves);
		CHECK(with.loads == off.loads);
	};

	// At 0 the CSV holds the forced rows and nothing else: the script is asked about every
	// row, the root's included, each row it forces is written once, and none is sampled.
	Run forced = RunSearch<CsvShot>(2, 3, true, 24, false, 0, nullptr, 0);
	checkSameSearch(forced);
	CHECK(forced.counts.forcedChecks > 0);
	CHECK(forced.counts.csvRows == forced.counts.forcedChecks);
	CsvContents forcedCsv = TakeCsv();
	CHECK(forcedCsv.rows == forced.counts.csvRows);
	CHECK(forcedCsv.sampled == 0);

	// With a period no run reaches, the root's row is sampled, so the script is not asked
	// about it, and every later row is forced. Each is written once.
	Run sampled = RunSearch<CsvShot>(2, 3, true, 24, false, 0, nullptr, 1000000);
	checkSameSearch(sampled);
	CHECK(sampled.counts.forcedChecks > 0);
	CHECK(sampled.counts.csvRows == sampled.counts.forcedChecks + 1);
	CsvContents sampledCsv = TakeCsv();
	CHECK(sampledCsv.rows == sampled.counts.csvRows);
	CHECK(sampledCsv.sampled == 1);
	CHECK(sampledCsv.rows == forcedCsv.rows); // the same rows, one of them chosen by the period
}

// A search names its CSV after the second it started. Until 2026-12-09 a search that started
// in the same second as the one before it opened that search's file, which emptied it: the
// dr stage's first oscillation did that to its leg (ROADMAP 4.51). The second search now adds
// _2 to the name. If a new second began while the two ran, the test runs them again.
TEST_CASE("Two searches started in the same second write two CSVs, each with its own rows")
{
	auto now = [] { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); };
	for (int attempt = 1;; attempt++)
	{
		for (const fs::path& file : CsvFiles())
			fs::remove(file);

		long long started = now();
		Run first = RunSearch<CsvShot>(2, 3, true, 24, false, 0, nullptr, 0);
		Run next = RunSearch<CsvShot>(2, 4, true, 24, false, 0, nullptr, 0);
		if (now() != started)
		{
			REQUIRE(attempt < 10);
			continue;
		}

		REQUIRE(first.counts.csvRows > 0);
		REQUIRE(next.counts.csvRows > 0);
		fs::path firstCsv = ScratchDirectory() / ("csv_" + std::to_string(started) + ".csv");
		fs::path nextCsv = ScratchDirectory() / ("csv_" + std::to_string(started) + "_2.csv");
		CHECK(CsvFiles().size() == 2);
		REQUIRE(fs::exists(firstCsv));
		REQUIRE(fs::exists(nextCsv));
		CHECK(ReadCsv(firstCsv).rows == first.counts.csvRows);
		CHECK(ReadCsv(nextCsv).rows == next.counts.csvRows);
		break;
	}
	for (const fs::path& file : CsvFiles())
		fs::remove(file);
}
