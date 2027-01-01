### tests
project(TestREAD_ECL CXX C)

# The tests find the example files in ../Examples, relative to the build directory

# example files against reference values
add_executable(TestREAD_ECL main.cpp)
target_link_libraries(TestREAD_ECL READ_ECL)
add_test(NAME TestCompileAndRun COMMAND TestREAD_ECL)

# parser on small generated files, including damaged ones
add_executable(TestParser test_parser.cpp)
target_link_libraries(TestParser READ_ECL)
add_test(NAME TestParser COMMAND TestParser)

# C interface, compiled as C
add_executable(TestCApi test_c_api.c)
target_link_libraries(TestCApi READ_ECL)
if (UNIX)
    target_link_libraries(TestCApi m)
endif()
add_test(NAME TestCApi COMMAND TestCApi)

if (BUILD_PY_LIBS)
    # Use the interpreter that pybind11 built for
    if (Python_EXECUTABLE)
        set(TEST_PYTHON "${Python_EXECUTABLE}")
    else()
        set(TEST_PYTHON "${PYTHON_EXECUTABLE}")
    endif()
    get_filename_component(PARENT_DIR ${CMAKE_CURRENT_BINARY_DIR} DIRECTORY)
    add_test(NAME TestPython
        COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=$<TARGET_FILE_DIR:read_ecl4py>"
            "${TEST_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/main.py"
        WORKING_DIRECTORY ${PARENT_DIR}
    )
endif()
