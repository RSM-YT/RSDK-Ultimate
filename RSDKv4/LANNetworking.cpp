#if defined(_WIN32) && !defined(_WIN32_WINNT)
#define _WIN32_WINNT 0x0601
#endif

#include "RetroEngine.hpp"
#include "LANNetworking.hpp"

#if RETRO_USE_NETWORKING

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <deque>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include <asio.hpp>

namespace {

using asio::ip::udp;
using Clock = std::chrono::steady_clock;

constexpr uint32_t LAN_MAGIC = 0x52344C4E;
constexpr uint8_t LAN_VERSION = 1;
constexpr size_t LAN_HEADER_SIZE = 30;
constexpr size_t LAN_MAX_DATAGRAM = 1200;
constexpr size_t LAN_MAX_MESSAGES = 1024;
constexpr auto LAN_SEARCH_DURATION = std::chrono::seconds(5);
constexpr auto LAN_SEARCH_INTERVAL = std::chrono::milliseconds(400);
constexpr auto LAN_JOIN_INTERVAL = std::chrono::milliseconds(500);
constexpr auto LAN_JOIN_TIMEOUT = std::chrono::seconds(8);
constexpr auto LAN_HEARTBEAT_INTERVAL = std::chrono::seconds(2);
constexpr auto LAN_PEER_TIMEOUT = std::chrono::seconds(12);
constexpr auto LAN_SERVER_TIMEOUT = std::chrono::seconds(6);

enum LANPacketType : uint8_t {
    LAN_PACKET_SEARCH = 1,
    LAN_PACKET_ANNOUNCE,
    LAN_PACKET_JOIN,
    LAN_PACKET_JOINED,
    LAN_PACKET_REJECTED,
    LAN_PACKET_PLAYER_JOINED,
    LAN_PACKET_PLAYER_LEFT,
    LAN_PACKET_DATA,
    LAN_PACKET_LEAVE,
    LAN_PACKET_SHUTDOWN,
    LAN_PACKET_HEARTBEAT,
    LAN_PACKET_SERVER_UPDATE,
};

struct LANPacket {
    uint8_t type = 0;
    uint32_t sender = 0;
    uint32_t target = 0;
    uint32_t channel = 0;
    uint32_t playerCount = 0;
    uint32_t maxPlayers = 0;
    std::string payload;
};

struct LANPeer {
    LANPlayerInfo info;
    udp::endpoint endpoint;
    Clock::time_point lastSeen;
};

struct LANDiscoveredServer {
    LANServerInfo info;
    Clock::time_point lastSeen;
};

void AppendU16(std::vector<uint8_t> &packet, uint16_t value)
{
    packet.push_back(static_cast<uint8_t>(value >> 8));
    packet.push_back(static_cast<uint8_t>(value));
}

void AppendU32(std::vector<uint8_t> &packet, uint32_t value)
{
    packet.push_back(static_cast<uint8_t>(value >> 24));
    packet.push_back(static_cast<uint8_t>(value >> 16));
    packet.push_back(static_cast<uint8_t>(value >> 8));
    packet.push_back(static_cast<uint8_t>(value));
}

uint16_t ReadU16(const uint8_t *data)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
}

uint32_t ReadU32(const uint8_t *data)
{
    return (static_cast<uint32_t>(data[0]) << 24) | (static_cast<uint32_t>(data[1]) << 16) | (static_cast<uint32_t>(data[2]) << 8)
           | static_cast<uint32_t>(data[3]);
}

std::vector<uint8_t> EncodePacket(const LANPacket &packet)
{
    std::vector<uint8_t> encoded;
    encoded.reserve(LAN_HEADER_SIZE + packet.payload.size());
    AppendU32(encoded, LAN_MAGIC);
    encoded.push_back(LAN_VERSION);
    encoded.push_back(packet.type);
    AppendU16(encoded, 0);
    AppendU32(encoded, packet.sender);
    AppendU32(encoded, packet.target);
    AppendU32(encoded, packet.channel);
    AppendU32(encoded, packet.playerCount);
    AppendU32(encoded, packet.maxPlayers);
    AppendU16(encoded, static_cast<uint16_t>(packet.payload.size()));
    encoded.insert(encoded.end(), packet.payload.begin(), packet.payload.end());
    return encoded;
}

