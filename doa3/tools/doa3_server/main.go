// doa3_server - the DOA3 recomp's online server: the lobby and the spectator relay
// (rollback.220; protocol 3, rollback.221; named doa3_server and versioned, rollback.228).
//
// One UDP port. Games register (player key, display name, build), list the
// open sessions, host one, and ask to join or watch one; the server then
// introduces the two games to each other (each gets the other's public and
// LAN address), and the games' own netplay takes over. The server sees each
// game's public address as its router maps it, so the introduction gets
// through routers that drop unasked packets.
//
// Each hosted session gets a fresh 6-character room code (no address in
// it). A host may make the session private with a 4-digit PIN: the server
// checks it, three wrong tries per address and session are free, then each
// one waits longer (15 s, 30 s, 1, 2, 5, 10 min). The host's own session
// secret (token) is only handed to a game that got past those checks, and
// the host's game refuses anyone without it.
//
// Relay (protocol 3): a host in a match uploads its session's confirmed
// inputs once (36-byte pairs, plus a small header), and spectators download
// them from here, from the start, as many as watch, whatever the host's
// router does, and also after the host left. A relay is kept while its
// session is live; once it ended (or the host went silent for 30 s) it is
// kept one more hour, and that hour starts again while anyone still
// downloads or watches it. In memory only, capped in total.
//
// Nothing is stored: everything lives in memory and goes 20 seconds after a
// game stops sending. Every packet is untrusted: lengths are checked, names
// cleaned, each address rate-limited, the tables capped.
//
// Usage: doa3_server [-port 3030] [-bind 0.0.0.0] [-version]
// See PROTOCOL.md.
package main

import (
	"crypto/rand"
	"encoding/binary"
	"flag"
	"fmt"
	"log"
	"net"
	"os"
	"strings"
	"time"
)

const (
	magic     = 0x424C3344 // "D3LB"
	protoVer  = 3
	serverVer = 6 // rollback.432: game variants (3.1 / 3.2 / 3++) in HELLO and LIST; 5 (2.0.1.24): players in, in HOST and LIST; 6 (2.0.1.36): ROOMNEW
	// the program's version: protocol.release.fix (the Windows file details carry it too: versioninfo.rc)
	Version    = "3.5.0" // rollback.441/447: game variants (JPN / EUR / 3++) in HELLO, LIST and joins; same build only; 3.3.0: players in; 3.4.0: new public rooms announced; 3.4.1: every 30 s a player; 3.5.0: doa3_server.ini, read live
	hdrLen     = 8
	nameLen    = 24
	clientTTL  = 20 * time.Second
	maxClients = 4096
	maxPerIP   = 8
	listPer    = 30
	bucketCap  = 240.0 // packets
	bucketRate = 120.0 // packets per second (a spectator's relay requests and a host's uploads count too; 3.1.2: was 60 / 120,
	// which a host's uploads (a packet a frame from games before rollback.255) and keepalives ran past in about 40 s)
)

// client -> server
const (
	tHello   = 1
	tList    = 2
	tHost    = 3
	tUnhost  = 4
	tConnect = 5
	tBye     = 7
	tRHead   = 8  // host: the relay's header
	tUpload  = 9  // host: pairs
	tRGet    = 10 // spectator: pairs from N on (also its keepalive)
	tKick    = 11 // host: refuse this player key's joins while the room is open (rollback.333)
)

// server -> client
const (
	tWelcome = 101
	tListR   = 102
	tHosted  = 103
	tIntro   = 105
	tError   = 106
	tNotice  = 107
	tUpAck   = 108 // to a host: pairs stored
	tRData   = 109 // to a spectator: pairs
	tRelay   = 110 // to a spectator: watch this relay
	tRHeadR  = 111 // to a spectator: the relay's header
	tRoomNew = 112 // 3.4.0: to a game that asked (HELLO flag 1): someone made a public room
)

const (
	helloNotify  = 1           // HELLO flags bit 0: send me ROOMNEW
	announceKeep = 1024 // player keys remembered for the announce gap (3.5.0: doa3_server.ini, config.go)
)

