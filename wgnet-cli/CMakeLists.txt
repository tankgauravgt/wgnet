file(GLOB CLI_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(wgnet-cli ${CLI_SOURCES})
target_include_directories(wgnet-cli PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
set_target_properties(wgnet-cli PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
target_link_libraries(wgnet-cli PRIVATE wgnet-core Boost::program_options)
target_compile_options(wgnet-cli PRIVATE -Wall -Wextra -Wpedantic)