bool DecodePacket(const uint8_t *data, size_t size, LANPacket &packet)
{
    if (size < LAN_HEADER_SIZE || ReadU32(data) != LAN_MAGIC || data[4] != LAN_VERSION)
        return false;

    const uint16_t payloadSize = ReadU16(data + 28);
    if (payloadSize != size - LAN_HEADER_SIZE)
        return false;

    packet.type        = data[5];
    packet.sender      = ReadU32(data + 8);
    packet.target      = ReadU32(data + 12);
    packet.channel     = ReadU32(data + 16);
    packet.playerCount = ReadU32(data + 20);
    packet.maxPlayers  = ReadU32(data + 24);
    packet.payload.assign(reinterpret_cast<const char *>(data + LAN_HEADER_SIZE), payloadSize);
    return true;
}

class LANService
{
public:
    LANService() : discoverySocket(io), sessionSocket(io) {}

    void Pump()
    {
        if (io.stopped())
            io.restart();
        io.poll();

        const auto now = Clock::now();
        if (searching) {
            if (now >= searchUntil) {
                searching = false;
                ++discoveryGeneration;
                discoveryReceivePending = false;
                asio::error_code ec;
                discoverySocket.cancel(ec);
                discoverySocket.close(ec);
                if (state == LAN_STATE_SEARCHING)
                    state = LAN_STATE_IDLE;
            }
            else if (now >= nextSearch) {
                SendSearch();
                nextSearch = now + LAN_SEARCH_INTERVAL;
            }
        }

        if (state == LAN_STATE_CONNECTING) {
            if (now >= joinTimeout) {
                PrintLog("LAN connection timed out.");
                CloseSession();
                state = LAN_STATE_ERROR;
            }
            else if (now >= nextJoinAttempt) {
                SendJoin();
                nextJoinAttempt = now + LAN_JOIN_INTERVAL;
            }
        }
        else if (state == LAN_STATE_CONNECTED) {
            if (now >= nextHeartbeat) {
                SendHeartbeat();
                nextHeartbeat = now + LAN_HEARTBEAT_INTERVAL;
            }
            if (now - lastServerSeen > LAN_PEER_TIMEOUT) {
                PrintLog("LAN host timed out.");
                CloseSession();
                peers.clear();
                state = LAN_STATE_ERROR;
            }
        }
        else if (state == LAN_STATE_HOSTING) {
            if (now >= nextHeartbeat) {
                for (const auto &entry : peers) {
                    if (entry.first != 1)
                        SendToSession(MakePacket(LAN_PACKET_HEARTBEAT, 1, entry.first, 0, 0, 0, ""), entry.second.endpoint);
                }
                nextHeartbeat = now + LAN_HEARTBEAT_INTERVAL;
            }

            std::vector<uint32_t> expired;
            for (const auto &entry : peers) {
                if (entry.first != 1 && now - entry.second.lastSeen > LAN_PEER_TIMEOUT)
                    expired.push_back(entry.first);
            }
            for (uint32_t id : expired)
                RemovePeer(id);
        }

        for (auto iter = servers.begin(); iter != servers.end();) {
            if (now - iter->second.lastSeen > LAN_SERVER_TIMEOUT)
                iter = servers.erase(iter);
            else
                ++iter;
        }
    }

    bool Host(int port, int playerLimit, const char *serverName)
    {
        if (port <= 0 || port > 65535 || playerLimit <= 0 || !serverName || !*serverName || strlen(serverName) > 512) {
            PrintLog("Invalid LAN host settings.");
            return false;
        }

        Disconnect();
        asio::error_code ec;
        sessionSocket.open(udp::v4(), ec);
        if (!ec)
            sessionSocket.set_option(asio::socket_base::reuse_address(true), ec);
        if (!ec)
            sessionSocket.bind(udp::endpoint(udp::v4(), static_cast<unsigned short>(port)), ec);
        if (ec) {
            PrintLog("Failed to host LAN session: %s", ec.message().c_str());
            CloseSession();
            state = LAN_STATE_ERROR;
            return false;
        }

        sessionRole = LAN_ROLE_HOST;
        sessionPort = port;
        maxPlayers  = static_cast<uint32_t>(playerLimit);
        localName   = serverName;
        nextPlayerId = 2;
        peers.clear();
        peers.emplace(1, LANPeer{ { 1, localName }, udp::endpoint(), Clock::now() });
        state = LAN_STATE_HOSTING;
        nextHeartbeat = Clock::now() + LAN_HEARTBEAT_INTERVAL;
        StartSessionReceive();
        return true;
    }

