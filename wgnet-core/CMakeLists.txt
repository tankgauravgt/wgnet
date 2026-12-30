file(GLOB CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/net/*.cpp")

add_library(wgnet-core STATIC ${CORE_SOURCES})
target_include_directories(wgnet-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(wgnet-core PUBLIC Boost::json Boost::url Boost::system OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
target_compile_options(wgnet-core PRIVATE -Wall -Wextra -Wpedantic)
