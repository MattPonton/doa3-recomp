package main

// 3.5.0: settings that can change while the server runs. doa3_server.ini
// (next to the executable, or -config) is read at start and again whenever
// it changes (checked every few seconds): no rebuild or restart. A missing
// file is written with the defaults; a bad line is logged and the setting
// keeps its value.

import (
	"bufio"
	"fmt"
	"log"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

const configCheck = 5 * time.Second // how often the file's time and size are looked at

type config struct {
	announceGap time.Duration // a player key's rooms told to the other games at most this often (0: every one)
}

func defaultConfig() config {
	return config{announceGap: 30 * time.Second}
}

const defaultConfigText = `# doa3_server settings. Saved changes apply within a few seconds, without a
# restart. Lines are "name = value"; "#" or ";" starts a comment.

# How often one player's new public rooms may be told to the games that
# want new room notices, in seconds (0: every room).
announce_gap_seconds = 30
`

type configFile struct {
	path    string
	modTime time.Time
	size    int64
	checked time.Time
}

func configPath(flagPath string) string {
	if flagPath != "" {
		return flagPath
	}
	if exe, err := os.Executable(); err == nil {
		return filepath.Join(filepath.Dir(exe), "doa3_server.ini")
	}
	return "doa3_server.ini"
}

// load reads the file into cfg (starting from cfg's values, so a missing or
// bad setting keeps what it had).
func (f *configFile) load(cfg config) config {
	file, err := os.Open(f.path)
	if err != nil {
		log.Printf("config: cannot read %s: %v (settings unchanged)", f.path, err)
		return cfg
	}
	defer file.Close()
	sc := bufio.NewScanner(file)
	for n := 1; sc.Scan(); n++ {
		line := sc.Text()
		if i := strings.IndexAny(line, "#;"); i >= 0 {
			line = line[:i]
		}
		line = strings.TrimSpace(line)
		if line == "" {
			continue
		}
		name, value, ok := strings.Cut(line, "=")
		if !ok {
			log.Printf("config: line %d: expected name = value", n)
			continue
		}
		name, value = strings.ToLower(strings.TrimSpace(name)), strings.TrimSpace(value)
		switch name {
		case "announce_gap_seconds":
			v, err := strconv.Atoi(value)
			if err != nil || v < 0 || v > 86400 {
				log.Printf("config: line %d: announce_gap_seconds must be 0 to 86400 seconds", n)
				continue
			}
			cfg.announceGap = time.Duration(v) * time.Second
		default:
			log.Printf("config: line %d: unknown setting %q", n, name)
		}
	}
	return cfg
}

// start: the file's settings, writing it with the defaults if it is missing
func (f *configFile) start(now time.Time) config {
	cfg := defaultConfig()
	if _, err := os.Stat(f.path); os.IsNotExist(err) {
		if err := os.WriteFile(f.path, []byte(strings.ReplaceAll(defaultConfigText, "\n", "\r\n")), 0o644); err != nil {
			log.Printf("config: cannot write %s: %v (using the defaults)", f.path, err)
		} else {
			log.Printf("config: wrote %s with the defaults", f.path)
		}
	}
	if st, err := os.Stat(f.path); err == nil {
		f.modTime, f.size = st.ModTime(), st.Size()
		cfg = f.load(cfg)
	}
	f.checked = now
	log.Printf("config: %s", cfg)
	return cfg
}

// poll: the settings again if the file changed since the last look
func (f *configFile) poll(cfg config, now time.Time) (config, bool) {
	if now.Sub(f.checked) < configCheck {
		return cfg, false
	}
	f.checked = now
	st, err := os.Stat(f.path)
	if err != nil || (st.ModTime().Equal(f.modTime) && st.Size() == f.size) {
		return cfg, false
	}
	f.modTime, f.size = st.ModTime(), st.Size()
	next := f.load(cfg)
	if next == cfg {
		return cfg, false
	}
	log.Printf("config: changed: %s", next)
	return next, true
}

func (c config) String() string {
	return fmt.Sprintf("announce_gap_seconds = %d", int(c.announceGap/time.Second))
}
