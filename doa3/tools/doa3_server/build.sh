#!/bin/sh
# Builds doa3_server.exe (Windows, with its file details) and doa3_server (this machine).
# Needs Go; the details need llvm-rc and llvm-cvtres (else the .syso in the repo is used).
set -e
cd "$(dirname "$0")"
if command -v llvm-rc >/dev/null && command -v llvm-cvtres >/dev/null; then
    llvm-rc -fo versioninfo.res versioninfo.rc
    llvm-cvtres /machine:x64 /out:rsrc_windows_amd64.syso versioninfo.res
    rm -f versioninfo.res
fi
GOOS=windows GOARCH=amd64 go build -trimpath -ldflags "-s -w" -o doa3_server.exe .
go build -trimpath -o doa3_server .
