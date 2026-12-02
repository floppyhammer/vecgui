add_executable(vecgui-text-editor ${SOURCE_FILES} main.cpp)

target_include_directories(vecgui-text-editor PUBLIC "../../")

target_link_libraries(vecgui-text-editor vecgui)
