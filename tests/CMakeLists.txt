add_executable(vecgui-tests
        test_ownership_and_signal.cpp
)

target_link_libraries(vecgui-tests PRIVATE vecgui)
add_test(NAME vecgui-tests COMMAND vecgui-tests)
