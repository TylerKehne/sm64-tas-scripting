# Check for -march=native, with MSVC emulation
include(CheckCXXCompilerFlag)

function(msvc_arch_check)
	message(STATUS "Detecting MSVC /arch flag")
	# The probe source lives next to this module; try_run needs an absolute path here.
	try_run(run_result compile_result "${PROJECT_BINARY_DIR}/CMakeFiles/_arch_detect"
		"${CMAKE_CURRENT_LIST_DIR}/arch_detect/arch_detect.cpp" RUN_OUTPUT_VARIABLE msvc_flag)
	string(STRIP "${msvc_flag}" msvc_flag)
	message(STATUS "Detecting MSVC /arch flag - done (${msvc_flag})")

	if(compile_result AND run_result EQUAL 0)
		set(_arch_flags "${msvc_flag}" CACHE INTERNAL "Architecture optimization flag.")
	else()
		message(WARNING "MSVC /arch probe failed to compile or run; building without an /arch flag.")
		set(_arch_flags "" CACHE INTERNAL "Architecture optimization flag.")
	endif()
endfunction()

function(generic_arch_check)
	check_cxx_compiler_flag("-march=native" has_march_native)

	if(${has_march_native})
		set(_flags "-march=native")
		# Clang 18 on a CPU that reports AVX10.1 (some CI runners since 2026-09) turns
		# -march=native into "+avx10.1-256" and then warns that it will promote the combination
		# to avx10.1-512 (-Winvalid-feature-combination), which -Werror makes fatal. The
		# promotion is harmless; the warning is not ours to fix (docs/compilers.md).
		if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
			list(APPEND _flags "-Wno-invalid-feature-combination")
		endif()
		set(_arch_flags "${_flags}" CACHE INTERNAL "Architecture optimization flag.")
	else()
		set(_arch_flags "" CACHE INTERNAL "Architecture optimization flag.")
	endif()
endfunction()

# The instruction set is the machine's unless TASFW_ARCH_FLAGS names one. A binary built for
# the machine's own may not run on another, so the official build of bitfs-turn, which
# anyone may run, fixes it: its preset, msvc-official, sets /arch:AVX2 (docs/solutions-
# database.md, "Which builds may publish").
set(TASFW_ARCH_FLAGS "" CACHE STRING "The instruction-set flags every first-party target is built with, in the compiler's own form (/arch:AVX2, -march=x86-64-v3), in place of the ones detected for this machine")
if(TASFW_ARCH_FLAGS)
	set(_arch_flags "${TASFW_ARCH_FLAGS}") # this directory's variable, over the detected value in the cache
	message(STATUS "Architecture flags: ${_arch_flags} (TASFW_ARCH_FLAGS)")
elseif(NOT _arch_flags)
	# Note the quoting: an unquoted ${CMAKE_CXX_COMPILER_ID} expands to the token MSVC, which
	# if() then dereferences as the variable MSVC (= 1), so the comparison was always false and
	# MSVC builds silently got no /arch flag at all. Compare the variable by name instead.
	# clang-cl reports "Clang" with an MSVC front end; it understands -march=native.
	if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
		msvc_arch_check()
	else()
		generic_arch_check()
	endif()
endif()

# Floating-point determinism. The framework re-implements pieces of game physics in C++
# (PyramidUpdate) and must produce bit-identical floats to the game DLL and to itself across
# compilers. With an AVX2+ target, GCC (-ffp-contract=fast) and Clang (-ffp-contract=on)
# fuse a*b+c into FMA by default, which changes rounding. MSVC does not contract under its
# default /fp:precise. Force the same behavior everywhere.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
	set(_fp_flags "/fp:precise")
elseif(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
	# clang-cl: GNU-style flags must go through /clang:, otherwise clang-cl *ignores* them with
	# only a -Wunknown-argument warning and contraction stays on (its /fp:precise means
	# -ffp-contract=on). Found 2026-09-07; see docs/compilers.md.
	set(_fp_flags "/clang:-ffp-contract=off")
else()
	set(_fp_flags "-ffp-contract=off")
endif()

# Check for IPO/LTO. TASFW_LTO=OFF builds without it where a toolchain's LTO is broken:
# GCC 14.2's LTO link of bitfs-turn fails (docs/compilers.md), so CI's ubuntu-24.04-gcc job
# passes it; every other build keeps LTO.
option(TASFW_LTO "Link-time optimization on every first-party target where the toolchain supports it" ON)
include(CheckIPOSupported)
check_ipo_supported(RESULT _ipo_supported LANGUAGES CXX)
if(_ipo_supported AND NOT TASFW_LTO)
	message(STATUS "LTO off (TASFW_LTO=OFF)")
	set(_ipo_supported FALSE)
endif()

# Check for OpenMP
find_package(OpenMP REQUIRED)

function(add_optimization_flags target)
	get_target_property(target_type ${target} TYPE)
	if (target_type STREQUAL "INTERFACE_LIBRARY")
		# for header-only libraries
		if(_arch_flags)
			target_compile_options(${target} INTERFACE ${_arch_flags})
		endif()
		target_compile_options(${target} INTERFACE ${_fp_flags})

		# add OpenMP
		target_link_libraries(${target} INTERFACE OpenMP::OpenMP_CXX)
	else()
		# for libraries with compiled sources
		if(_arch_flags)
			target_compile_options(${target} PUBLIC ${_arch_flags})
		endif()
		target_compile_options(${target} PUBLIC ${_fp_flags})

		# add LTO
		if(_ipo_supported)
			set_target_properties(${target} PROPERTIES
				INTERPROCEDURAL_OPTIMIZATION yes
				)
		endif()

		# add OpenMP
		target_link_libraries(${target} PUBLIC OpenMP::OpenMP_CXX)
	endif()

	# add -march=native type flag

endfunction()
