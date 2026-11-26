// Package fsutil provides safe file replacement, trash and metadata helpers.
package fsutil

import (
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
	"time"
)

// TempPrefix marks Diet Lumina temporary files (ignored by watchers and scans).
const TempPrefix = ".dlumina-tmp-"

// IsTemp reports whether a path is one of our temporary files.
func IsTemp(path string) bool { return strings.HasPrefix(filepath.Base(path), TempPrefix) }

// WriteTemp writes data to a new temporary file in dir and fsyncs it.
func WriteTemp(dir string, data []byte, mode os.FileMode) (string, error) {
	f, err := os.CreateTemp(dir, TempPrefix+"*")
	if err != nil {
		return "", err
	}
	name := f.Name()
	ok := false
	defer func() {
		if !ok {
			f.Close()
			os.Remove(name)
		}
	}()
	if _, err := f.Write(data); err != nil {
		return "", err
	}
	if err := f.Sync(); err != nil {
		return "", err
	}
	if err := f.Close(); err != nil {
		return "", err
	}
	if mode != 0 {
		_ = os.Chmod(name, mode.Perm())
	}
	ok = true
	return name, nil
}

// CopyTimes copies access/modification times (and creation time where supported).
func CopyTimes(from os.FileInfo, to string) error {
	at := accessTime(from)
	if err := os.Chtimes(to, at, from.ModTime()); err != nil {
		return err
	}
	setBirthTime(to, from)
	return nil
}

// ConflictPolicy decides what happens when the destination exists.
type ConflictPolicy int

const (
	ConflictRename    ConflictPolicy = iota // add " (1)", " (2)"...
	ConflictOverwrite                       // replace (old file goes to trash)
	ConflictSkip                            // leave the existing file
)

// ErrExists is returned by ResolveConflict with ConflictSkip.
var ErrExists = errors.New("destination exists")

// ResolveConflict returns the path to write to according to the policy.
func ResolveConflict(dst string, p ConflictPolicy) (string, error) {
	if _, err := os.Lstat(dst); errors.Is(err, os.ErrNotExist) {
		return dst, nil
	}
	switch p {
	case ConflictOverwrite:
		return dst, nil
	case ConflictSkip:
		return "", ErrExists
	}
	ext := filepath.Ext(dst)
	base := strings.TrimSuffix(dst, ext)
	for i := 1; i < 10000; i++ {
		c := fmt.Sprintf("%s (%d)%s", base, i, ext)
		if _, err := os.Lstat(c); errors.Is(err, os.ErrNotExist) {
			return c, nil
		}
	}
	return "", ErrExists
}

// Commit moves tmp to dst. If dst exists it is first moved to the trash
// (or deleted when trash is false). Same-volume rename is atomic.
func Commit(tmp, dst string, trash bool) error {
	if _, err := os.Lstat(dst); err == nil {
		if trash {
			if err := MoveToTrash(dst); err != nil {
				return fmt.Errorf("trash %s: %w", dst, err)
			}
		}
	}
	if err := os.Rename(tmp, dst); err != nil {
		// Cross-device fallback.
		if err2 := copyFile(tmp, dst); err2 != nil {
			return err
		}
		os.Remove(tmp)
	}
	return nil
}

func copyFile(src, dst string) error {
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	if _, err := io.Copy(out, in); err != nil {
		out.Close()
		return err
	}
	if err := out.Sync(); err != nil {
		out.Close()
		return err
	}
	return out.Close()
}

// IsHidden reports dot-files and common OS metadata files.
func IsHidden(path string) bool {
	b := filepath.Base(path)
	return strings.HasPrefix(b, ".") || b == "Thumbs.db" || b == "desktop.ini" || isHiddenAttr(path)
}

var _ = time.Now
