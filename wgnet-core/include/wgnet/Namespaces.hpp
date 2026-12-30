/// @file Namespaces.hpp
/// @brief Doxygen documentation of the project namespaces.

/// @namespace wgnet
/// @brief Core WGNet types shared by the relay and the agent: UUIDv7 identifiers, WGNP frame
///        codec, STUN codec, base64/crypto helpers, JSON logger, endpoint helpers and the
///        process runner.

/// @namespace wgnet::net
/// @brief Boost.Beast based network layer: abstract message stream, plain/TLS WebSocket
///        client streams, the WebSocket factory and the asynchronous HTTP client.

/// @namespace wgnet::relay
/// @brief Relay process: configuration builder, relay JWT verification (Adapter), session
///        registry, TLS WebSocket sessions, STUN/health services and the RelayServer facade.

/// @namespace wgnet::agent
/// @brief Node agent: configuration models, driver adapters for kernel WireGuard and nftables,
///        peer path state machine, outbound handler chain, data plane, status observers and
///        the AgentRuntime mediator/facade.

/// @namespace wgnet::cli
/// @brief Command-line front end: Command objects, command registry, CLI session store and the
///        CliApplication facade.

namespace wgnet
{
} // namespace wgnet
