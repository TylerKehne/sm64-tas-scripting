# bitfs-turn: the BitFS squish-cancel pipeline as config-selected stages (ROADMAP 1.4).
#
# The DLL-free part (config schema, solution files, argument helpers, the run manifest's
# SHA-256) is a library so that tasfw-tests can cover it without libsm64; the stages and
# the executable need the game.

add_library(tasfw-bitfs-pipeline STATIC
	"src/PipelineConfig.cpp"
	"src/PipelineConfig.hpp"
	"src/Sha256.cpp"
	"src/Sha256.hpp"
	"src/SolutionSet.cpp"
	"src/SolutionSet.hpp"
	"src/StageArgs.cpp"
	"src/StageArgs.hpp"
	"src/Sweep.cpp"
	"src/Sweep.hpp"
)
target_include_directories(tasfw-bitfs-pipeline PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tasfw-bitfs-pipeline PUBLIC tasfw::core tasfw::resources tasfw::scattershot nlohmann_json::nlohmann_json)
# The sweep's lava check takes its heights from the oscillation stage's own geometry
# (BitfsDrMetrics::EquilibriumClearance) and the pyramid's position from BitFsObjects.hpp.
target_link_libraries(tasfw-bitfs-pipeline PRIVATE tasfw::scripts_scattershot_bitfs_dr)
target_compile_features(tasfw-bitfs-pipeline PUBLIC cxx_std_23)
add_library(tasfw::bitfs_pipeline ALIAS tasfw-bitfs-pipeline)
add_optimization_flags(tasfw-bitfs-pipeline)

add_executable(tasfw-bitfs-turnaround
	"src/main.cpp"
	"src/Stages.cpp"
	"src/Stages.hpp"
	"src/ExportSolutions.hpp"
	"src/ProcessCycles.cpp"
	"src/ProcessCycles.hpp"
	"src/SelfPath.cpp"
	"src/SelfPath.hpp"
	"src/TiltTargetShot.hpp"
	"src/Tests.cpp"
	"src/Tests.hpp"
)
target_compile_features(tasfw-bitfs-turnaround PRIVATE cxx_std_23)
target_link_libraries(tasfw-bitfs-turnaround PRIVATE
	doctest::doctest
	tasfw::bitfs_pipeline
	tasfw::core
	tasfw::resources
	tasfw::scripts_general
	tasfw::scripts_bitfs_pyramid_osc
	tasfw::scripts_bitfs_sc_setup
	tasfw-scripts-scattershot-bitfs-dr
	tasfw-scripts-scattershot-bitfs-ending
)
set_target_properties(tasfw-bitfs-turnaround PROPERTIES
	OUTPUT_NAME "bitfs-turn"
	RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/out"
)
add_optimization_flags(tasfw-bitfs-turnaround)

# The compiler and the platform that the run manifest names (main.cpp). The build knows
# both, so the source needs no fork on the compilers' macros (AGENTS.md, "Cross-platform
# compatibility is a requirement"): msvc, clang-cl, clang or gcc with its version, and
# windows or linux with x64 or arm64.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
	set(_compiler "clang-cl")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	set(_compiler "gcc")
else()
	string(TOLOWER "${CMAKE_CXX_COMPILER_ID}" _compiler)
endif()
string(TOLOWER "${CMAKE_SYSTEM_NAME}" _system)
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _processor)
if(_processor MATCHES "^(amd64|x86_64)$")
	set(_processor "x64")
elseif(_processor MATCHES "^(arm64|aarch64)$")
	set(_processor "arm64")
endif()
# The commit and branch the official build is made from, which CI passes
# (.github/workflows/official-build.yml) and the run manifest records. A build without them
# is a local build, and says so when it runs (main.cpp): scripts/sc_db.py publish refuses its
# runs (docs/solutions-database.md, "Which builds may publish"). Pass them only to a build
# folder of their own, as CI's preset has (msvc-official): CMake keeps them in the folder's
# cache, and every later build there would name that commit.
set(TASFW_COMMIT "" CACHE STRING "The commit the official build of bitfs-turn is made from (CI's alone)")
set(TASFW_BRANCH "" CACHE STRING "The branch of that commit (CI's alone)")
string(LENGTH "${TASFW_COMMIT}" _commit_length) # CMake's regular expressions have no {40}
if(NOT TASFW_COMMIT MATCHES "^[0-9a-f]*$" OR NOT (_commit_length EQUAL 0 OR _commit_length EQUAL 40))
	message(FATAL_ERROR "TASFW_COMMIT must be a commit's full 40-digit hash, not \"${TASFW_COMMIT}\"")
endif()
if(NOT TASFW_BRANCH MATCHES "^[A-Za-z0-9._/-]*$")
	message(FATAL_ERROR "TASFW_BRANCH must be a branch name of letters, digits and . _ / - only, not \"${TASFW_BRANCH}\"")
endif()
if((TASFW_COMMIT STREQUAL "") AND NOT (TASFW_BRANCH STREQUAL "") OR (TASFW_BRANCH STREQUAL "") AND NOT (TASFW_COMMIT STREQUAL ""))
	message(FATAL_ERROR "TASFW_COMMIT and TASFW_BRANCH are given together or not at all")
endif()
target_compile_definitions(tasfw-bitfs-turnaround PRIVATE
	"TASFW_COMPILER=\"${_compiler} ${CMAKE_CXX_COMPILER_VERSION}\""
	"TASFW_PLATFORM=\"${_system}-${_processor}\""
	"TASFW_COMMIT=\"${TASFW_COMMIT}\""
	"TASFW_BRANCH=\"${TASFW_BRANCH}\""
)

# Tests.cpp includes doctest: the same Clang 21 / libstdc++ 15 `<ciso646>` #warning as
# tasfw-tests (tasfw-tests/CMakeLists.txt, docs/compilers.md).
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
	target_compile_options(tasfw-bitfs-turnaround PRIVATE "-Wno-#warnings")
endif()

# config.json next to the executable, with "baseDirectory" set to this directory so that
# the committed file's relative paths keep working from the build tree.
set(_config_out "${PROJECT_BINARY_DIR}/out/config.json")
add_custom_command(
	OUTPUT "${_config_out}"
	COMMAND ${CMAKE_COMMAND}
		-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/config.json
		-DOUTPUT=${_config_out}
		-DBASE=${CMAKE_CURRENT_SOURCE_DIR}
		-P ${PROJECT_SOURCE_DIR}/cmake/StampConfig.cmake
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/config.json" "${PROJECT_SOURCE_DIR}/cmake/StampConfig.cmake"
	COMMENT "Writing config.json for bitfs-turn"
	VERBATIM
)
add_custom_target(tasfw-bitfs-turnaround-config ALL DEPENDS "${_config_out}")
# Building the executable alone (Visual Studio's play button builds only the startup target)
# must stamp the config too, or the copy beside the executable goes stale.
add_dependencies(tasfw-bitfs-turnaround tasfw-bitfs-turnaround-config)