    bool FindServers(int port)
    {
        if (port <= 0 || port > 65535) {
            PrintLog("Invalid LAN discovery port.");
            return false;
        }

        asio::error_code ec;
        ++discoveryGeneration;
        discoverySocket.cancel(ec);
        discoverySocket.close(ec);
        discoveryReceivePending = false;
        servers.clear();
        discoveryPort = port;
        searching     = true;
        searchUntil   = Clock::now() + LAN_SEARCH_DURATION;
        nextSearch    = Clock::now();

        discoverySocket.open(udp::v4(), ec);
        if (!ec)
            discoverySocket.set_option(asio::socket_base::reuse_address(true), ec);
        if (!ec)
            discoverySocket.set_option(asio::socket_base::broadcast(true), ec);
        if (!ec)
            discoverySocket.bind(udp::endpoint(udp::v4(), 0), ec);
        if (ec) {
            searching = false;
            PrintLog("Failed to start LAN discovery: %s", ec.message().c_str());
            return false;
        }
        StartDiscoveryReceive();
        if (state == LAN_STATE_IDLE)
            state = LAN_STATE_SEARCHING;
        SendSearch();
        return true;
    }

    bool Join(const char *address, int port, const char *playerName)
    {
        if (!address || !*address || !playerName || !*playerName || strlen(playerName) > 128 || port <= 0 || port > 65535) {
            PrintLog("Invalid LAN join settings.");
            return false;
        }

        Disconnect();
        asio::error_code ec;
        const asio::ip::address serverAddress = asio::ip::make_address(address, ec);
        if (ec || !serverAddress.is_v4()) {
            PrintLog("Invalid LAN server address '%s'.", address);
            state = LAN_STATE_ERROR;
            return false;
        }

        sessionSocket.open(udp::v4(), ec);
        if (!ec)
            sessionSocket.bind(udp::endpoint(udp::v4(), 0), ec);
        if (ec) {
            PrintLog("Failed to join LAN session: %s", ec.message().c_str());
            CloseSession();
            state = LAN_STATE_ERROR;
            return false;
        }

        sessionRole = LAN_ROLE_CLIENT;
        serverEndpoint = udp::endpoint(serverAddress, static_cast<unsigned short>(port));
        localName = playerName;
        localPlayerId = 0;
        state = LAN_STATE_CONNECTING;
        joinStarted = Clock::now();
        joinTimeout = joinStarted + LAN_JOIN_TIMEOUT;
        nextJoinAttempt = joinStarted;
        StartSessionReceive();
        SendJoin();
        nextJoinAttempt = Clock::now() + LAN_JOIN_INTERVAL;
        return true;
    }

    void Disconnect()
    {
        if (sessionSocket.is_open()) {
            if (state == LAN_STATE_HOSTING) {
                const std::vector<uint8_t> packet = EncodePacket(MakePacket(LAN_PACKET_SHUTDOWN, 1, 0, 0, 0, 0, ""));
                for (const auto &entry : peers) {
                    if (entry.first != 1)
                        SendToSession(packet, entry.second.endpoint);
                }
            }
            else if (state == LAN_STATE_CONNECTED || state == LAN_STATE_CONNECTING) {
                SendToSession(MakePacket(LAN_PACKET_LEAVE, localPlayerId, 0, 0, 0, 0, ""), serverEndpoint);
            }
        }

        CloseSession();
        peers.clear();
        messages.clear();
        localPlayerId = 0;
        sessionRole = LAN_ROLE_NONE;
        if (!searching)
            state = LAN_STATE_IDLE;
    }

    bool SetMaxPlayers(int playerLimit)
    {
        if (state != LAN_STATE_HOSTING || playerLimit <= 0 || static_cast<size_t>(playerLimit) < peers.size()) {
            PrintLog("Cannot set LAN player limit to %d.", playerLimit);
            return false;
        }
        maxPlayers = static_cast<uint32_t>(playerLimit);
        Broadcast(MakePacket(LAN_PACKET_SERVER_UPDATE, 1, 0, 0, static_cast<uint32_t>(peers.size()), maxPlayers, localName));
        return true;
    }

    int State() const { return state; }
    bool IsHost() const { return state == LAN_STATE_HOSTING; }
    int ServerCount() const { return static_cast<int>(servers.size()); }
    int PlayerCount() const { return static_cast<int>(peers.size()); }

