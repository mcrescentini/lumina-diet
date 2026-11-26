//go:build darwin

package fsutil

/*
#cgo CFLAGS: -x objective-c -fobjc-arc
#cgo LDFLAGS: -framework Foundation
#import <Foundation/Foundation.h>
#include <stdlib.h>

static int dl_trash(const char* path, char* err, int errlen) {
  @autoreleasepool {
    NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
    NSError* e = nil;
    BOOL ok = [[NSFileManager defaultManager] trashItemAtURL:url resultingItemURL:nil error:&e];
    if (!ok && e) {
      strlcpy(err, [[e localizedDescription] UTF8String], errlen);
    }
    return ok ? 0 : -1;
  }
}

static int dl_set_birth(const char* path, double unix_seconds) {
  @autoreleasepool {
    NSDate* d = [NSDate dateWithTimeIntervalSince1970:unix_seconds];
    NSError* e = nil;
    BOOL ok = [[NSFileManager defaultManager]
        setAttributes:@{NSFileCreationDate : d}
         ofItemAtPath:[NSString stringWithUTF8String:path]
                error:&e];
    return ok ? 0 : -1;
  }
}
*/
import "C"

import (
	"errors"
	"os"
	"syscall"
	"time"
	"unsafe"
)

// MoveToTrash moves a file to the macOS Trash (recoverable).
func MoveToTrash(path string) error {
	cs := C.CString(path)
	defer C.free(unsafe.Pointer(cs))
	var buf [512]C.char
	if C.dl_trash(cs, &buf[0], C.int(len(buf))) != 0 {
		return errors.New(C.GoString(&buf[0]))
	}
	return nil
}

func accessTime(fi os.FileInfo) time.Time {
	if st, ok := fi.Sys().(*syscall.Stat_t); ok {
		return time.Unix(st.Atimespec.Sec, st.Atimespec.Nsec)
	}
	return fi.ModTime()
}

func setBirthTime(path string, from os.FileInfo) {
	if st, ok := from.Sys().(*syscall.Stat_t); ok {
		cs := C.CString(path)
		defer C.free(unsafe.Pointer(cs))
		t := float64(st.Birthtimespec.Sec) + float64(st.Birthtimespec.Nsec)/1e9
		C.dl_set_birth(cs, C.double(t))
	}
}

func isHiddenAttr(string) bool { return false }