const (
	pairLen      = 36
	relayPer     = 32               // pairs per packet
	relayBurst   = 16               // packets per request
	relayMax     = 2 << 20          // pairs per relay (9.7 hours)
	relayBytes   = 1 << 30          // all relays together
	relayKeep    = time.Hour        // after the end and the last watcher
	relayIdle    = 30 * time.Second // a host silent this long: the session ended
	watcherAlive = 15 * time.Second
	maxRelays    = 512
)

const (
	roomFlags     = 0xFF // bit 0 private; bits 1-3 the room's type (the game's list); bit 4 four players (rollback.226); bit 5 watching needs no PIN (rollback.244); bit 6 with bit 4: three players (rollback.334); bit 7 the session uses the DOA2U costumes (rollback.402)
	flagPrivate   = 1
	flagOpenWatch = 0x20
	noPIN         = 0xFFFF
	codeLen       = 6
	codeChars     = "23456789ABCDEFGHJKMNPQRSTUVWXYZ" // no 0/O, 1/I/L
)

// error codes
const (
	eNoSession = 1
	eBusy      = 2
	eBuild     = 3
	eSlowDown  = 4
	eFull      = 5
	eNotReg    = 6
	eSelf      = 7
	eWrongPIN  = 8  // arg: tries left before a wait
	eWait      = 9  // arg: seconds
	eNoMatch   = 10 // watching needs a match on
	ePINNeeded = 11
	eKicked    = 12 // the host removed you from that room (watching stays allowed)
)

// a wrong PIN's waits, after the free tries
var pinWaits = []time.Duration{15 * time.Second, 30 * time.Second, time.Minute, 2 * time.Minute,
	5 * time.Minute, 10 * time.Minute}

const pinFree = 3

type pinTries struct {
	fails int
	until time.Time
	last  time.Time
}

type client struct {
	id        uint32
	addr      *net.UDPAddr
	key       uint32
	build     uint32
	variant   uint8 // rollback.432: 0 DOA3 3.1 (JAPAN disc), 1 3.2 (PAL disc), 2 3++ (the mod); HELLO's last byte, absent: 0
	name      string
	lanIP     [4]byte
	lanPort   uint16
	lastSeen  time.Time
	hosting   bool
	state     uint8 // 1 open, 2 in a match
	specs     uint8
	flags     uint8
	playersIn uint8 // 2.0.1.24: players in the room, the host too (HOST's 10th byte; absent: 0, not said)
	lastConn  time.Time
	hostSince time.Time
	pin       uint16
	token     uint32
	code      string
	wrongPINs uint16
	kicked    map[uint32]bool // player keys the host removed from this room
	notify    bool            // 3.4.0: HELLO flag 1, wants ROOMNEW
}

type relay struct {
	id        uint32
	build     uint32
	variant   uint8
	hostKey   uint32
	hostName  string
	hostAddr  string
	priv      bool
	flags     uint8
	pin       uint16
	head      []byte
	pairs     []byte
	ended     bool
	created   time.Time
	lastUp    time.Time
	endedAt   time.Time
	lastWatch time.Time
	watchers  map[string]time.Time
}

func (r *relay) total() uint32 { return uint32(len(r.pairs) / pairLen) }

func (r *relay) watching(now time.Time) int {
	n := 0
	for a, t := range r.watchers {
		if now.Sub(t) > watcherAlive {
			delete(r.watchers, a)
			continue
		}
		n++
	}
	return n
}

type bucket struct {
	tokens float64
	last   time.Time
}

type server struct {
	conn    *net.UDPConn
	byAddr  map[string]*client
	byID    map[uint32]*client
	perIP   map[string]int
	buckets map[string]*bucket
	byCode  map[string]*client
	tries   map[string]*pinTries // address|session
	relays  map[uint32]*relay
	stored  int
	nextID  uint32
	started time.Time
	rx, tx  uint64
	// 3.4.0: when each player key's room was last announced
	announced map[uint32]time.Time
	// 3.5.0: the settings in doa3_server.ini, read again when it changes
	cfg     config
	cfgFile *configFile
}