    bool GetServerInfo(int index, LANServerInfo &info) const
    {
        if (index < 0 || static_cast<size_t>(index) >= servers.size())
            return false;
        auto iter = servers.begin();
        std::advance(iter, index);
        info = iter->second.info;
        return true;
    }

    bool GetPlayerInfo(int index, LANPlayerInfo &info) const
    {
        if (index < 0 || static_cast<size_t>(index) >= peers.size())
            return false;
        auto iter = peers.begin();
        std::advance(iter, index);
        info = iter->second.info;
        return true;
    }

    bool SendMessage(uint32_t channel, uint32_t target, const char *message)
    {
        if ((state != LAN_STATE_HOSTING && state != LAN_STATE_CONNECTED) || !message)
            return false;
        const size_t maxPayload = LAN_MAX_DATAGRAM - LAN_HEADER_SIZE;
        const size_t payloadSize = strlen(message);
        if (payloadSize > maxPayload) {
            PrintLog("LAN messages are limited to %u bytes.", static_cast<unsigned int>(maxPayload));
            return false;
        }
        if (target && peers.find(target) == peers.end())
            return false;

        const uint32_t sender = state == LAN_STATE_HOSTING ? 1 : localPlayerId;
        const LANPacket packet = MakePacket(LAN_PACKET_DATA, sender, target, channel,
                                            static_cast<uint32_t>(peers.size()), maxPlayers, message);
        if (state == LAN_STATE_HOSTING) {
            if (target) {
                if (target == 1)
                    QueueMessage(sender, channel, message);
                else
                    SendToSession(packet, peers[target].endpoint);
            }
            else
                Broadcast(packet, sender);
        }
        else
            SendToSession(packet, serverEndpoint);
        return true;
    }

    bool ReceiveMessage(LANMessage &message)
    {
        if (messages.empty())
            return false;
        message = std::move(messages.front());
        messages.pop_front();
        return true;
    }

private:
    enum Role {
        LAN_ROLE_NONE,
        LAN_ROLE_HOST,
        LAN_ROLE_CLIENT,
    };

    LANPacket MakePacket(uint8_t type, uint32_t sender, uint32_t target, uint32_t channel, uint32_t playerCount, uint32_t limit,
                         const std::string &payload) const
    {
        LANPacket packet;
        packet.type        = type;
        packet.sender      = sender;
        packet.target      = target;
        packet.channel     = channel;
        packet.playerCount = playerCount;
        packet.maxPlayers  = limit;
        packet.payload     = payload;
        return packet;
    }

    void CloseSession()
    {
        ++sessionGeneration;
        asio::error_code ec;
        sessionSocket.cancel(ec);
        sessionSocket.close(ec);
        sessionReceivePending = false;
        localPlayerId = 0;
        sessionPort = 0;
    }

    void StartSessionReceive()
    {
        if (!sessionSocket.is_open() || sessionReceivePending)
            return;
        sessionReceivePending = true;
        const uint64_t generation = sessionGeneration;
        sessionSocket.async_receive_from(asio::buffer(sessionBuffer), sessionSender,
                                         [this, generation](const asio::error_code &ec, size_t bytesReceived) {
                                             if (generation != sessionGeneration)
                                                 return;
                                             sessionReceivePending = false;
                                             if (!ec)
                                                 HandleSessionPacket(sessionBuffer.data(), bytesReceived, sessionSender);
                                             if (sessionSocket.is_open())
                                                 StartSessionReceive();
                                         });
    }

    void StartDiscoveryReceive()
    {
        if (!discoverySocket.is_open() || discoveryReceivePending)
            return;
        discoveryReceivePending = true;
        const uint64_t generation = discoveryGeneration;
        discoverySocket.async_receive_from(asio::buffer(discoveryBuffer), discoverySender,
                                           [this, generation](const asio::error_code &ec, size_t bytesReceived) {
                                               if (generation != discoveryGeneration)
                                                   return;
                                               discoveryReceivePending = false;
                                               if (!ec)
                                                   HandleDiscoveryPacket(discoveryBuffer.data(), bytesReceived, discoverySender);
                                               if (discoverySocket.is_open())
                                                   StartDiscoveryReceive();
                                           });
    }

    void SendToSession(const LANPacket &packet, const udp::endpoint &endpoint)
    {
        SendToSession(EncodePacket(packet), endpoint);
    }

