add_executable(vecgui-tooltip ${SOURCE_FILES} main.cpp)

target_include_directories(vecgui-tooltip PUBLIC "../../")

target_link_libraries(vecgui-tooltip vecgui)
