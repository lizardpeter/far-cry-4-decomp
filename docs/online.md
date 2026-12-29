# The online layer, and the project's own server

How the PC prototype (`pc_proto`, linked 2014-09-20) goes online, and what `server/`, `enhanced/online/` and
`tests/online/` replace. Each statement says how it is known: **code** (read in the original), **run** (seen with the
original client's code in the emulator, against our server), **played** (seen in the real game, two copies under Wine
on one machine, each with a network address of its own), **unknown**.

The server is not Ubisoft's, doesn't claim to be, and knows nothing about ownership: the game is assumed to have started
normally and passed its own checks. No Uplay ticket, password or session is sent to it. Nothing here was tried against a
real Ubisoft server.

## State of it

| | |
|---|---|
| Login with name and password | works (run) |
| Create, find, join, leave, update and end a match; list its players | works (run), at the level of `CRendezVousClientImpl` |
| Login from the main menu, custom match, Quick Play, one player's search finding the other's match | works (played) |
| A whole match of two: lobby, both load the map, spawn, see each other move, shoot, a kill on both screens, second round with the sides changed, result, back to the lobby | works (played: Demon Mask on Frost, found by Quick Play) |
| Outpost, a whole match of two | works (played, on Factory and Plantation): found from its tile, the zone captured with the same percentage on both screens, both rounds with the sides changed |
| Propaganda, one round of two | works (played, on Hospital): spawn points for each side, clock, end of the round, sides changed. **Not tested**: destroying an objective, and the end of the match |
| Custom Match | works (played: Outpost on Cash Crop): "Friends Only" joined from the page of friends, "Invite Only" by an invitation that the other accepted on the start menu; start, countdown, both in the map |
| Friends and invitations | work (played): whoever is on the server is in the game's list of friends (F2), with "Join" and "Invite To Game". Everything between them, as parties, is not there |
| More than two players | **not tested** |
| Players in different homes, behind routers, without a VPN or any setting | works (played: Outpost on Cash Crop, each game behind a router of its own, both with the same private address). Directly; through the server where the routers don't allow it, and when the direct way breaks during a round |
| The game on Windows itself | **not tested**, only under Wine |
| Logging in again after the connection to the server was lost | works (played) with P0176 and P0177, for both of two games: lost in the menu, three times in a row, once with the server away for minutes. Lost in a match: both leave it, get the message, and were logged in again 23 s later |
| Co-op in the campaign | works (played): one invites, the other accepts on the start menu, both are in the same house and see each other move. No mission was played together. The invitation was sent with the command `invite`, and the guest's progress was faked, see [below](#friends-and-invitations) |
| Stats, profile storage, news and message of the day, leaderboards, map sharing | not in the server: answered with "not implemented", which the match above got by with |

With the players' packets sealed (played, once, on Outpost, each game behind a router of its own): lobby, both rounds up to the middle of the second, directly between the two. Of 13,577
datagrams recorded on the way nothing was readable; the longest was 1395 bytes.

The match was played with a build that differs from the repository's in two things: the rule that online play is off while
P0003, P0004 or P0005 is on was lifted, and each copy had an account id of its own from the replaced Uplay loader. Neither
is in the repository.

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
5. The menu then sets the language (`SetLocaleCode`) and wants the player's id and name from
   `PostLoginInitializeOnlineSystems`; without them it says that the service is not available. (played)
6. The punch client is started. Without ubiservices its addresses are empty and it is started all the same. (code)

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

The RC4 key is a constant of the library and starts again with each packet, so **it protects nothing** by itself. That is why all of this goes
in sealed datagrams, below. The access key only keeps other communities' games out.

**Sealed** (P0174; `enhanced/online/seal.cpp`, `server/server/src/seal.rs`). `Noise_NK_25519_ChaChaPoly_BLAKE2b` of the Noise protocol framework, with
Monocypher 4 in the game and the `snow` crate in the server; the prologue is `FC4S1`. The server has a key pair for good, and the players have its public half in
`fc4_online.ini`. Each connection makes keys of its own, which are forgotten afterwards.

| Message | After `FC4S` | |
|---|---|---|
| 1, hello, from the game | Noise's first message (48 bytes), 4 zeros | sent again every 250 ms while the library has something to send |
| 2, answer | number of the session (32 bits), Noise's second message (48) | as long as the hello, so a forged sender gains nothing |
| 3, data, both ways | number of the session, number of the datagram (64 bits), the library's datagram encrypted, 16 bytes of tag | 33 bytes more than without. Each number counts once, up to 64 late |

