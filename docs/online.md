# The online layer, and the project's own server

How the PC prototype (`pc_proto`, linked 2014-09-20) goes online, and what `server/`, `enhanced/online/` and
`tests/online/` replace. Each statement says how it is known: **code** (read in the original), **run** (seen with the
original client's code in the emulator, against our server), **unknown**.

The server is not Ubisoft's, doesn't claim to be, and knows nothing about ownership: the game is assumed to have started
normally and passed its own checks. No Uplay ticket, password or session is sent to it. Nothing here was tried against a
real Ubisoft server.

## State of it

| | |
|---|---|
| Login with name and password | works (run) |
| Create, find, join, leave, update and end a match; list its players | works (run), at the level of `CRendezVousClientImpl` |
| Two games connecting to each other and playing | **not tested**, and across NAT not possible yet: no punch server |
| Anything in the real game on Windows | **not tested** |
| Invitations and notifications, stats, profile storage, news and message of the day, leaderboards, map sharing | not in the server: answered with "not implemented" |

## Layers

| Layer | Where | What it does |
|---|---|---|
| Game | `code/game/online/provider`, `code/game/gamemodes/services/{match,party,usermapstorage,...}` | what a match, a party, a leaderboard is; one provider for each subject, `_RdV` for RendezVous, `_US` for ubiservices |
| Sessions | `code/onlinesession` | `CSessionManager`, `CSessionImpl`, and operations (`operations/`), which are small state machines |
| Peers | Storm (`external/.../online/storm`) | UDP between the players: sessions, peers, replicated objects ("echo"), voice, NAT detection and punching |
| Server calls | RendezVous (`external/.../online/rendezvous`), namespace `rdv` | reliable UDP to the server, and calls on it |
| Web services | ubiservices | HTTPS: account, ticket, addresses of the others, news, friends, stored files |

## Names, addresses and ports

- `CEngine::Initialize` (18085B3F0) has the application's id, the sandbox name (`FC4C_PC_AGE_RATING`) and the sandbox's
  access key as constants, and gives them to `COnlineServicesManagerImp::Initialize` (1805BFF30). (code)
- The RendezVous address is not in the game. `rdv::Facade::DoLogin` (1820A7AC0) asks ubiservices for it
  (`getSandboxUrl`), and logs in with the ubiservices session's ticket. (code)
- The addresses for NAT detection and punching come the same way: `getPunchUrl` for `detectUrl1`, `detectUrl2` and
  `traversalUrl`, in `CRendezVousInitPunchOperation::DoExecute` (1805529B0). (code)
- The local port of the RendezVous client is 9103. (run)
- `NetworkProfile` in the gamer profile (`CNetworkConfig`, `code/engine/config/networkconfig.cpp`) has the rest, with
  these defaults (code; which of them the PC game really uses is unknown):

| Setting | Default | | Setting | Default |
|---|---|---|---|---|
| `OnlineEnginePort` (Storm) | 9000 | | `LanHostBroadcastPort` | 9004 |
| `OnlineServicePort` | 9001 | | `LanClientBroadcastPort` | 9005 |
| `FileTransferHostPort` | 9002 | | `ScanPortStart` | 9000 |
| `FileTransferClientPort` | 9003 | | `ScanPortRange` | 1000 |

- Command line (`code/crygame/fcxgamecmdlineparser.cpp`): `-login`, `-online`, `-password`, `-keyonline`, `-host`, `-client`,
  `-ip`, `-sessionuid`, `-quickmatch`, `-ranked`, `-dedicated`, `-netemulator`, `-offlinecampaign`, `-sandbox`,
  `-novoicechat`. These are the developers' shortcuts into a match; none sets the server's address. Whether they still
  work in this build is unknown.

## From the start to "online"

1. `COnlineServicesLoginOperationProvider_Online::DoLogin` (18054C280) logs in to ubiservices with the Uplay ticket (`_US`),
   then to RendezVous (`_RdV`). An error in either is the result of the whole.
2. `CRendezVousClientImpl`: `PrepareData` makes the library's `Facade`, `PrepareServiceClients` one client for each service the
   account flags ask for (the game asks for `0x3FFF`, all), `Login` starts `JobBackEndServicesLogin`.
3. `CRendezVousClientImpl::UpdateRdVConnection` (1805B88E0) keeps the connection: states 0 to 7, of which 7 is connected and
   1 and 4 are waits before another try.
4. `CGameMatchmakingProvider_RdV::Login` (180B00410) registers the addresses at which Storm can be reached.
5. The punch client is started. Without ubiservices its addresses are empty and it is started all the same. (code)

## RendezVous on the wire

Reconstructed in `src/external/technology-group/online/rendezvous/onlinecore` and equal to the original in
`tests/differential/test_rdv_wire.py`; `server/rdv` is the same in Rust. All numbers are little endian.

**Packet.** Several can follow each other in a datagram if they have a size.

| Bytes | |
|---|---|
| 1, 1 | source, destination: stream type << 4, port. The login goes from `3F` to `31`; type 3 is RendezVous |
| 1 | kind in 3 bits (0 Syn, 1 Connect, 2 Data, 3 Disconnect, 4 Ping, 5 User, 7 raw), then flags: 08 acknowledges, 10 reliable, 20 wants an acknowledgement, 40 has a size |
| 1 | the sender's session |
| 4 | signature: what the receiver gave the sender |
| 2 | sequence number; the reliable ones count from 1, and `Connect` is the client's 1 |
| 4 | Syn and Connect: the signature the receiver is to use |
| 1 | Data: number of the fragment from 1, 0 for the last |
| 2 | with flag 40: size of the payload |
| n | payload: compressed (one byte in front, 0 for "stored", else zlib), then RC4 |
| 4 | sum of all 32-bit words before it, on top of the sum of the access key |

The RC4 key is a constant of the library and starts again with each packet, so **it protects nothing**: who can read
the traffic can read a password in it. The access key only keeps strangers' packets out.

**Connection.** Syn; its acknowledgement with the server's signature; Connect with that signature and the client's own; its
acknowledgement; then Data. Window 8, up to 20 repeats, a ping after 10 s of silence, given up after 60 s. At most 963 bytes
of payload in a packet.

**Calls** go by name, not by number, so there is no table of method numbers. Request: size (32 bits), protocol, 1 (8 bits),
number of the call, `Protocol::Method_Vn`, list of (class, version), arguments. Answer: size, protocol, 0, 1, number, method
with `*`, results. Failure: size, protocol, 0, 0, result code, number. A string is its size with the zero in 16 bits, the
characters and the zero; a list its count in 32 bits; an id 16 bytes; a variant a type byte (0 none, 1 signed, 2 double,
3 bool, 4 string, 5 date, 6 unsigned, 7 id) and the value.

### Services

| Protocol | Methods seen | Server |
|---|---|---|
| `SimpleAuthenticationProtocol` | `LoginWithToken_V2` (what the game uses), `Login_V2` (name and password), `Authenticate_V2`, `Register_V1` | `Login_V2`, `Register_V1` |
| `GameSessionProtocol` (all `_V1`) | `CreateSession`, `UpdateSession`, `GetSession`, `SearchSessions`, `SearchSessionsWithParticipants`, `AddParticipants`, `RemoveParticipants`, `GetParticipants`, `RegisterURLs`, `AbandonSession` | yes |
| same | `GetSessions`, `SplitSession`, `SendInvitation`, `AcceptInvitation`, `DeclineInvitation`, `CancelInvitation`, `GetInvitationsReceived`, `GetInvitationReceivedCount` | no |
| Notification, OfflineGameNotifications | pushed by the server: invitations, changes | no |
| PlayerStats, SkillRating | leaderboards, statistics, levels for matchmaking | no |
| UserStorage | index of stored files; the files go by HTTP through ubiservices | no |
| News, Localization, Privileges, Challenge, FriendSync, IP2Location, Rpne, Health, Monitoring | | no |
| the classes `FcxArena`, `FcxTip`, `FcxVip` and `FcxMigration` | the game's own (`customservices/ddl`) | no |

Result codes: `0001_0001` success; `8001_xxxx` the library (2 not implemented, 6 access denied, A invalid argument);
`8003_0065` wrong name or password; `8012_xxxx` game sessions (3 no such session, 5 only for the host, 6 and 7 no public or
private place, A not in it, B already in it).

### Properties of a session

`CSessionRdVUtils` (18058FBE0, 18058F990) and `CGameMatchmakingProvider_RdV` put these in, as pairs of 32-bit numbers: 3 and 4
most public and private players, 5 and 6 how many there are, 65 key of the match, 74 and 7F (80 and 81 in a search) the two
halves of the map's id, 78 game mode (3 for a party), 7C checksum of the game's version, 82 version of the map, 8C playlist,
8E quick match, 90 and 91 lowest and highest level, 92 level, 93 flags of the group, 94 top rated (all hexadecimal). The
server keeps them without knowing them, except the counts and levels.

## Sessions in the game

`CSessionManagerImp` starts an operation for each request (create, join, search, invite, migrate, ...), each made of smaller
ones that report back through `OnOperationDone`. (code)

- **Create** (`CSessionCreateOperation`, 18057D980): the session at the server (`...CreateServiceOperation`), and at the same time
  Storm's (`...CreateGameOperation`); then one of the platform if asked for.
- **Join** (`CSessionJoinOperation::Join`, 18057DF10): the service, then the game: Storm connects to the host's registered address.
- **In a session** `CSessionImpl` follows Storm's events: a peer discovered, a request to join (checked for version, room and
  the observers' word in `ValidatePeerJoinCheckList`, 1805C82F0), joined, left; and when the host leaves, migration start, host elected,
  migration end.
- A session is offline, online or LAN (`CSessionInfo::SessionType`), and a group (party) or a match (`GroupType`).

**Private match**: create with private places, then invitations or a search by the party's session. **Matchmaking**
(`quickmatchstate*.cpp`): idle, find, ping the candidates, join one, or create, then merge with another; the search is by the
properties above. (The steps are the names of the files; they were not followed.) **Co-op** (`coopmatchstatesearchprivate.cpp`, `...public.cpp`, `gamepartyprovider.cpp`): the invited player gets a
notification, accepts, joins the party's session and follows its leader into the game. It needs `SendInvitation` and the
notifications, so **an invitation can't reach anybody through our server yet**.

## Between the players

- **Storm** carries the game itself (replication, voice, custom map files), and no server takes part once two games are
  connected. The address of a player is a URL such as `prudp:/address=..;port=..;type=2`, with the ids `punchGUID` and
  `peerGUID`, which the server passes on.
- **NAT**: `stormpunchclient` has its own protocol to the traversal server (`TraversalEngine::ReceiveMessage`, 182250770). Big endian,
  24 bytes in front: length, command, result (16 bits each), cookie (32), id (14 bytes). Commands: 65 and 67 answers to
  login and logout (so 64 and 66 should be the requests), 68 and 69 keep-alive, 6A and 6B echo, with the address seen from
  outside, 6C and 6D probe between players and its answer, 6E asking the server to have somebody probe. Result 4
  means "log in again". (code; not run)
- **LAN**: `CSessionLanBroadcaster` sends a search (`AB CD DC BA`, ..., checksum of the version) to port 32000 by broadcast. This build
  has the sending and nothing that receives or answers, and the factory used online makes the search of RendezVous
  instead. LAN play as such looks **unfinished in the prototype**.
- **By address**: `CMatchService::SearchMatches` with an address uses `CSessionSearchIPOperation`: it pings the host and takes the
  session from the answer, without a server. It still wants a logged in local client. Who sets that address in
  this build was not followed. (code)
- Voice (`code/onlinesession/voice`, Storm's `voice/`) goes from player to player in a session and needs no server. (code)

**Other subjects.** Leaderboards and stats go to RendezVous. Friends and messages come from Uplay and ubiservices. News is
ubiservices'. Shared maps are found and rated in UserStorage and fetched by HTTP; `DownloadCustomMapFromHostEnabled` says a host can
also give its map to who joins (code, not tried).

## The server

```
cd server && cargo build --release
echo 'a password' | target/release/fc4-server add-account Ajay
target/release/fc4-server --bind 0.0.0.0:21000        # without --bind only this machine can reach it
```

`--help` has the rest. Accounts are in SQLite with Argon2id hashes; matches are only in memory. A message that isn't well formed
ends the connection or is refused, lists and strings have limits, a client that reads no answers is dropped, and after eight
wrong passwords an address waits a minute. Tell players to **use a password they use nowhere else**, because of the
protection described above; over the internet a VPN between the players is safer and also does away with NAT.

## The game's side

`enhanced/online/`, patches P0090 to P0092. `fc4_online.ini` in the game's `bin` folder:

```
[server]
address=192.0.2.7
port=21000
access_key=fc4-community
[player]
name=Ajay
password=...
```

It needs a copy that Uplay or Steam has checked: while P0003, P0004 or P0005 is on in `fc4_enhanced.ini`, online play is
off, and the log says so.

Without the file, or with anything in it that can't be used, every function does what the original does. With it the login
leaves out ubiservices, RendezVous goes to that address, and the login is the library's own `Login_V2`. Friends'
synchronisation is left out because it needs ubiservices. Whatever else needs ubiservices (news, files, friends) finds
no connection; **how the menus take that is unknown**, and the first thing to look at in the real game. Uplay itself is neither
touched nor informed.

## Tests

- `tests/differential/run.py --module rdv_wire`: the wire format in `src/` against the original.
- `tests/enhanced/test_online.py`: each patched function, with and without the file.
- `tests/online/run.py`: two original clients in the emulator, with the patches, and the real server process: refused
  logins, a private match from start to end, another access key. P0090 itself is above what runs here.
- `cd server && cargo test`: rules, sockets, and nonsense for every parser.

## The later release

The target, the latest PC release, is not analysed. It may have another access key and sandbox, other versions of methods
(`_V2`) and classes, more properties, and changes in the checksum of the game's version, which already keeps two builds apart in
a search. The addresses of the patched functions are the prototype's alone.

## Next, in this order

1. The real game on Windows with a server on the same machine: does the menu reach "online" without ubiservices?
2. Two games in one network: Storm by the registered address.
3. The punch protocol: detection and traversal.
4. Invitations and notifications, for co-op.
5. Stats and stored profiles, message of the day, leaderboards.
