cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED backport_BINARY_DIR)
  message(FATAL_ERROR "backport_BINARY_DIR not set")
endif()
if(NOT DEFINED backport_SOURCE_DIR)
  message(FATAL_ERROR "backport_SOURCE_DIR not set")
endif()

set(install_prefix "${backport_BINARY_DIR}/consumer_pkg")
set(consumer_build "${backport_BINARY_DIR}/consumer_build")

file(REMOVE_RECURSE "${consumer_build}")

execute_process(
  COMMAND "${CMAKE_COMMAND}" --install "${backport_BINARY_DIR}" --prefix "${install_prefix}"
  RESULT_VARIABLE install_rv
)
if(NOT install_rv EQUAL 0)
  message(FATAL_ERROR "Install step failed with ${install_rv}")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}"
          -S "${backport_SOURCE_DIR}/tests/consumer"
          -B "${consumer_build}"
          -Dbackport_DIR:PATH=${install_prefix}/share/backport/cmake
          -DCMAKE_PREFIX_PATH:PATH=${install_prefix}
          -DCMAKE_BUILD_TYPE=Release
  COMMAND_ECHO STDOUT
  RESULT_VARIABLE cfg_rv
)
if(NOT cfg_rv EQUAL 0)
  message(FATAL_ERROR "Configure consumer failed with ${cfg_rv}")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}" --build "${consumer_build}" --config Release
  RESULT_VARIABLE build_rv
)
if(NOT build_rv EQUAL 0)
  message(FATAL_ERROR "Build consumer failed with ${build_rv}")
endif()

execute_process(
  COMMAND "${consumer_build}/consumer_app"
  RESULT_VARIABLE run_rv
)
if(NOT run_rv EQUAL 0)
  message(FATAL_ERROR "Consumer app failed with ${run_rv}")
endif()
