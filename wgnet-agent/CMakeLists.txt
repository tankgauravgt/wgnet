file(GLOB AGENT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(wgnetd ${AGENT_SOURCES})
target_include_directories(wgnetd PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
set_target_properties(wgnetd PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
target_link_libraries(wgnetd PRIVATE wgnet-core)
target_compile_options(wgnetd PRIVATE -Wall -Wextra -Wpedantic)