func main() {
	port := flag.Int("port", 3030, "UDP port")
	bind := flag.String("bind", "0.0.0.0", "address to listen on")
	ver := flag.Bool("version", false, "print the version and exit")
	cfgPath := flag.String("config", "", "settings file (default: doa3_server.ini next to the executable)")
	flag.Parse()
	if *ver {
		fmt.Printf("doa3_server %s (protocol %d)\n", Version, protoVer)
		return
	}
	log.SetFlags(log.Ldate | log.Ltime)
	log.SetOutput(newAsyncWriter(os.Stdout)) // the network loop never waits on the console

	addr := &net.UDPAddr{IP: net.ParseIP(*bind), Port: *port}
	conn, err := net.ListenUDP("udp4", addr)
	if err != nil {
		log.Fatalf("cannot listen on UDP %s:%d: %v", *bind, *port, err)
	}
	s := &server{
		conn:    conn,
		byAddr:  map[string]*client{},
		byID:    map[uint32]*client{},
		perIP:   map[string]int{},
		buckets: map[string]*bucket{},
		byCode:  map[string]*client{},
		tries:   map[string]*pinTries{},
		relays:  map[uint32]*relay{},
		nextID:  1,
		announced: map[uint32]time.Time{},
		started: time.Now(),
	}
	log.Printf("doa3_server %s (protocol %d) listening on UDP %s:%d", Version, protoVer, *bind, *port)
	s.cfgFile = &configFile{path: configPath(*cfgPath)}
	s.cfg = s.cfgFile.start(time.Now())
	s.run()
}

func (s *server) run() {
	buf := make([]byte, 1500)
	lastSweep := time.Now()
	lastStats := time.Now()
	for {
		s.conn.SetReadDeadline(time.Now().Add(time.Second))
		n, from, err := s.conn.ReadFromUDP(buf)
		now := time.Now()
		if err == nil && from != nil {
			s.rx++
			if s.allow(from.IP.String(), now) {
				s.handle(buf[:n], from, now)
			}
		}
		if now.Sub(lastSweep) >= time.Second {
			s.sweep(now)
			lastSweep = now
		}
		s.cfg, _ = s.cfgFile.poll(s.cfg, now) // 3.5.0: doa3_server.ini changed
		if now.Sub(lastStats) >= 10*time.Minute {
			hosts := 0
			for _, c := range s.byID {
				if c.hosting {
					hosts++
				}
			}
			log.Printf("stats: %d games online, %d hosting; %d packets in, %d out", len(s.byID), hosts, s.rx, s.tx)
			lastStats = now
		}
	}
}

// per-address token bucket
func (s *server) allow(ip string, now time.Time) bool {
	b := s.buckets[ip]
	if b == nil {
		if len(s.buckets) > 4*maxClients {
			return false
		}
		b = &bucket{tokens: bucketCap, last: now}
		s.buckets[ip] = b
	}
	b.tokens += now.Sub(b.last).Seconds() * bucketRate
	if b.tokens > bucketCap {
		b.tokens = bucketCap
	}
	b.last = now
	if b.tokens < 1 {
		return false
	}
	b.tokens--
	return true
}

func (s *server) sweep(now time.Time) {
	for _, c := range s.byID {
		if now.Sub(c.lastSeen) > clientTTL {
			s.drop(c, "timed out")
		}
	}
	for ip, b := range s.buckets {
		if now.Sub(b.last) > time.Minute {
			delete(s.buckets, ip)
		}
	}
	for k, t := range s.tries {
		if now.Sub(t.last) > time.Hour && now.After(t.until) {
			delete(s.tries, k)
		}
	}
	for id, r := range s.relays {
		if !r.ended && now.Sub(r.lastUp) > relayIdle {
			r.ended, r.endedAt = true, now
			log.Printf("relay %d (%s): the host went quiet; %d pairs", id, r.hostName, r.total())
		}
		if !r.ended {
			continue
		}
		since := r.endedAt
		if r.watching(now) > 0 {
			since = now
		}
		if r.lastWatch.After(since) {
			since = r.lastWatch
		}
		if now.Sub(since) > relayKeep {
			s.stored -= len(r.pairs)
			delete(s.relays, id)
			log.Printf("relay %d (%s) removed (%d pairs)", id, r.hostName, r.total())
		}
	}
}

func (s *server) newCode() string {
	b := make([]byte, codeLen)
	for {
		rand.Read(b)
		for i := range b {
			b[i] = codeChars[int(b[i])%len(codeChars)]
		}
		if s.byCode[string(b)] == nil {
			return string(b)
		}
	}
}

