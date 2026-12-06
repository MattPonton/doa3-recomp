//go:build windows

package main

import "syscall"

// A click in a Windows console window starts a text selection (QuickEdit),
// and while it lasts every write to the console blocks: the server stopped
// answering until a key was pressed (Matt, rollback.225). QuickEdit is turned
// off for this window, and the log is written from its own goroutine anyway.
func init() {
	k := syscall.NewLazyDLL("kernel32.dll")
	getStd, getMode, setMode := k.NewProc("GetStdHandle"), k.NewProc("GetConsoleMode"), k.NewProc("SetConsoleMode")
	const stdInput = ^uintptr(10 - 1) // STD_INPUT_HANDLE (-10)
	const quickEdit, extended = 0x0040, 0x0080
	h, _, _ := getStd.Call(stdInput)
	var mode uint32
	if r, _, _ := getMode.Call(h, uintptr(unsafePointer(&mode))); r == 0 {
		return
	}
	setMode.Call(h, uintptr((mode&^quickEdit)|extended))
}
