//go:build windows

package fsutil

import (
	"fmt"
	"os"
	"path/filepath"
	"syscall"
	"time"
	"unsafe"
)

var (
	shell32          = syscall.NewLazyDLL("shell32.dll")
	procSHFileOpW    = shell32.NewProc("SHFileOperationW")
	kernel32         = syscall.NewLazyDLL("kernel32.dll")
	procSetFileTime  = kernel32.NewProc("SetFileTime")
	procGetFileAttrW = kernel32.NewProc("GetFileAttributesW")
)

type shFileOpStruct struct {
	hwnd                  uintptr
	wFunc                 uint32
	pFrom                 *uint16
	pTo                   *uint16
	fFlags                uint16
	fAnyOperationsAborted int32
	hNameMappings         uintptr
	lpszProgressTitle     *uint16
}

const (
	foDelete          = 0x0003
	fofSilent         = 0x0004
	fofNoConfirmation = 0x0010
	fofAllowUndo      = 0x0040
	fofNoErrorUI      = 0x0400
)

// MoveToTrash sends a file to the Recycle Bin.
func MoveToTrash(path string) error {
	abs, err := filepath.Abs(path)
	if err != nil {
		return err
	}
	// pFrom must be double-NUL terminated.
	u, err := syscall.UTF16FromString(abs)
	if err != nil {
		return err
	}
	u = append(u, 0)
	op := shFileOpStruct{
		wFunc:  foDelete,
		pFrom:  &u[0],
		fFlags: fofAllowUndo | fofNoConfirmation | fofSilent | fofNoErrorUI,
	}
	r, _, _ := procSHFileOpW.Call(uintptr(unsafe.Pointer(&op)))
	if r != 0 || op.fAnyOperationsAborted != 0 {
		return fmt.Errorf("SHFileOperation failed (0x%x)", r)
	}
	return nil
}

func accessTime(fi os.FileInfo) time.Time {
	if d, ok := fi.Sys().(*syscall.Win32FileAttributeData); ok {
		return time.Unix(0, d.LastAccessTime.Nanoseconds())
	}
	return fi.ModTime()
}

func setBirthTime(path string, from os.FileInfo) {
	d, ok := from.Sys().(*syscall.Win32FileAttributeData)
	if !ok {
		return
	}
	p, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return
	}
	h, err := syscall.CreateFile(p, syscall.FILE_WRITE_ATTRIBUTES, syscall.FILE_SHARE_READ|syscall.FILE_SHARE_WRITE,
		nil, syscall.OPEN_EXISTING, syscall.FILE_FLAG_BACKUP_SEMANTICS, 0)
	if err != nil {
		return
	}
	defer syscall.CloseHandle(h)
	ct := d.CreationTime
	procSetFileTime.Call(uintptr(h), uintptr(unsafe.Pointer(&ct)), 0, 0)
}

func isHiddenAttr(path string) bool {
	p, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return false
	}
	r, _, _ := procGetFileAttrW.Call(uintptr(unsafe.Pointer(p)))
	const invalid = 0xFFFFFFFF
	return uint32(r) != invalid && uint32(r)&(syscall.FILE_ATTRIBUTE_HIDDEN|syscall.FILE_ATTRIBUTE_SYSTEM) != 0
}
