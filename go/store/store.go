// Package store persists processing history and statistics (bbolt, pure Go).
package store

import (
	"encoding/binary"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"sync"
	"time"

	bolt "go.etcd.io/bbolt"
)

var (
	bucketFiles = []byte("files")
	bucketStats = []byte("stats")
	bucketLog   = []byte("log")
)

// FileState is what we remember about a processed (or skipped) file.
type FileState struct {
	Size      int64     `json:"size"`
	ModTime   time.Time `json:"mtime"`
	Status    int       `json:"status"`
	Skip      int       `json:"skip"`
	Level     int       `json:"level"`
	Processed time.Time `json:"processed"`
}

// Stats are cumulative counters.
type Stats struct {
	Files    int64 `json:"files"`
	Skipped  int64 `json:"skipped"`
	Failed   int64 `json:"failed"`
	BytesIn  int64 `json:"bytesIn"`
	BytesOut int64 `json:"bytesOut"`
}

// Saved returns the bytes saved.
func (s Stats) Saved() int64 { return s.BytesIn - s.BytesOut }

// LogEntry is one history line (kept as a bounded ring).
type LogEntry struct {
	Time     time.Time `json:"time"`
	Source   string    `json:"source"` // "app", "cli", automation ID
	Path     string    `json:"path"`
	Dst      string    `json:"dst,omitempty"`
	Status   int       `json:"status"`
	Skip     int       `json:"skip"`
	BytesIn  int64     `json:"bytesIn"`
	BytesOut int64     `json:"bytesOut"`
	Message  string    `json:"message,omitempty"`
}

const maxLog = 5000

// Store wraps a bbolt database.
type Store struct {
	db *bolt.DB
	mu sync.Mutex
}

// Open opens (or creates) the database at path. A short timeout avoids blocking
// forever when another process (app vs agent) holds the lock.
func Open(path string) (*Store, error) {
	if err := os.MkdirAll(filepath.Dir(path), 0o700); err != nil {
		return nil, err
	}
	db, err := bolt.Open(path, 0o600, &bolt.Options{Timeout: 2 * time.Second})
	if err != nil {
		return nil, err
	}
	err = db.Update(func(tx *bolt.Tx) error {
		for _, b := range [][]byte{bucketFiles, bucketStats, bucketLog} {
			if _, err := tx.CreateBucketIfNotExists(b); err != nil {
				return err
			}
		}
		return nil
	})
	if err != nil {
		db.Close()
		return nil, err
	}
	return &Store{db: db}, nil
}

// Close closes the database.
func (s *Store) Close() error {
	if s == nil || s.db == nil {
		return nil
	}
	return s.db.Close()
}

// Get returns the remembered state of a path.
func (s *Store) Get(path string) (FileState, bool) {
	var st FileState
	found := false
	if s == nil {
		return st, false
	}
	_ = s.db.View(func(tx *bolt.Tx) error {
		v := tx.Bucket(bucketFiles).Get([]byte(path))
		if v != nil && json.Unmarshal(v, &st) == nil {
			found = true
		}
		return nil
	})
	return st, found
}

// Unchanged reports whether the file still matches the remembered size/mtime.
func (s *Store) Unchanged(path string, fi os.FileInfo) bool {
	st, ok := s.Get(path)
	return ok && st.Size == fi.Size() && st.ModTime.Equal(fi.ModTime())
}

// Record stores the outcome for a path, updates stats and appends to the log.
func (s *Store) Record(path string, fi os.FileInfo, e LogEntry, level int) error {
	if s == nil {
		return nil
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.db.Update(func(tx *bolt.Tx) error {
		if fi != nil {
			st := FileState{Size: fi.Size(), ModTime: fi.ModTime(), Status: e.Status, Skip: e.Skip,
				Level: level, Processed: time.Now()}
			b, _ := json.Marshal(st)
			if err := tx.Bucket(bucketFiles).Put([]byte(path), b); err != nil {
				return err
			}
		}
		// Totals and per-day stats.
		for _, key := range []string{"total", "day:" + time.Now().Format("2006-01-02")} {
			var cur Stats
			if v := tx.Bucket(bucketStats).Get([]byte(key)); v != nil {
				_ = json.Unmarshal(v, &cur)
			}
			switch {
			case e.Status == 0:
				cur.Files++
				cur.BytesIn += e.BytesIn
				cur.BytesOut += e.BytesOut
			case e.Status == 1:
				cur.Skipped++
			default:
				cur.Failed++
			}
			b, _ := json.Marshal(cur)
			if err := tx.Bucket(bucketStats).Put([]byte(key), b); err != nil {
				return err
			}
		}
		// Bounded log.
		lb := tx.Bucket(bucketLog)
		seq, _ := lb.NextSequence()
		var k [8]byte
		binary.BigEndian.PutUint64(k[:], seq)
		if e.Time.IsZero() {
			e.Time = time.Now()
		}
		b, _ := json.Marshal(e)
		if err := lb.Put(k[:], b); err != nil {
			return err
		}
		if seq > maxLog {
			binary.BigEndian.PutUint64(k[:], seq-maxLog)
			_ = lb.Delete(k[:])
		}
		return nil
	})
}

// Totals returns cumulative statistics.
func (s *Store) Totals() Stats { return s.stats("total") }

// Day returns statistics for one day ("2006-01-02").
func (s *Store) Day(day string) Stats { return s.stats("day:" + day) }

func (s *Store) stats(key string) Stats {
	var st Stats
	if s == nil {
		return st
	}
	_ = s.db.View(func(tx *bolt.Tx) error {
		if v := tx.Bucket(bucketStats).Get([]byte(key)); v != nil {
			_ = json.Unmarshal(v, &st)
		}
		return nil
	})
	return st
}

// Recent returns up to n most recent log entries, newest first. If source is not
// empty only entries from that source are returned.
func (s *Store) Recent(n int, source string) []LogEntry {
	var out []LogEntry
	if s == nil {
		return out
	}
	_ = s.db.View(func(tx *bolt.Tx) error {
		c := tx.Bucket(bucketLog).Cursor()
		for k, v := c.Last(); k != nil && len(out) < n; k, v = c.Prev() {
			var e LogEntry
			if json.Unmarshal(v, &e) == nil && (source == "" || e.Source == source) {
				out = append(out, e)
			}
		}
		return nil
	})
	return out
}

// ErrLocked is returned when the database is held by another process.
var ErrLocked = errors.New("state database is in use by another process")