func (s *server) unhost(c *client) {
	if c.code != "" {
		delete(s.byCode, c.code)
	}
	c.hosting, c.code, c.wrongPINs, c.kicked = false, "", 0, nil
}

func (s *server) drop(c *client, why string) {
	if c.hosting {
		log.Printf("%s (%08X) stops hosting (%s)", c.name, c.key, why)
		s.unhost(c)
	}
	delete(s.byID, c.id)
	delete(s.byAddr, c.addr.String())
	ip := c.addr.IP.String()
	if s.perIP[ip]--; s.perIP[ip] <= 0 {
		delete(s.perIP, ip)
	}
}

func cleanName(b []byte) string {
	var sb strings.Builder
	for _, ch := range b {
		if ch == 0 {
			break
		}
		if ch >= 0x20 && ch <= 0x7E {
			sb.WriteByte(ch)
		}
	}
	n := strings.TrimSpace(sb.String())
	if len(n) > 20 {
		n = n[:20]
	}
	return n
}

func (s *server) send(to *net.UDPAddr, typ uint8, seq uint16, body []byte) {
	p := make([]byte, hdrLen+len(body))
	binary.LittleEndian.PutUint32(p[0:], magic)
	p[4] = typ
	p[5] = protoVer
	binary.LittleEndian.PutUint16(p[6:], seq)
	copy(p[hdrLen:], body)
	s.conn.WriteToUDP(p, to)
	s.tx++
}

// 3.4.0: tell the games that asked (HELLO flag 1) of the same build that c
// made a public room: session u32, key u32, flags u8, variant u8, name[24].
// Not c itself or another game of the same player, and a player's rooms at
// most once every announce_gap_seconds (doa3_server.ini; a room closed and made again is not news twice).
func (s *server) announce(c *client, now time.Time) {
	gap := s.cfg.announceGap // 3.5.0: doa3_server.ini
	if t, ok := s.announced[c.key]; ok && now.Sub(t) < gap {
		return
	}
	if len(s.announced) >= announceKeep {
		for k, t := range s.announced {
			if now.Sub(t) >= gap {
				delete(s.announced, k)
			}
		}
		if len(s.announced) >= announceKeep {
			return
		}
	}
	s.announced[c.key] = now
	b := make([]byte, 4+4+1+1+nameLen)
	binary.LittleEndian.PutUint32(b[0:], c.id)
	binary.LittleEndian.PutUint32(b[4:], c.key)
	b[8] = c.flags
	b[9] = c.variant
	copy(b[10:10+nameLen-1], c.name)
	told := 0
	for _, o := range s.byID {
		if o == c || !o.notify || o.build != c.build || o.key == c.key {
			continue
		}
		s.send(o.addr, tRoomNew, 0, b)
		told++
	}
	log.Printf("%s (%08X) made a public room: told %d games", c.name, c.key, told)
}

func (s *server) sendErr(to *net.UDPAddr, seq uint16, code, forType uint8) {
	s.sendErrArg(to, seq, code, forType, 0)
}

func (s *server) sendErrArg(to *net.UDPAddr, seq uint16, code, forType uint8, arg uint16) {
	b := []byte{code, forType, 0, 0}
	binary.LittleEndian.PutUint16(b[2:], arg)
	s.send(to, tError, seq, b)
}

func putName(b []byte, name string) {
	for i := range b[:nameLen] {
		b[i] = 0
	}
	copy(b[:nameLen-1], name)
}

