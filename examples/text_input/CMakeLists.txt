add_executable(vecgui-text-input ${SOURCE_FILES} main.cpp)

target_include_directories(vecgui-text-input PUBLIC "../../")

target_link_libraries(vecgui-text-input vecgui)
