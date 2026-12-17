#ifndef LAN_NETWORKING_H
#define LAN_NETWORKING_H

#include <cstdint>
#include <string>

enum LANConnectionState {
    LAN_STATE_IDLE,
    LAN_STATE_SEARCHING,
    LAN_STATE_HOSTING,
    LAN_STATE_CONNECTING,
    LAN_STATE_CONNECTED,
    LAN_STATE_ERROR,
};

struct LANServerInfo {
    std::string address;
    std::string name;
    int port = 0;
    int playerCount = 0;
    int maxPlayers = 0;
};

struct LANPlayerInfo {
    uint32_t id = 0;
    std::string name;
};

struct LANMessage {
    uint32_t sender = 0;
    uint32_t channel = 0;
    std::string payload;
};

void PumpLANNetworking();
bool LANHost(int port, int maxPlayers, const char *name);
bool LANFindServers(int port);
bool LANJoinServer(const char *address, int port, const char *playerName);
void LANDisconnect();
bool LANSetMaxPlayers(int maxPlayers);
int LANGetState();
bool LANIsHost();
int LANGetServerCount();
bool LANGetServerInfo(int index, LANServerInfo &info);
int LANGetPlayerCount();
bool LANGetPlayerInfo(int index, LANPlayerInfo &info);
bool LANSendMessage(uint32_t channel, uint32_t target, const char *message);
bool LANReceiveMessage(LANMessage &message);

#endif
