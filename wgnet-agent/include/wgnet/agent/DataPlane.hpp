#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/container/flat_map.hpp>

#include "wgnet/agent/AgentConfig.hpp"
#include "wgnet/agent/NodeConfig.hpp"
#include "wgnet/agent/OutboundLink.hpp"
#include "wgnet/agent/PeerEntry.hpp"
#include "wgnet/agent/PeerLink.hpp"
#include "wgnet/agent/RelayLink.hpp"
#include "wgnet/agent/StatusReport.hpp"
#include "wgnet/core/Frame.hpp"
#include "wgnet/core/Uuid.hpp"

namespace wgnet::agent
{

/**
 * @brief Userspace data plane of the agent (former shim): direct PING/PONG probing,
 *        per-peer loopback channels, relay fallback and the outbound handler chain.
 *
 * All methods run on the single I/O thread of the agent runtime, so the class needs no
 * locks. Receive loops are Asio coroutines; one 64 KiB buffer is reused per UDP socket.
 */
class DataPlane : public std::enable_shared_from_this<DataPlane>
{
public:
    /// @brief Binds the public and relay UDP sockets and builds the outbound chain.
    /// @param executor Executor driving all coroutines.
    /// @param nodeId Local node identifier.
    /// @param config Agent transport configuration.
    /// @return The created data plane, or `nullptr` when a UDP port cannot be bound.
    static std::shared_ptr<DataPlane> create (boost::asio::any_io_executor executor, Uuid nodeId, const AgentConfig& config);

    /// @brief Launches the public and relay UDP receive coroutines.
    void start();

    /// @brief Closes UDP sockets and relay fallback streams.
    void stop();

    /// @brief Applies the peer list: updates existing peers and starts new loopback channels.
    /// @param peerConfigs Peers from the control-plane configuration.
    void setPeers (const std::vector<PeerConfig>& peerConfigs);

    /// @brief Applies the relay directory and relay JWTs.
    /// @param relayConfigs Relays from the control-plane configuration.
    /// @param primary Preferred relay identifier, when assigned.
    /// @param tokens Relay JWTs indexed by relay identifier.
    void setRelays (const std::vector<RelayConfig>& relayConfigs,
                    const std::optional<Uuid>& primary,
                    const boost::container::flat_map<Uuid, std::string>& tokens);

    /// @brief Sends one PING to every cached peer endpoint and expires stale direct paths.
    /// @return Coroutine completing after all probes were queued.
    boost::asio::awaitable<void> probePeers();

    /// @brief Sends relay HELLOs and maintains WebSocket fallback sessions.
    /// @return Coroutine completing after one maintenance round.
    boost::asio::awaitable<void> maintainRelays();

    /// @brief Sends one STUN binding request to the preferred relay's STUN port.
    /// @return Coroutine completing after the request was sent.
    boost::asio::awaitable<void> sendStun();

    /// @brief Returns the endpoints to advertise (private first, then STUN-mapped).
    /// @return Endpoint text list.
    std::vector<std::string> endpoints() const;

    /// @brief Snapshots peer path state for status reporting.
    /// @return One snapshot per configured peer.
    std::vector<PeerSnapshot> snapshots() const;

    /// @brief Returns the runtime entry of a peer.
    /// @param peerId Peer identifier.
    /// @return Entry pointer, or `nullptr` when the peer is unknown.
    const PeerEntry* peerEntry (const Uuid& peerId) const noexcept;

    /// @brief Returns the peer channels in configuration order.
    /// @return Constant reference to the peer link list.
    const std::vector<std::shared_ptr<PeerLink>>& peerLinks() const noexcept;

    /// @brief Returns the local node identifier.
    /// @return Node UUID.
    const Uuid& id() const noexcept;

    /// @brief Returns the configured relay transport preference (`auto`, `udp`, `tcp`).
    /// @return Relay mode text.
    std::string_view relayMode() const noexcept;

    /// @brief Returns the loopback port assigned to a peer.
    /// @param peerId Peer identifier.
    /// @return Loopback UDP port, or `std::nullopt` when the peer is unknown.
    std::optional<std::uint16_t> localPort (const Uuid& peerId) const;

    /// @brief Sends a raw datagram through the public shim socket (chain handler support).
    /// @param packet Datagram bytes.
    /// @param destination Destination endpoint.
    /// @return `true` when the datagram was handed to the kernel.
    bool sendPublicPacket (std::span<const std::uint8_t> packet, const boost::asio::ip::udp::endpoint& destination);

    /// @brief Sends an encoded WGNP frame through the relay UDP socket (chain handler support).
    /// @param encodedFrame Encoded frame bytes (kept alive during the asynchronous send).
    /// @param destination Relay UDP endpoint.
    /// @return Coroutine completing after the send.
    boost::asio::awaitable<void> sendRelayPacket (std::string encodedFrame, const boost::asio::ip::udp::endpoint& destination);

    /// @brief Selects the relay link for a peer (assigned relay, then primary, then first).
    /// @param peer Target peer.
    /// @return Selected relay link, or `nullptr` when no relay is configured.
    std::shared_ptr<RelayLink> relayForPeer (const PeerEntry& peer) const;

