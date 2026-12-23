# Regenerate mbus topic + QoS-profile constants from idl/topics.json.
#
# Single source of truth (idl/topics.json) -> c/mbus_topics.h,
# cpp/mbus_topics.hpp, python/mbus/topics.py. Runs at configure time and FAILS
# the build if a QoS name in the registry is not defined in config/mbus_qos.xml.
# Idempotent (the generator only rewrites a file when its content changes), so it
# is safe to include from both c/ and cpp/ for full and standalone builds.

# gen_topics.py is a HOST build tool: it must run on the build machine (x86),
# not on the target (arm64). In a cross build CMAKE_PREFIX_PATH points into the
# target sysroot (staging_dir/usr), and find_program() searches each prefix's
# bin/ before the host PATH — so a plain lookup picks up the arm64 python3 from
# the sysroot, which cannot exec on the x86 host. Ignore the CMake-provided
# (sysroot) search paths and the find-root so we resolve python from the host
# environment PATH only.
find_program(MBUS_PYTHON3 NAMES python3 python
  NO_CMAKE_PATH
  NO_CMAKE_SYSTEM_PATH
  NO_CMAKE_FIND_ROOT_PATH)
if(NOT MBUS_PYTHON3)
  message(FATAL_ERROR "host python3 not found on PATH; required to generate the mbus topic registry")
endif()

# CMAKE_CURRENT_LIST_DIR is this file's directory (<repo>/cmake), so the script
# path is correct no matter which CMakeLists includes us.
execute_process(
  COMMAND "${MBUS_PYTHON3}" "${CMAKE_CURRENT_LIST_DIR}/../idl/gen_topics.py"
  RESULT_VARIABLE _mbus_gen_rc
  OUTPUT_VARIABLE _mbus_gen_out
  ERROR_VARIABLE _mbus_gen_err
)
if(NOT _mbus_gen_rc EQUAL 0)
  message(FATAL_ERROR "gen_topics.py failed:\n${_mbus_gen_out}${_mbus_gen_err}")
endif()
message(STATUS "mbus topics: ${_mbus_gen_out}")
