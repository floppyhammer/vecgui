add_executable(vecgui-texture-rect ${SOURCE_FILES} main.cpp)

target_include_directories(vecgui-texture-rect PUBLIC "../../")

target_link_libraries(vecgui-texture-rect vecgui)

add_custom_command(TARGET vecgui-texture-rect POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/duck.png"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets/duck.png"
)