- Who reads along sees that somebody plays, when, and how much is sent. No name, no password, no call.
- Who changes, repeats or makes up datagrams gets nowhere: they are dropped. Who answers in the server's place can't without its private key.
- The game takes at most 1000 bytes, so the server puts at most 940 in a packet.
- A new connection of the library (Syn) gets a new session, so a server that was started again is no obstacle.
- The hook is `rdv::Socket::Send` for what goes out and `UDPTransport::FillPacketQueueFromBuffer` for what came in. The server answers nothing that isn't sealed.
- What the games send each other is sealed with keys of their own: "From player to player".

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
| same | `SendInvitation`, `AcceptInvitation`, `DeclineInvitation`, `CancelInvitation` | yes |
| same | `GetSessions`, `SplitSession`, `GetInvitationsReceived`, `GetInvitationReceivedCount` | no |
| `NotificationProtocol` | `ProcessNotificationEvent_V1`, called by the server: invitations, and our own who comes and goes | yes |
| OfflineGameNotifications | | no |
| PlayerStats, SkillRating | leaderboards, statistics, levels for matchmaking | no |
| UserStorage | index of stored files; the files go by HTTP through ubiservices | no |
| `LocalizationProtocol` | `SetLocaleCode_V1` | yes: the main menu needs its answer |
| News, Privileges, Challenge, FriendSync, IP2Location, Rpne, Health, Monitoring | | no |
| the classes `FcxArena`, `FcxTip`, `FcxVip` and `FcxMigration` | the game's own (`customservices/ddl`) | no |

Result codes: `0001_0001` success; `8001_xxxx` the library (2 not implemented, 6 access denied, A invalid argument);
`8003_0065` wrong name or password; `8012_xxxx` game sessions (3 no such session, 5 only for the host, 6 and 7 no public or
private place, A not in it, B already in it).

### Properties of a session

`CSessionRdVUtils` (18058FBE0, 18058F990) and `CGameMatchmakingProvider_RdV` put these in, as pairs of 32-bit numbers: 3 and 4
most public and private players, 5 and 6 how many there are, 65 key of the match, 74 and 7F (80 and 81 in a search) the two
halves of the map's id, 67 in progress, 78 game mode (3 party, 4 Outpost, 6 Demon Mask, 7 Propaganda; 0 in a search: any but a party), 7C checksum of the game's version, 82 version of the map, 8C playlist (-7 custom),
8E quick match, 90 and 91 lowest and highest level, 92 level, 93 flags of the group, 94 top rated (all hexadecimal). The
server keeps them without knowing them, except the counts, the levels and the mode.

The list of players to add has two parts, those in public places and those in private ones, in this order. (played)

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

