# doa3_server

The DOA3 recomp's online server: the lobby (rooms, room codes, PINs, the
introductions between games) and the spectator relay. One small program, no
database, no installation. Its version is in `doa3_server.exe -version`, the
first log line, and the file's Properties > Details. See PROTOCOL.md for the messages.

## Build

    ./build.sh                                                        # doa3_server.exe (with its file details) and doa3_server
    go build -trimpath -ldflags "-s -w" -o doa3_server.exe .          # on Windows (the details from the .syso)

A new version: change Version in main.go and the numbers in versioninfo.rc,
then build.sh (it remakes rsrc_windows_amd64.syso with llvm-rc and llvm-cvtres).

## Run

    doa3_server.exe -port 3030

It logs to the console (hosts, joins, a stats line every 10 minutes).

Settings are in `doa3_server.ini` next to the executable (or `-config <file>`),
written with the defaults on the first start. Saved changes apply within
5 seconds, without a restart; the log says what changed.

    announce_gap_seconds = 30   # one player's new public rooms told to the other games at most this often (0: every room)

### Windows server setup

1. Allow the port (administrator Command Prompt):

       netsh advfirewall firewall add rule name="DOA3 Server" dir=in action=allow protocol=UDP localport=3030

   and in the VPS provider's firewall panel, if it has one.
2. Put `doa3_server.exe` in a folder of its own, e.g. `C:\doa3_server\`.
3. To start it with Windows and restart it if it stops, use NSSM
   (https://nssm.cc, free; put nssm.exe in the same folder):

       cd C:\doa3_server
       nssm install DOA3Server C:\doa3_server\doa3_server.exe -port 3030
       nssm set DOA3Server AppStdout C:\doa3_server\server.log
       nssm set DOA3Server AppStderr C:\doa3_server\server.log
       nssm set DOA3Server AppRotateFiles 1
       nssm set DOA3Server AppRotateBytes 1048576
       nssm start DOA3Server

   `nssm stop DOA3Server` / `nssm restart DOA3Server` / `nssm remove DOA3Server confirm`.
   To update: stop, replace the .exe, start.
