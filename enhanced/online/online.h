// Playing on the project's own server (server/, docs/online.md) instead of Ubisoft's.
#pragma once

// fc4_online.ini in the game's `Saved` folder. Without the file, or without an address in it, the feature is off and
// everything here leaves the game as it is. It is off too while P0003, P0004 or P0005 (no Uplay or Steam) is on.
//
//     [server]
//     address=192.0.2.7        a name or an IPv4 address
//     port=21000
//     key=9f86d081...          the server's public key, 64 digits, which it prints when it starts
//     access_key=fc4-community the server's --access-key
//     [player]
//     name=Ajay                an account of that server, never a Uplay one
//     password=...
struct OnlineSettings {
    char address[128];
    char access_key[64];
    char name[33];
    char password[129];
    unsigned short port;
    unsigned char server_key[32];
};

// The settings, read at the first use, or null if the feature is off.
const OnlineSettings* Online();