**Private match**: create with private places, then invitations or a search by the party's session. **Matchmaking** goes by playlist: a mode with its maps
and rules, as JSON from the web services. Without playlists the menu says that there are none, so P0093 adds one for each mode, with
the ten maps of the game's files, two players to start and ten minutes a round. The players of one server need the same. (played)
Its steps (`quickmatchstate*.cpp`): idle, find, ping the candidates, join one, or create, then merge with another; the search is by the
properties above. (The steps are the names of the files; they were not followed.) **Co-op**: by [invitation](#friends-and-invitations) from the page of friends, or as below.

**Co-op without an invitation** (played). The co-op page of the pause menu can also open the campaign to the public and look for an open
one (`ExecuteOpenSession` 1812A7460, `ExecuteSearchSession` 1812A75B0), and on a server of one's own the public is one's friends. The game
allows it from a certain mission on (`CFCXCoopService::AllowCoopPlay`, called by the scripts), and not during missions for one
player. The commands `coop ...` ([enhanced-build.md](enhanced-build.md#commands)) do the same without the menu. In the test, the opening missions were marked as
completed by script and `coop allow` was used; that the menu's own entries work in the normal course of the story is **not tested**.

- The search asks for the playlist -8 and the same version. From the main menu it asks for a session that is not in progress, which a campaign never is:
  our server leaves that property out for co-op. It also leaves out sessions the searcher is in, whose ping nobody answers (10 s lost).
- A guest joining from a campaign of their own got "Cannot connect to the game session", twice, after the host had let them in; from the
  main menu it works. The cause is **unknown**. Another time that guest crashed: a mission of the campaign it left was still in use (B0263, P0171).
  With that fixed it joined from there, the one time it was tried since.
- Then the host restarts its world and both load it, in the steps of `CNetGameCtrlStateMachine`. The original can hang there (B0255, P0132).

## Between the players

- **Storm** carries the game itself (replication, voice, custom map files), and no server takes part once two games are
  connected. The address of a player is a URL such as `prudp:/address=..;port=..;type=2`, with the ids `punchGUID` and
  `peerGUID`, which the server passes on.
- `Register_V1` gives each connection a number of its own; it becomes the player's id among the others, who must all differ.
  The server leaves out a URL's parameters without a value, because the client's parser then swallows the next one. (played)
- The original's way through routers is the punch client. With it a link waits for Ubisoft's punch server and sends nothing
  before. P0094 leaves it out, as the game's own `-host` and `-client` do, and a link starts at the address it has. Ours is
  the next section.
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
- Voice (`code/onlinesession/voice`, Storm's `voice/`) goes from player to player in a session and needs no server. (played) The
  enhanced build sends it as Opus: [audio.md](audio.md).

### From player to player

Below Storm, in `enhanced/online/paths.cpp` (P0095, P0096). Storm sees one address for each player that never changes: the
game draws it at its start from 240.0.0.0/4, which no network uses, signs its packets with it and registers it at the server.
What goes to such an address, or comes to Storm's main socket, passes through this layer, on the same UDP port 9000.

1. The game makes a key pair at its start and never shows the secret half to anybody. It opens a sealed session with our
   server (the messages `FC4S` above, one session more than the login's) and says hello through it every 10 seconds, with the public half. That keeps its
   router open for the answers and shows the server where it is seen.
2. To send to a player it asks to be introduced: the server tells **both** where the other is, as seen from outside and in
   its own network, and each the other's public key, again sealed. The first packets wait for that answer, at most 8 of them for 2 seconds.
   From then on they go through the server at once.
3. Both probe all of these addresses, 5 times a second at first. What goes out opens the own router for the other's probes.
   The first address that answers is the way from then on.
4. A probe a second keeps it open. After 4 seconds without an answer packets go through the server again, and the search goes on.

| Home | Result (`tests/online/nat.py`, Linux' own address translation) |
|---|---|
| Two ordinary routers; one open address; two players in one home; five players in three homes | direct |
| A router that uses another port for each destination ("strict", "symmetric", many mobile networks) and an open address | direct |
| The same and an ordinary router, or two of them | through the server |
| The server stops during the game | the direct ways stay |
| The server is started again while it passes packets on | they go on after 9 s in the test; at most about 12 |

Messages start with `FC4T` and a kind, in little endian. `own` and `peer` are game addresses, an endpoint is an address (4) and a port (2).

| Kind | From, to | Then |
|---|---|---|
| 1 hello | game, server; in the sealed session | own, secret (8), endpoint in its own network, public key (32) |
| 2 call | game, server; in the sealed session | own, peer |
| 3 relay | game, server | own, peer, **sealed**: sender's port, Storm's packet |
| 4 welcome | server, game; in the sealed session | own |
| 5 peer | server, game; in the sealed session | peer, endpoint seen, endpoint in its own network, public key |
| 6 relayed | server, game | peer, **sealed** as it came with 3 |
| 7, 8 probe and its answer | game, game | own, **sealed**: time (4) |
| 9 data | game, game | own, **sealed**: sender's port, Storm's packet |

**Sealed** is the packet's number (8), the text in ChaCha20-Poly1305 and the tag (16); the kind is covered by the tag (3 and 6 count as 9). Two players' keys, one for each direction, come
from X25519 of one's secret and the other's public key, then BLAKE2b over a label, that result, both public keys and both game addresses (`PairSeal` in
`enhanced/online/seal.h`). A number is never used twice in a run of the game, also when a player goes and comes back, and is taken once, up to 64 late.

- Who reads along, and who runs the server, sees which game addresses exchange packets, when and how long they are. Neither can read or change them: no voice, no position, no name.
- A packet counts by who sealed it, not by where it comes from. What was changed, repeated or made up is dropped without an answer.
- **The server is trusted with one thing:** that the public keys it hands out are the players'. Whoever has taken over the server could give out keys of his
  own and sit in between. Players don't compare keys with each other.
- Whoever has the game address of a player can't use it: the address belongs to who said hello first, by its secret, and only as long as somebody is logged in with it.
- 24 bytes more than unsealed, 35 with the head and the port. Storm itself encrypts nothing.
- Game and server have to be of the same version: older ones don't understand each other here, and then players don't find each other.

The server (`server/server/src/tunnel.rs`) does all this only for addresses that logged in players registered, and passes on at most 512 KB a second for each. IPv4 only.
`tests/online/players.py` has two games' ends and the real server talk to each other, and reads, changes, repeats and relabels what they send.

**Other subjects.** Leaderboards and stats go to RendezVous. Friends and messages come from Uplay and ubiservices. News is
ubiservices'. Shared maps are found and rated in UserStorage and fetched by HTTP; `DownloadCustomMapFromHostEnabled` says a host can
also give its map to who joins (code, not tried).

## The server

```
cd server && cargo build --release
echo 'a password' | target/release/fc4-server add-account Ajay
target/release/fc4-server --bind 0.0.0.0:21000        # without --bind only this machine can reach it
```

`--help` has the rest; `--log-calls` shows the calls of players who are logged in with their results and arguments (never the
login), to see what a game asks for. Only the server's
UDP port 21000 must be reachable from outside: on a home computer the router has to forward it. The players set nothing.

Accounts are in SQLite with Argon2id hashes; matches are only in memory. A message that isn't well formed
ends the connection or is refused, lists and strings have limits, a client that reads no answers is dropped, and after eight
wrong passwords an address waits a minute. The server prints its public key when it starts (`key=...`): give it to the players with the address, in a way
that nobody can change it on. It is made at the first start and kept in the accounts' file; without that file every player needs the new one. Whoever runs a
server could write the passwords down as they come, so players should still **use one they use nowhere else**.

## The game's side

`enhanced/online/`, patches P0090 to P0096 and P0174. `fc4_online.ini` in the game's `Saved` folder ([saved.md](saved.md)):

```
[server]
address=192.0.2.7
port=21000
key=<64 digits, from the server>
access_key=fc4-community
[player]
name=Ajay
password=...
```

It needs a copy that Uplay or Steam has checked: while P0003, P0004 or P0005 is on in `fc4_enhanced.ini`, online play is
off, and the log says so.

Without the file, or with anything in it that can't be used (no key, for one, which the log says), every function does what the original does. With it the login
leaves out ubiservices, RendezVous goes to that address, and the login is the library's own `Login_V2`. Friends'
synchronisation is left out because it needs ubiservices. Whatever else needs ubiservices (news, files) finds
no connection, and the menus get by without. The replaced Uplay loader has to answer the friends' and party's lists with an
list, empty or not: on a failure the game reads the list all the same (B0247).
Uplay itself is neither
touched nor informed.

## Friends and invitations

On PC the game has them from Uplay: the list and its changes as events (`CGameFriendProvider_UPlayPC`), and the invitation from Uplay's
overlay. The consoles' way is still in the library, and that is what our server serves.

- **Friends** are the players of the server (`server/server/src/social.rs`). Once a second it tells each game what is new about the others: that
  they are there, their name, and the match or campaign they are in (not a party). That comes as a notification with a text of our own, which the original
  would pass over. P0157 takes it, and P0156 answers `UPLAY_FRIENDS_GetFriendList` and `UPLAY_GetNextEvent` with it. The event "the list
  has changed" only makes the game look for who is gone; somebody new needs "friend updated" from not a friend to one. Until the login is over the game
  passes over both, so they wait for `IsReadyForFriendUpdates`.
- The page of friends (F2), "Join", "Invite To Game" and the lobby's "Invite Player" are the game's own. "Join" is there for a session with a place that isn't
  private: "Friends Only" makes ten public places, "Invite Only" ten private ones. Our server lets any player into either who knows its number.
- **An invitation** goes by `SendInvitation`; the server sends `{"facility":"GameSession","code":3,"params":{"minortype":5,"param2":<session>,...}}` with the
  player's id. The game asks for the session and keeps the invitation (`CFCXFriendService::CacheInvite`). To ask the player was Uplay's part: P0157 shows
  the game's message box, in the menus only. In a match or the campaign the question waits for the menu, or for "View Invites"; it is dropped when whoever invited
  leaves their game. The answers are minortype 7 (accepted), 8 (declined) and 9 (cancelled), to the other side.
- **Co-op** is only for who has completed the mission "Incursion" in their own campaign (`CFCXCampaignGameFilesService::IsCoopAvailable`,
  181150AB0); the game tells others so after they accept. That is the original's rule and it stays. In the test the guest had no campaign, and that
  function's answer was changed in its memory.
- Nobody can invite to a session they aren't in, or the same player twice within three seconds.

## Tests

- `tests/differential/run.py --module rdv_wire`: the wire format in `src/` against the original.
- `tests/enhanced/test_online.py`, `test_friends.py`: each patched function, with and without the file.
- `tests/online/run.py`: two original clients in the emulator, with the patches, and the real server process: refused
  logins, a private match from start to end, another access key, another server's key, and that nothing readable is sent. The menus, the playlists and the links between
  players are above what runs here; they were played, by hand.
- `tests/online/nat.py`: the way from player to player, behind real address translation (needs root on Linux).
- `cd server && cargo test`: rules, sockets, and nonsense for every parser.

## The later release

The target, the latest PC release, is not analysed. It may have another access key and sandbox, other versions of methods
(`_V2`) and classes, more properties, and changes in the checksum of the game's version, which already keeps two builds apart in
a search. The addresses of the patched functions are the prototype's alone.

## Next, in this order

1. Two PCs with Windows in two homes.
2. Joining from inside a campaign of one's own.
3. Staying in a match when the connection to the server is lost: the packets between the players go on, but the game leaves the match. (Twice in play a client was dropped after a minute of
   silence, which `fc4-server` now logs as `is gone: Silent`; a match of 33 minutes had none. Freezing the test machine for 70 s gives the same, and is the likely, unproven cause.)
4. Stats and stored profiles, message of the day, leaderboards.