    void SendToSession(const std::vector<uint8_t> &packet, const udp::endpoint &endpoint)
    {
        if (!sessionSocket.is_open())
            return;
        asio::error_code ec;
        sessionSocket.send_to(asio::buffer(packet), endpoint, 0, ec);
        if (ec)
            PrintLog("LAN send failed: %s", ec.message().c_str());
    }

    void SendToDiscovery(const LANPacket &packet, const udp::endpoint &endpoint)
    {
        if (!discoverySocket.is_open())
            return;
        const std::vector<uint8_t> encoded = EncodePacket(packet);
        asio::error_code ec;
        discoverySocket.send_to(asio::buffer(encoded), endpoint, 0, ec);
        if (ec)
            PrintLog("LAN discovery send failed: %s", ec.message().c_str());
    }

    void SendSearch()
    {
        if (!discoverySocket.is_open())
            return;
        const LANPacket request = MakePacket(LAN_PACKET_SEARCH, 0, 0, 0, 0, 0, "");
        const udp::endpoint broadcast(asio::ip::address_v4::broadcast(), static_cast<unsigned short>(discoveryPort));
        SendToDiscovery(request, broadcast);
        SendToDiscovery(request, udp::endpoint(asio::ip::address_v4::loopback(), static_cast<unsigned short>(discoveryPort)));
    }

    void SendJoin()
    {
        if (sessionRole == LAN_ROLE_CLIENT && state == LAN_STATE_CONNECTING)
            SendToSession(MakePacket(LAN_PACKET_JOIN, 0, 0, 0, 0, 0, localName), serverEndpoint);
    }

    void SendHeartbeat()
    {
        if (state == LAN_STATE_CONNECTED)
            SendToSession(MakePacket(LAN_PACKET_HEARTBEAT, localPlayerId, 0, 0, 0, 0, ""), serverEndpoint);
    }

    void Broadcast(const LANPacket &packet, uint32_t exceptPlayer = 0)
    {
        for (const auto &entry : peers) {
            if (entry.first != 1 && entry.first != exceptPlayer)
                SendToSession(packet, entry.second.endpoint);
        }
    }

    void SendHostInfo(const udp::endpoint &endpoint, uint8_t type, uint32_t playerId = 0, const std::string &payload = "")
    {
        SendToSession(MakePacket(type, playerId, playerId, 0, static_cast<uint32_t>(peers.size()), maxPlayers,
                                 payload.empty() ? localName : payload), endpoint);
    }

    void HandleDiscoveryPacket(const uint8_t *data, size_t size, const udp::endpoint &sender)
    {
        LANPacket packet;
        if (!DecodePacket(data, size, packet) || packet.type != LAN_PACKET_ANNOUNCE || sender.address().is_v4() == false)
            return;

        LANServerInfo info;
        info.address     = sender.address().to_string();
        info.name        = packet.payload;
        info.port        = sender.port();
        info.playerCount = static_cast<int>(packet.playerCount);
        info.maxPlayers  = static_cast<int>(packet.maxPlayers);
        const std::string key = info.address + ":" + std::to_string(info.port);
        servers[key] = LANDiscoveredServer{ info, Clock::now() };
    }

    void HandleSessionPacket(const uint8_t *data, size_t size, const udp::endpoint &sender)
    {
        LANPacket packet;
        if (!DecodePacket(data, size, packet))
            return;

        if (state == LAN_STATE_HOSTING) {
            HandleHostPacket(packet, sender);
            return;
        }
        if (sessionRole == LAN_ROLE_CLIENT)
            HandleClientPacket(packet, sender);
    }