func (s *server) handle(p []byte, from *net.UDPAddr, now time.Time) {
	if len(p) < hdrLen || binary.LittleEndian.Uint32(p) != magic || p[5] != protoVer {
		return
	}
	typ, seq, body := p[4], binary.LittleEndian.Uint16(p[6:]), p[hdrLen:]
	c := s.byAddr[from.String()]

	switch typ {
	case tHello:
		// build u32, key u32, flags u8, name[24], lan ip[4], lan port u16
		if len(body) < 4+4+1+nameLen+4+2 {
			return
		}
		if c == nil {
			ip := from.IP.String()
			if len(s.byID) >= maxClients || s.perIP[ip] >= maxPerIP {
				s.sendErr(from, seq, eFull, typ)
				return
			}
			c = &client{id: s.nextID, addr: from}
			s.nextID++
			if s.nextID == 0 {
				s.nextID = 1
			}
			s.byID[c.id] = c
			s.byAddr[from.String()] = c
			s.perIP[ip]++
		}
		c.build = binary.LittleEndian.Uint32(body[0:])
		c.notify = body[8]&helloNotify != 0 // 3.4.0
		c.variant = 0
		if len(body) > 4+4+1+nameLen+4+2 { // rollback.432
			c.variant = body[4+4+1+nameLen+4+2]
		}
		c.key = binary.LittleEndian.Uint32(body[4:])
		name := cleanName(body[9 : 9+nameLen])
		if name == "" {
			name = fmt.Sprintf("Player %04X", c.key&0xFFFF)
		}
		c.name = name
		copy(c.lanIP[:], body[9+nameLen:])
		c.lanPort = binary.LittleEndian.Uint16(body[9+nameLen+4:])
		c.lastSeen = now
		// public ip[4], port u16, server ver u16, client id u32, online u16, hosting u16
		w := make([]byte, 16)
		copy(w[0:4], from.IP.To4())
		binary.LittleEndian.PutUint16(w[4:], uint16(from.Port))
		binary.LittleEndian.PutUint16(w[6:], serverVer)
		binary.LittleEndian.PutUint32(w[8:], c.id)
		hosts := 0
		for _, o := range s.byID {
			if o.hosting {
				hosts++
			}
		}
		binary.LittleEndian.PutUint16(w[12:], uint16(min(len(s.byID), 65535)))
		binary.LittleEndian.PutUint16(w[14:], uint16(min(hosts, 65535)))
		s.send(from, tWelcome, seq, w)
		return
	case tBye:
		if c != nil {
			s.drop(c, "left")
		}
		return
	}

	if typ == tRGet { // spectators need not register
		s.handleRelay(typ, seq, body, from, c, now)
		return
	}
	if c == nil {
		s.sendErr(from, seq, eNotReg, typ)
		return
	}
	c.lastSeen = now
	if s.handleRelay(typ, seq, body, from, c, now) {
		return
	}

	switch typ {
	case tList:
		// page u8 -> page u8, pages u8, count u8, entries
		page := 0
		if len(body) >= 1 {
			page = int(body[0])
		}
		// rollback.432: page u8, then 1 for the long list: also the rooms of
		// the other game variants (3.1 / 3.2 / 3++, seen but not joinable),
		// each entry with the variant u8 after the name
		ext := len(body) >= 2 && body[1] >= 1
		// 2.0.1.24: long = 2 also adds the players in u8 after the variant
		ext2 := len(body) >= 2 && body[1] >= 2
		// rollback.447: one DOA3.exe runs every variant, so only its own build's rooms
		// (an older build's showed too, Matt); the long list adds their variants
		listed := func(build uint32, variant uint8) bool {
			_ = variant
			return build == c.build
		}
		var hosts []*client
		for _, o := range s.byID {
			if o.hosting && listed(o.build, o.variant) {
				hosts = append(hosts, o)
			}
		}
		// finished sessions still on the relay: watch from the start
		for _, r := range s.relays {
			if !listed(r.build, r.variant) {
				continue
			}
			if h := s.byID[r.id]; h != nil && h.hosting {
				continue
			}
			fl := r.flags
			hosts = append(hosts, &client{id: r.id, key: r.hostKey, name: r.hostName, state: 3, flags: fl, variant: r.variant,
				hostSince: r.created, specs: uint8(min(r.watching(now), 255))})
		}
		// oldest first, stable
		for i := 1; i < len(hosts); i++ {
			for j := i; j > 0 && hosts[j].hostSince.Before(hosts[j-1].hostSince); j-- {
				hosts[j], hosts[j-1] = hosts[j-1], hosts[j]
			}
		}
		pages := (len(hosts) + listPer - 1) / listPer
		if pages == 0 {
			pages = 1
		}
		if pages > 255 {
			pages = 255
		}
		if page >= pages {
			page = pages - 1
		}
		start := page * listPer
		end := min(start+listPer, len(hosts))
		out := []byte{byte(page), byte(pages), byte(max(end-start, 0))}
		for _, h := range hosts[start:max(end, start)] {
			// session u32, key u32, state u8, specs u8, flags u8, name[24]
			el := 4 + 4 + 3 + nameLen
			if ext {
				el++ // rollback.432: the variant
			}
			if ext2 {
				el++ // 2.0.1.24: the players in
			}
			e := make([]byte, el)
			binary.LittleEndian.PutUint32(e[0:], h.id)
			binary.LittleEndian.PutUint32(e[4:], h.key)
			specs := int(h.specs)
			if r := s.relays[h.id]; r != nil && h.state != 3 {
				specs += r.watching(now)
			}
			e[8], e[9], e[10] = h.state, uint8(min(specs, 255)), h.flags
			putName(e[11:], h.name)
			if ext {
				e[11+nameLen] = h.variant
			}
			if ext2 {
				e[12+nameLen] = h.playersIn // 0 for a finished session (state 3)
			}
			out = append(out, e...)
		}
		s.send(from, tListR, seq, out)

	case tHost:
		// state u8, specs u8, flags u8, pin u16, token u32, then (2.0.1.24) players in u8, then (3.4.0)
		// announce u8 (1: a room the player just made in Create room) -> session u32, code[6]
		if len(body) < 9 {
			return
		}
		fresh := !c.hosting
		if !c.hosting {
			c.hostSince = now
			c.code = s.newCode()
			s.byCode[c.code] = c
			c.wrongPINs = 0
			log.Printf("%s (%08X) hosts, room %s", c.name, c.key, c.code)
		}
		c.hosting = true
		c.state, c.specs, c.flags = body[0], body[1], body[2]&roomFlags
		if c.state != 2 {
			c.state = 1
		}
		c.pin = binary.LittleEndian.Uint16(body[3:])
		if c.pin > 9999 {
			c.flags &^= flagPrivate
		}
		c.token = binary.LittleEndian.Uint32(body[5:])
		c.playersIn = 0
		if len(body) >= 10 {
			c.playersIn = min(body[9], 4)
		}
		if fresh && len(body) >= 11 && body[10] == 1 && c.state == 1 && c.flags&flagPrivate == 0 {
			s.announce(c, now)
		}
		r := make([]byte, 4+codeLen)
		binary.LittleEndian.PutUint32(r, c.id)
		copy(r[4:], c.code)
		s.send(from, tHosted, seq, r)

	case tKick:
		// player key u32: refused as a player of this room while it is open
		if len(body) < 4 || !c.hosting {
			return
		}
		k := binary.LittleEndian.Uint32(body)
		if c.kicked == nil {
			c.kicked = map[uint32]bool{}
		}
		if len(c.kicked) < 64 && !c.kicked[k] {
			c.kicked[k] = true
			log.Printf("%s (%08X) removes %08X from room %s", c.name, c.key, k, c.code)
		}

	case tUnhost:
		if c.hosting {
			log.Printf("%s (%08X) stops hosting", c.name, c.key)
			s.unhost(c)
		}

	case tConnect:
		// session u32 (0: by code), code[6], mode u8 (1 join, 2 watch), pin u16 (0xFFFF: none)
		if len(body) < 4+codeLen+1+2 {
			return
		}
		if now.Sub(c.lastConn) < 500*time.Millisecond {
			s.sendErr(from, seq, eSlowDown, typ)
			return
		}
		c.lastConn = now
		var h *client
		id := binary.LittleEndian.Uint32(body)
		if id != 0 {
			h = s.byID[id]
		} else {
			h = s.byCode[strings.ToUpper(string(body[4:4+codeLen]))]
		}
		mode := body[4+codeLen]
		pin := binary.LittleEndian.Uint16(body[5+codeLen:])
		if mode == 2 && (h == nil || !h.hosting) { // a finished session, still on the relay
			if r := s.relays[id]; id != 0 && r != nil && r.build == c.build && r.variant == c.variant {
				if r.priv && !s.pinOK(c, from, seq, typ, id, r.pin, pin, nil, now) {
					return
				}
				s.sendRelay(c, seq, r)
				return
			}
		}
		switch {
		case h == nil || !h.hosting || (mode != 1 && mode != 2):
			s.sendErr(from, seq, eNoSession, typ)
			return
		case h == c:
			s.sendErr(from, seq, eSelf, typ)
			return
		case h.build != c.build || h.variant != c.variant: // rollback.441: one DOA3.exe runs 3.1 and 3++
			s.sendErr(from, seq, eBuild, typ)
			return
		case mode == 1 && h.kicked[c.key]:
			s.sendErr(from, seq, eKicked, typ)
			return
		case mode == 1 && h.state != 1:
			s.sendErr(from, seq, eBusy, typ)
			return
		case mode == 2 && h.state != 2:
			s.sendErr(from, seq, eNoMatch, typ)
			return
		}
		if h.flags&flagPrivate != 0 && (mode == 1 || h.flags&flagOpenWatch == 0) && !s.pinOK(c, from, seq, typ, h.id, h.pin, pin, h, now) {
			return
		}
		if mode == 2 { // watching: from the relay when the host uploads (also once the match ended)
			if r := s.relays[h.id]; r != nil {
				log.Printf("%s (%08X) watches %s (%08X) from the relay", c.name, c.key, h.name, h.key)
				s.sendRelay(c, seq, r)
				return
			}
		}
		log.Printf("%s (%08X) %s %s (%08X)", c.name, c.key, map[byte]string{1: "joins", 2: "watches"}[mode], h.name, h.key)
		s.send(c.addr, tIntro, seq, intro(mode, 1, h, h.token))
		s.send(h.addr, tIntro, 0, intro(mode, 0, c, 0))
	}
}

