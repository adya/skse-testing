execute_process(
	COMMAND "${TESTING_EXE}" --list
	OUTPUT_VARIABLE output
	ERROR_VARIABLE error
	RESULT_VARIABLE code
)
if (NOT code EQUAL 0)
	message(FATAL_ERROR "Listing the tests of ${TESTING_EXE} failed (${code}): ${error}")
endif ()

string(REPLACE "\r" "" output "${output}")
string(REPLACE "\n" ";" lines "${output}")

set(script "")
foreach (line IN LISTS lines)
	if (line STREQUAL "")
		continue()
	endif ()
	string(REPLACE "\t" ";" parts "${line}")
	list(GET parts 0 name)
	list(GET parts 1 kind)
	list(GET parts 2 location)
	string(APPEND script "add_test([==[${name}]==] \"${TESTING_EXE}\" [==[${name}]==])\n")
	string(APPEND script "set_tests_properties([==[${name}]==] PROPERTIES DEF_SOURCE_LINE [==[${location}]==])\n")
	if (kind STREQUAL "hidden")
		string(APPEND script "set_tests_properties([==[${name}]==] PROPERTIES LABELS hidden)\n")
	endif ()
endforeach ()

file(WRITE "${TESTING_OUT}" "${script}")