    /// @brief Encodes a WGNP data frame from the local node to @p destination.
    /// @param destination Destination node identifier.
    /// @param payload Opaque ciphertext.
    /// @return The encoded frame bytes.
    std::string encodeDataFrame (const Uuid& destination, std::span<const std::uint8_t> payload) const;

    /// @brief Forwards one encrypted packet received from a kernel WireGuard loopback socket.
    /// @param link Originating peer channel.
    /// @param packet Encrypted WireGuard packet.
    /// @return Coroutine completing when the packet was handled by the outbound chain.
    boost::asio::awaitable<void> forwardFromPeer (std::shared_ptr<PeerLink> link, std::span<const std::uint8_t> packet);

private:
    /// @brief Creates and binds both UDP sockets.
    /// @param executor Executor driving all coroutines.
    /// @param nodeId Local node identifier.
    /// @param config Agent transport configuration.
    /// @throws boost::system::system_error When a socket cannot be bound.
    DataPlane (boost::asio::any_io_executor executor, Uuid nodeId, const AgentConfig& config);

    /// @brief Receives datagrams on the public shim socket.
    /// @return Coroutine completing when the socket is closed.
    boost::asio::awaitable<void> receivePublic();

    /// @brief Receives datagrams on the relay-delivery socket.
    /// @return Coroutine completing when the socket is closed.
    boost::asio::awaitable<void> receiveRelay();

    /// @brief Dispatches a public-socket datagram (STUN, WGNP frame or direct ciphertext).
    /// @param datagram Received bytes.
    /// @param source Source endpoint.
    void handlePublicDatagram (std::span<const std::uint8_t> datagram, const boost::asio::ip::udp::endpoint& source);

    /// @brief Dispatches a relay-socket datagram (WGNP frame only).
    /// @param datagram Received bytes.
    /// @param source Source endpoint (the relay).
    void handleRelayDatagram (std::span<const std::uint8_t> datagram, const boost::asio::ip::udp::endpoint& source);

    /// @brief Processes one decoded WGNP frame.
    /// @param frame Decoded frame view.
    /// @param source Source endpoint.
    /// @param socket Socket the frame arrived on (used for replies).
    void handleFrame (const FrameView& frame,
                      const boost::asio::ip::udp::endpoint& source,
                      boost::asio::ip::udp::socket& socket);

    /// @brief Injects ciphertext into the kernel WireGuard socket of a peer.
    /// @param peerId Peer identifier.
    /// @param payload Encrypted WireGuard packet.
    void inject (const Uuid& peerId, std::span<const std::uint8_t> payload);

    /// @brief Maintains one relay's WSS fallback session until it closes.
    /// @param link Relay link whose WebSocket session is managed.
    /// @return Coroutine completing when the session ends.
    boost::asio::awaitable<void> runRelayWebSocket (std::shared_ptr<RelayLink> link);

    /// @brief Resolves the relay UDP endpoint asynchronously.
    /// @param link Relay link to update.
    /// @return Coroutine completing after resolution (errors are logged and ignored).
    boost::asio::awaitable<void> resolveRelayAddress (std::shared_ptr<RelayLink> link);

    /// @brief Resolves the STUN endpoint of the preferred relay.
    /// @return STUN endpoint, or `std::nullopt` when no relay/address is available.
    boost::asio::awaitable<std::optional<boost::asio::ip::udp::endpoint>> stunTarget();

    /// @brief Computes the flat-map key of an endpoint.
    /// @param endpoint Endpoint to encode.
    /// @return 48-bit key combining address and port.
    static std::uint64_t endpointKey (const boost::asio::ip::udp::endpoint& endpoint) noexcept;

    boost::asio::any_io_executor executor; ///< Executor for socket coroutines.
    Uuid nodeId;                           ///< Local node identifier.
    std::uint16_t publicPort = 0;          ///< Bound public shim port.
    std::uint16_t wgPort = 51821;          ///< Kernel WireGuard port.
    std::string relayModeText;             ///< Relay transport preference.
    bool insecure = false;                 ///< TLS verification bypass flag.
    boost::asio::ip::udp::socket publicSocket; ///< Public shim UDP socket.
    boost::asio::ip::udp::socket relaySocket;  ///< Relay-delivery UDP socket.
    std::vector<std::shared_ptr<PeerLink>> peers; ///< Peer channels in configuration order.
    std::vector<std::shared_ptr<RelayLink>> relays; ///< Configured relay links.
    std::optional<Uuid> primaryRelay;      ///< Preferred relay identifier.
    std::optional<boost::asio::ip::udp::endpoint> mappedAddress; ///< STUN-discovered public endpoint.
    boost::container::flat_map<std::uint64_t, Uuid> addressIndex; ///< Direct-probe endpoint index.
    std::shared_ptr<OutboundLink> outboundChain; ///< Head of the forwarding chain.
    std::array<std::uint8_t, 65536> receiveBuffer { }; ///< Reused UDP receive buffer.
    std::array<std::uint8_t, 1024> controlBuffer { };  ///< Buffer for control frames.
    bool started = false;                  ///< Whether receive loops were launched.
};

} // namespace wgnet::agent
