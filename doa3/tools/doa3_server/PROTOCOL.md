# DOA3 lobby protocol (version 3)

UDP, one port (3030 by default). Every packet starts with an 8-byte header,
little-endian:

| offset | size | field                                   |
|-------:|-----:|-----------------------------------------|
| 0      | 4    | magic `0x424C3344` ("D3LB")             |
| 4      | 1    | type                                    |
| 5      | 1    | protocol version (3)                    |
| 6      | 2    | sequence (the server echoes the client's) |

Names are 24 bytes, NUL-padded; the server keeps printable ASCII, at most
20 characters. A game sends from the same socket it uses for netplay, so the
address the server sees is the one other games must reach.

## Game to server

| type | name    | body |
|-----:|---------|------|
| 1    | HELLO   | build u32, player key u32, flags u8 (server 6: bit 0 send me ROOMNEW), name[24], LAN ip[4], LAN port u16, then (server 4) variant u8: 0 DOA3 3.1 (the JAPAN disc), 1 DOA3 3.2 (the PAL disc), 2 DOA3++ (the mod) (left out: 0). Registers; also the keepalive (every 5 s; gone after 20 s silent). |
| 2    | LIST    | page u8, then (server 4) long u8. Sessions of the same build (every variant: one game build runs them all); with long = 1 each LIST entry carries the variant; (server 5) with long = 2 also the players in. Joining or watching another variant's session needs a HELLO with that variant first (error 3 otherwise). |
| 3    | HOST    | state u8 (1 open, 2 in a match), spectators u8, flags u8 (bit 0 private; bits 1-3 the room type: 0 Singles VS, 1 Tag VS, 2 Time Attack Co-op, 3 Survival Co-op, 4 Sparring; bit 4 four players (with bit 6: three); bit 5 a private room's watchers need no PIN, only its players; bit 7 the session uses the DOA2 Ultimate costumes, shown in the list), PIN u16 (0-9999), token u32 (the host's session secret), then (server 5) players in u8 (the host too; left out: 0, not said), then (server 6) announce u8 (1: the player just made this room in Create room; left out: 0). Hosts, or updates the session. A new public open session with announce 1 is told to the games that asked (ROOMNEW), a player key at most once every `announce_gap_seconds` (doa3_server.ini, 30 by default). A new session gets a new room code. |
| 4    | UNHOST  | none. |
| 5    | CONNECT | session u32 (0: by room code), room code[6], mode u8 (1 join, 2 watch), PIN u16 (0xFFFF: none). At most one every 0.5 s. |
| 7    | BYE     | none. |
| 8    | RHEAD   | host in a match: the relay's header (up to 64 bytes; the game's own spectator welcome). |
| 9    | UPLOAD  | host in a match: first u32, n u16 (up to 32), ended u8, then n x 36-byte input pairs. Answered by UPACK. |
| 10   | RGET    | relay id u32, have u32. Needs no registration. Answered by RHEADR (when have is 0) and up to 16 RDATA; also the spectator's keepalive (it counts as watching for 15 s). |
| 11   | KICK    | host: player key u32. That player's joins to this room are refused (error 12) while it stays open; watching is still allowed. Up to 64 a room; forgotten when the host stops hosting. |

## Server to game

| type | name    | body |
|-----:|---------|------|
| 101  | WELCOME | your public ip[4], port u16, server version u16, your id u32, games online u16, hosting u16. |
| 102  | LIST    | page u8, pages u8, count u8, then count x (session u32, host key u32, state u8, spectators u8, flags u8, name[24], and for a long list variant u8, and for long = 2 players in u8 (0: not said, or a finished session)). Up to 30 a page, oldest first. A game tells the two forms apart by the entries' size (an older server sends the short form). |
| 103  | HOSTED  | session u32, room code[6] (letters and digits without 0, 1, I, L, O). |
| 105  | INTRO   | mode u8, role u8 (0: you host, they come to you; 1: you go to them), their key u32, name[24], public ip[4], port u16, LAN ip[4], LAN port u16, their id u32, token u32 (to the game going to the host: the host's session secret; else 0). Sent to both games at once. |
| 106  | ERROR   | code u8, for type u8, arg u16. 1 no such session, 2 session busy (a match is on: watch instead), 3 different build, 4 slow down, 5 server full / too many games from your address, 6 not registered (send HELLO), 7 that is your own session, 8 wrong PIN (arg: tries left before a wait), 9 wait (arg: seconds), 10 no match on yet (watching needs one), 11 PIN needed, 12 the host removed you from that room. |
| 107  | NOTICE  | to a host: wrong PIN tries on its session so far u16. |
| 108  | UPACK   | pairs stored u32. |
| 109  | RDATA   | first u32, total u32, n u16, ended u8, pad u8, then n pairs. With nothing new, n = 0 (the latest total). |
| 110  | RELAY   | to a watcher, in place of an INTRO: relay id u32, total u32, ended u8. |
| 111  | RHEADR  | the relay's header. |
| 112  | ROOMNEW | (server 6) session u32, host key u32, flags u8 (as HOST's), variant u8, name[24]: someone made a public room. Sent to every registered game of the same build whose HELLO set flag bit 0, except the host's own games. |

LIST also shows sessions that ended but are still on the relay, as state 3
(watch only); its spectator count includes the relay's watchers.

After an INTRO both games send to each other's public and LAN addresses at
once; each router then lets the other's packets in, and the games' own
netplay (or spectator) handshake follows, carrying the host's token.

PINs: per address and session, 3 wrong tries are free; then each wrong try
waits 15 s, 30 s, 1 min, 2 min, 5 min, then 10 min each. A right PIN clears
the count.

Relay: kept while its session is live; once it ended (the host said so,
or went quiet for 30 s) it is kept one more hour, and the hour starts again
while anyone still watches. Up to 512 relays, 1 GB in all, 2^21 pairs each.

Limits: 4096 games, 8 per address, 60 packets a second per address (120 at
once). Nothing is written to disk.
