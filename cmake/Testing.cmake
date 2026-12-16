set(TESTING_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "")

function(_testing_glob out dir)
	cmake_path(ABSOLUTE_PATH dir BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE OUTPUT_VARIABLE root)
	file(GLOB_RECURSE found CONFIGURE_DEPENDS "${root}/*.cpp")
	set(${out} ${found} PARENT_SCOPE)
endfunction()

# Builds <target> from every .cpp under DIR (plus SOURCES) and registers one CTest test per TEST.
# Hidden tests get the label "hidden".
function(testing_add_headless target)
	cmake_parse_arguments(ARG "" "DIR" "SOURCES" ${ARGN})
	_testing_glob(test_sources "${ARG_DIR}")

	add_executable(${target} ${test_sources} ${ARG_SOURCES})
	target_link_libraries(${target} PRIVATE testing::core testing::main)

	set(include_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_include.cmake")
	file(CONFIGURE OUTPUT "${include_file}" @ONLY CONTENT [[
if (CTEST_CONFIGURATION_TYPE)
	set(config "${CTEST_CONFIGURATION_TYPE}")
else ()
	set(config "@CMAKE_BUILD_TYPE@")
endif ()
set(tests_file "@CMAKE_CURRENT_BINARY_DIR@/@target@_tests-${config}.cmake")
if (EXISTS "${tests_file}")
	include("${tests_file}")
else ()
	add_test(@target@_NOT_BUILT @target@_NOT_BUILT)
endif ()
]])
	set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${include_file}")

	add_custom_command(
		TARGET ${target}
		POST_BUILD
		COMMAND "${CMAKE_COMMAND}"
			-D "TESTING_EXE=$<TARGET_FILE:${target}>"
			-D "TESTING_OUT=${CMAKE_CURRENT_BINARY_DIR}/${target}_tests-$<CONFIG>.cmake"
			-P "${TESTING_CMAKE_DIR}/DiscoverTests.cmake"
		VERBATIM
	)
endfunction()

# Adds every .cpp under DIR to <target> in Debug configurations only. Call testing::skyrim::run() from the plugin.
function(testing_add_to_plugin target)
	cmake_parse_arguments(ARG "" "DIR" "" ${ARGN})
	_testing_glob(test_sources "${ARG_DIR}")

	foreach (source IN LISTS test_sources)
		target_sources(${target} PRIVATE "$<$<CONFIG:Debug>:${source}>")
	endforeach ()
	target_link_libraries(${target} PRIVATE "$<$<CONFIG:Debug>:testing::skyrim>")
endfunction()
