file(GLOB AGENT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(wgnet-agent ${AGENT_SOURCES})
target_include_directories(wgnet-agent PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
set_target_properties(wgnet-agent PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
target_link_libraries(wgnet-agent PRIVATE wgnet-core)
target_compile_options(wgnet-agent PRIVATE -Wall -Wextra -Wpedantic)