// mode u8, role u8 (0: you host, 1: you go to them), key u32, name[24],
// public ip[4], port u16, lan ip[4], lan port u16, their id u32, token u32
// (the host's session secret, to the game going to it; else 0)
func intro(mode, role uint8, other *client, token uint32) []byte {
	b := make([]byte, 2+4+nameLen+6+6+4+4)
	b[0], b[1] = mode, role
	binary.LittleEndian.PutUint32(b[2:], other.key)
	putName(b[6:], other.name)
	o := 6 + nameLen
	copy(b[o:o+4], other.addr.IP.To4())
	binary.LittleEndian.PutUint16(b[o+4:], uint16(other.addr.Port))
	copy(b[o+6:o+10], other.lanIP[:])
	binary.LittleEndian.PutUint16(b[o+10:], other.lanPort)
	binary.LittleEndian.PutUint32(b[o+12:], other.id)
	binary.LittleEndian.PutUint32(b[o+16:], token)
	return b
}

// pinOK checks a private session's PIN with the waits; false: answered already.
func (s *server) pinOK(c *client, from *net.UDPAddr, seq uint16, typ uint8, id uint32, want, pin uint16, h *client, now time.Time) bool {
	key := fmt.Sprintf("%s|%d", from.IP.String(), id)
	t := s.tries[key]
	if t == nil {
		t = &pinTries{}
		s.tries[key] = t
	}
	t.last = now
	if now.Before(t.until) {
		s.sendErrArg(from, seq, eWait, typ, uint16(t.until.Sub(now).Seconds()+0.999))
		return false
	}
	if pin == noPIN {
		s.sendErr(from, seq, ePINNeeded, typ)
		return false
	}
	if pin != want {
		t.fails++
		if h != nil {
			h.wrongPINs++
			n := make([]byte, 2)
			binary.LittleEndian.PutUint16(n, h.wrongPINs)
			s.send(h.addr, tNotice, 0, n)
		}
		log.Printf("%s (%08X): wrong PIN for room %d (%d from %s)", c.name, c.key, id, t.fails, from.IP)
		if t.fails >= pinFree {
			w := pinWaits[min(t.fails-pinFree, len(pinWaits)-1)]
			t.until = now.Add(w)
			s.sendErrArg(from, seq, eWait, typ, uint16(w.Seconds()))
		} else {
			s.sendErrArg(from, seq, eWrongPIN, typ, uint16(pinFree-t.fails))
		}
		return false
	}
	delete(s.tries, key)
	return true
}