    void HandleHostPacket(const LANPacket &packet, const udp::endpoint &sender)
    {
        if (packet.type == LAN_PACKET_SEARCH) {
            SendToSession(MakePacket(LAN_PACKET_ANNOUNCE, 1, 0, 0, static_cast<uint32_t>(peers.size()), maxPlayers, localName), sender);
            return;
        }

        if (packet.type == LAN_PACKET_JOIN) {
            for (const auto &entry : peers) {
                if (entry.first != 1 && entry.second.endpoint == sender) {
                    SendHostInfo(sender, LAN_PACKET_JOINED, entry.first);
                    SendExistingPeers(sender, entry.first);
                    return;
                }
            }
            if (packet.payload.empty() || packet.payload.size() > 128 || peers.size() >= maxPlayers) {
                SendToSession(MakePacket(LAN_PACKET_REJECTED, 1, 0, 0, static_cast<uint32_t>(peers.size()), maxPlayers, "full"), sender);
                return;
            }

            const uint32_t id = nextPlayerId++;
            peers.emplace(id, LANPeer{ { id, packet.payload }, sender, Clock::now() });
            SendHostInfo(sender, LAN_PACKET_JOINED, id);
            SendExistingPeers(sender, id);
            const LANPacket joined = MakePacket(LAN_PACKET_PLAYER_JOINED, id, 0, 0, static_cast<uint32_t>(peers.size()), maxPlayers,
                                                packet.payload);
            Broadcast(joined, id);
            BroadcastServerUpdate();
            return;
        }

        auto peer = peers.find(packet.sender);
        if (peer == peers.end() || packet.sender == 1 || peer->second.endpoint != sender)
            return;

        peer->second.lastSeen = Clock::now();
        switch (packet.type) {
            case LAN_PACKET_HEARTBEAT:
                SendToSession(MakePacket(LAN_PACKET_SERVER_UPDATE, 1, packet.sender, 0, static_cast<uint32_t>(peers.size()), maxPlayers,
                                         localName), sender);
                break;
            case LAN_PACKET_LEAVE:
                RemovePeer(packet.sender);
                break;
            case LAN_PACKET_DATA:
                QueueMessage(packet.sender, packet.channel, packet.payload);
                if (packet.target == 0)
                    Broadcast(packet, packet.sender);
                else if (packet.target != 1) {
                    auto target = peers.find(packet.target);
                    if (target != peers.end())
                        SendToSession(packet, target->second.endpoint);
                }
                break;
            default: break;
        }
    }

    void SendExistingPeers(const udp::endpoint &endpoint, uint32_t joiningPlayer)
    {
        for (const auto &entry : peers) {
            if (entry.first == joiningPlayer)
                continue;
            SendToSession(MakePacket(LAN_PACKET_PLAYER_JOINED, entry.first, joiningPlayer, 0, static_cast<uint32_t>(peers.size()),
                                     maxPlayers, entry.second.info.name), endpoint);
        }
    }

    void HandleClientPacket(const LANPacket &packet, const udp::endpoint &sender)
    {
        if (sender != serverEndpoint)
            return;

        switch (packet.type) {
            case LAN_PACKET_JOINED:
                if (state != LAN_STATE_CONNECTING)
                    return;
                localPlayerId = packet.sender;
                state = LAN_STATE_CONNECTED;
                lastServerSeen = Clock::now();
                nextHeartbeat = lastServerSeen + LAN_HEARTBEAT_INTERVAL;
                peers.clear();
                peers.emplace(1, LANPeer{ { 1, packet.payload }, serverEndpoint, lastServerSeen });
                peers.emplace(localPlayerId, LANPeer{ { localPlayerId, localName }, udp::endpoint(), lastServerSeen });
                break;
            case LAN_PACKET_REJECTED:
                PrintLog("LAN host rejected the connection: %s.", packet.payload.c_str());
                CloseSession();
                state = LAN_STATE_ERROR;
                break;
            case LAN_PACKET_PLAYER_JOINED:
                if (state == LAN_STATE_CONNECTED) {
                    peers[packet.sender] = LANPeer{ { packet.sender, packet.payload }, udp::endpoint(), Clock::now() };
                    lastServerSeen = Clock::now();
                }
                break;
            case LAN_PACKET_PLAYER_LEFT:
                peers.erase(packet.sender);
                lastServerSeen = Clock::now();
                break;
            case LAN_PACKET_SERVER_UPDATE:
                lastServerSeen = Clock::now();
                if (peers.find(1) != peers.end())
                    peers[1].info.name = packet.payload;
                break;
            case LAN_PACKET_HEARTBEAT:
                lastServerSeen = Clock::now();
                break;
            case LAN_PACKET_DATA:
                if (packet.target == 0 || packet.target == localPlayerId)
                    QueueMessage(packet.sender, packet.channel, packet.payload);
                lastServerSeen = Clock::now();
                break;
            case LAN_PACKET_SHUTDOWN:
                PrintLog("LAN host closed the session.");
                CloseSession();
                peers.clear();
                state = LAN_STATE_IDLE;
                break;
            default: break;
        }
    }

