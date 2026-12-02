add_executable(vecgui-tests
        tests.cpp
)

target_link_libraries(vecgui-tests PRIVATE vecgui)
add_test(NAME vecgui-tests COMMAND vecgui-tests)