// RELAY: relay id u32, total u32, ended u8
func (s *server) sendRelay(c *client, seq uint16, r *relay) {
	b := make([]byte, 9)
	binary.LittleEndian.PutUint32(b, r.id)
	binary.LittleEndian.PutUint32(b[4:], r.total())
	if r.ended {
		b[8] = 1
	}
	s.send(c.addr, tRelay, seq, b)
}

// relay packets; true when handled
func (s *server) handleRelay(typ uint8, seq uint16, body []byte, from *net.UDPAddr, c *client, now time.Time) bool {
	switch typ {
	case tRHead, tUpload:
		// RHEAD: header (up to 128 bytes; rollback.251, was 64). UPLOAD: first u32, n u16, ended u8, then n pairs.
		if c == nil || !c.hosting || c.state != 2 {
			return true
		}
		r := s.relays[c.id]
		if r == nil {
			if len(s.relays) >= maxRelays {
				return true
			}
			r = &relay{id: c.id, build: c.build, variant: c.variant, hostKey: c.key, hostName: c.name, created: now,
				watchers: map[string]time.Time{}}
			s.relays[c.id] = r
			log.Printf("relay %d: %s (%08X) uploads", r.id, c.name, c.key)
		}
		if r.ended && typ == tUpload {
			return true
		}
		r.hostAddr, r.hostName, r.priv, r.flags, r.pin, r.lastUp = from.String(), c.name, c.flags&flagPrivate != 0 && c.flags&flagOpenWatch == 0, c.flags, c.pin, now
		if typ == tRHead {
			if len(body) > 0 && len(body) <= 128 {
				r.head = append([]byte(nil), body...)
			}
			return true
		}
		if len(body) < 7 {
			return true
		}
		first := binary.LittleEndian.Uint32(body)
		n := int(binary.LittleEndian.Uint16(body[4:]))
		ended := body[6] != 0
		if n > relayPer || len(body) < 7+n*pairLen {
			return true
		}
		have := r.total()
		if first <= have && first+uint32(n) > have && int(have)+n <= relayMax && s.stored+n*pairLen <= relayBytes {
			skip := int(have - first)
			add := body[7+skip*pairLen : 7+n*pairLen]
			r.pairs = append(r.pairs, add...)
			s.stored += len(add)
		}
		if ended && first+uint32(n) <= r.total() {
			r.ended, r.endedAt = true, now
			log.Printf("relay %d (%s): the session ended; %d pairs", r.id, r.hostName, r.total())
		}
		a := make([]byte, 4)
		binary.LittleEndian.PutUint32(a, r.total())
		s.send(from, tUpAck, seq, a)
		return true

	case tRGet:
		// relay id u32, have u32 -> RHEAD (until it has pairs), then up to 16 RDATA
		if len(body) < 8 {
			return true
		}
		r := s.relays[binary.LittleEndian.Uint32(body)]
		if r == nil {
			s.sendErr(from, seq, eNoSession, typ)
			return true
		}
		have := binary.LittleEndian.Uint32(body[4:])
		key := from.String()
		if _, ok := r.watchers[key]; !ok && len(r.watchers) >= 1000 {
			s.sendErr(from, seq, eFull, typ)
			return true
		}
		r.watchers[key] = now
		r.lastWatch = now
		if r.head != nil && have == 0 {
			s.send(from, tRHeadR, seq, r.head)
		}
		total := r.total()
		if have > total {
			have = total
		}
		sent := 0
		for sent < relayBurst && (have < total || sent == 0) {
			n := min(uint32(relayPer), total-have)
			// first u32, total u32, n u16, ended u8, pad u8, pairs
			b := make([]byte, 12+int(n)*pairLen)
			binary.LittleEndian.PutUint32(b, have)
			binary.LittleEndian.PutUint32(b[4:], total)
			binary.LittleEndian.PutUint16(b[8:], uint16(n))
			if r.ended {
				b[10] = 1
			}
			copy(b[12:], r.pairs[int(have)*pairLen:int(have+n)*pairLen])
			s.send(from, tRData, seq, b)
			have += n
			sent++
		}
		return true
	}
	return false
}

// asyncWriter hands log lines to a goroutine; when it falls behind (a
// console that stopped reading), lines are dropped rather than the server
// stopping.
type asyncWriter struct{ ch chan []byte }

func newAsyncWriter(w interface{ Write([]byte) (int, error) }) *asyncWriter {
	a := &asyncWriter{ch: make(chan []byte, 1024)}
	go func() {
		for b := range a.ch {
			w.Write(b)
		}
	}()
	return a
}

func (a *asyncWriter) Write(p []byte) (int, error) {
	b := append([]byte(nil), p...)
	select {
	case a.ch <- b:
	default:
	}
	return len(p), nil
}