    void QueueMessage(uint32_t sender, uint32_t channel, const std::string &payload)
    {
        if (messages.size() >= LAN_MAX_MESSAGES) {
            if (!messageOverflowLogged) {
                PrintLog("LAN message queue full; dropping incoming messages.");
                messageOverflowLogged = true;
            }
            return;
        }
        messages.push_back({ sender, channel, payload });
    }

    void RemovePeer(uint32_t id)
    {
        auto peer = peers.find(id);
        if (peer == peers.end() || id == 1)
            return;
        peers.erase(peer);
        Broadcast(MakePacket(LAN_PACKET_PLAYER_LEFT, id, 0, 0, static_cast<uint32_t>(peers.size()), maxPlayers, ""));
        BroadcastServerUpdate();
    }

    void BroadcastServerUpdate()
    {
        Broadcast(MakePacket(LAN_PACKET_SERVER_UPDATE, 1, 0, 0, static_cast<uint32_t>(peers.size()), maxPlayers, localName));
    }

    asio::io_context io;
    udp::socket discoverySocket;
    udp::socket sessionSocket;
    std::array<uint8_t, LAN_MAX_DATAGRAM> discoveryBuffer{};
    std::array<uint8_t, LAN_MAX_DATAGRAM> sessionBuffer{};
    udp::endpoint discoverySender;
    udp::endpoint sessionSender;
    udp::endpoint serverEndpoint;
    std::map<std::string, LANDiscoveredServer> servers;
    std::map<uint32_t, LANPeer> peers;
    std::deque<LANMessage> messages;
    LANConnectionState state = LAN_STATE_IDLE;
    Role sessionRole = LAN_ROLE_NONE;
    std::string localName;
    uint32_t localPlayerId = 0;
    uint32_t nextPlayerId = 2;
    uint32_t maxPlayers = 1;
    int sessionPort = 0;
    int discoveryPort = 0;
    bool searching = false;
    bool discoveryReceivePending = false;
    bool sessionReceivePending = false;
    bool messageOverflowLogged = false;
    uint64_t discoveryGeneration = 0;
    uint64_t sessionGeneration = 0;
    Clock::time_point searchUntil{};
    Clock::time_point nextSearch{};
    Clock::time_point joinStarted{};
    Clock::time_point joinTimeout{};
    Clock::time_point nextJoinAttempt{};
    Clock::time_point nextHeartbeat{};
    Clock::time_point lastServerSeen{};
};

LANService &Service()
{
    static LANService service;
    return service;
}

}

void PumpLANNetworking() { Service().Pump(); }
bool LANHost(int port, int maxPlayers, const char *name) { return Service().Host(port, maxPlayers, name); }
bool LANFindServers(int port) { return Service().FindServers(port); }
bool LANJoinServer(const char *address, int port, const char *playerName) { return Service().Join(address, port, playerName); }
void LANDisconnect() { Service().Disconnect(); }
bool LANSetMaxPlayers(int maxPlayers) { return Service().SetMaxPlayers(maxPlayers); }
int LANGetState() { return Service().State(); }
bool LANIsHost() { return Service().IsHost(); }
int LANGetServerCount() { return Service().ServerCount(); }
bool LANGetServerInfo(int index, LANServerInfo &info) { return Service().GetServerInfo(index, info); }
int LANGetPlayerCount() { return Service().PlayerCount(); }
bool LANGetPlayerInfo(int index, LANPlayerInfo &info) { return Service().GetPlayerInfo(index, info); }
bool LANSendMessage(uint32_t channel, uint32_t target, const char *message) { return Service().SendMessage(channel, target, message); }
bool LANReceiveMessage(LANMessage &message) { return Service().ReceiveMessage(message); }

#else

void PumpLANNetworking() {}
bool LANHost(int, int, const char *) { return false; }
bool LANFindServers(int) { return false; }
bool LANJoinServer(const char *, int, const char *) { return false; }
void LANDisconnect() {}
bool LANSetMaxPlayers(int) { return false; }
int LANGetState() { return LAN_STATE_IDLE; }
bool LANIsHost() { return false; }
int LANGetServerCount() { return 0; }
bool LANGetServerInfo(int, LANServerInfo &) { return false; }
int LANGetPlayerCount() { return 0; }
bool LANGetPlayerInfo(int, LANPlayerInfo &) { return false; }
bool LANSendMessage(uint32_t, uint32_t, const char *) { return false; }
bool LANReceiveMessage(LANMessage &) { return false; }

#endif
