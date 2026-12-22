# Using RaidenOS

This guide assumes the system is already running. If it isn't, start with [Build and run](../README.md#build-and-run).

- [The prompt](#the-prompt)
- [Permissions](#permissions)
- [Files](#files)
- [RaidenScript](#raidenscript)
- [Windows and apps](#windows-and-apps)
- [Network](#network)
- [Security tools](#security-tools)
- [Connecting a board](#connecting-a-board)
- [AirBlade: pairing a phone](#airblade-pairing-a-phone)
- [Start options](#start-options)

## The prompt

`raiden>` is the normal prompt and `raiden#` means a root session is open. You can type in the QEMU window or in the PowerShell window that started it. The keyboard layout in the QEMU window is Turkish Q.

Tab completes commands, permissions and paths. The up arrow brings back earlier commands, and Ctrl+C stops the program in front.

Commands and messages are Turkish. These words come up most:

| Word | Meaning |
|---|---|
| `yardim` | help |
| `calistir` | run a program |
| `kullanim` | usage |
| `izin yok` | no permission |
| `bitti` | finished |
| `oldur` | kill |
| `bekle` | wait |
| `saat` | clock |
| `cik` | exit |
| `denetim` | audit |

Everyday system commands:

| Command | What it does |
|---|---|
| `ps` | lists processes |
| `oldur <id or name>` | kills a process |
| `programlar` | lists every program and tool |
| `saat` | shows the date and time |
| `pencere` | lists windows, and can move, minimise or close them |
| `root` / `cik` | opens and closes a root session |

A line that is not a command but looks like RaidenScript, such as `1 + 2` or `x = 5`, opens the REPL.

## Permissions

A program starts with no permissions beyond reading files, printing and reading its own input. You add the others by name, in front of the program:

```
raiden# calistir +ekran +yaz gezgin /disk
raiden# rs +tara /disk/scan.rai
raiden# +yaz mkdir /veri/notes
```

| Permission | Lets a program |
|---|---|
| `+yaz` | write, rename and delete files |
| `+ag` | connect to other machines and send pings |
| `+dinle` | accept incoming connections |
| `+tara` | scan ports on the local network |
| `+yakala` | capture this machine's network packets |
| `+ekran` | open windows and receive mouse and keyboard input |
| `+kart` | talk to the board on the second serial port |
| `+sina` | run other programs with test input (fuzzing) |
| `+denetim` | read the audit log |
| `+oldur` | kill other processes |
| `+oturum` | open and close the root session |

Only a root session can hand out permissions. Without one you get `izin vermek root ister: once root yazin` ("granting permissions needs root: type `root` first"). Some built-in commands, such as `ping`, `oldur` and `pencere`, get the one permission they need without root.

Root itself adds nothing to a program. `rs script.rai` has the same rights at `raiden#` as at `raiden>`.

The default root password is `raiden`. To change it, set an environment variable and rebuild:

```powershell
$env:RAIDEN_ROOT_PAROLA = "your password"
./run.ps1
```

Only a salted hash goes into the image. Set the variable permanently if you want later builds to use the same password.

## Files

| Path | Contents |
|---|---|
| `/bin` | tools written in RaidenScript, read-only |
| `/prog` | compiled programs, read-only |
| `/betik` | example and test scripts, read-only |
| `/veri` | scratch space in RAM, empty after a restart |
| `/disk` | the FAT32 disk, which keeps its contents |

Paths are always absolute. There is no current directory and no `..`.

| Command | What it does |
|---|---|
| `ls <path>` | lists a directory |
| `cat <path>` | prints a file |
| `hexdump <path> [max]` | prints bytes in hex |
| `+yaz yaz <path> <text>` | writes a short text file |
| `+yaz duzenle <path>` | opens the line editor; `?` lists its commands |
| `+yaz mkdir <path>`, `+yaz rm <path>` | creates a directory, deletes a file or empty directory |
| `sha256 <path>` | prints the checksum |
| `strings <path> [min]` | finds readable text in a binary |
| `entropi <path>` | measures entropy; high values suggest compressed or encrypted data |
| `elf <path> [bolum\|sembol]` | shows segments, sections or symbols |

## RaidenScript

`rs` opens the REPL, `rs file.rai` runs a file, and `rs -h file.rai` starts the debugger. The language itself is described in the [RaidenScript README](https://github.com/RaidenTechnology/raidenscript#4-language-guide), and `/betik` has sixteen numbered examples to start from.

A quick way to write and run a script inside the system:

```
raiden# +yaz duzenle /disk/hello.rai
/disk/hello.rai: yeni dosya; yardim icin ?
: e
print("hello from disk")
.
: k
1 satir yazildi
: c
raiden# rs /disk/hello.rai
hello from disk
```

`e` inserts lines until a single dot, `k` saves and `c` quits.

RaidenOS adds four modules to the language:

| Module | Functions | Permission |
|---|---|---|
| `sys` | `saat`, `uyu`, `kimlik`, `yetenek`, `argc`, `arg`, `yaz`, `satir`, `cik`, `sina` | `+sina` for `sina` |
| `fs` | `oku`, `yaz`, `yaz_ikili`, `ekle`, `sil`, `dizin`, `listele`, `onaltilik`, `cdizge`, `dizgeler`, `frekans`, `boy`, `mevcut`, `dizin_mi` | `+yaz` to change anything |
| `ag` | `bagla`, `gonder`, `oku`, `kapat`, `tara`, `udp_ac`, `udp_gonder`, `udp_oku`, `udp_kapat`, `yakala_ac`, `yakala_oku`, `yakala_kapat`, `bilgi` | `+ag`; `+tara` for `tara`; `+yakala` for the `yakala_` functions |
| `kripto` | `sha256`, `sha256_dosya`, `rastgele`, `rastgele_kaynak` | none |

Load one with `include ag`. When the kernel refuses a call, the script gets an ordinary error it can catch, and `e.message` says which permission was missing. Calling a function with the wrong arguments usually gives an error that shows its usage, which is the quickest way to look one up. The tools in `/bin` are also good examples.

Lists cannot cross between the system and a script yet, so functions that return several values give you one comma-separated string.

In the debugger, `a` steps into, `u` steps over, `c` steps out and `d` continues. `k 12` sets a breakpoint on line 12, `s 12` removes it, `g` prints variables and `b` stops the program.

## Windows and apps

Drag a window by its title bar. The buttons on the right minimise, maximise and close it, and the taskbar brings a window back. Programs need `+ekran` to open one.

**File explorer.** `calistir +ekran +yaz gezgin /disk`, or click the "Gezgin" icon once to select it and again to open it. It opens read-only unless a root session is active at that moment.

| Key | Action |
|---|---|
| Enter | open |
| Space | preview |
| Backspace | parent directory |
| `c`, `x`, `v` | copy, cut, paste |
| `r` | rename |
| `n` | new folder |
| `/` | search as you type |
| `s`, `S` | change the sort order, reverse it |
| Shift+arrows, Ctrl+Space, Ctrl+A | select several, one more, all |
| Delete, then `e` | delete, confirm |

**RaidenIDE.** `calistir +ekran +yaz raidenide /disk/hello.rai`, or open a code file in the explorer.

| Key | Action |
|---|---|
| Ctrl+S | save |
| Ctrl+R | save and run a RaidenScript file |
| Ctrl+E | go to the next hint |
| F9 | set or clear a breakpoint |
| F5 | start debugging, or continue |
| F10, F11, Shift+F11 | step over, into, out |
| Esc | stop the running program, close the output, or quit |

Programs started from RaidenIDE get no permissions, so a script that writes files has to be run from the shell.

## Network

The system gets its address from DHCP. In QEMU, `10.0.2.2` is your own PC.

| Command | What it does |
|---|---|
| `ag` | shows the address, gateway, DNS server and counters |
| `ping <ip> [count]` | pings a machine |
| `+ag dns <name> [server] [port]` | looks up a name |
| `+ag http <ip> <port> [path]` | fetches a page over plain HTTP |
| `+ag baglan <ip> <port> [text]` | opens a TCP connection and prints the reply |
| `+tara tara <ip> [first-last]` | scans up to 1024 ports, on the local network only |
| `+yakala paket [count] [x]` | decodes this machine's own packets |

For HTTPS, use `calistir +ag https [-p <fingerprint>] [-a <name>] <ip> <port> [path]`. RaidenOS has no list of trusted certificate authorities, so you decide which server to trust: the first attempt prints the certificate's fingerprint and stops, and you pass that value with `-p` once you have checked it.

Only scan machines you own or have permission to test.

## Security tools

These need a root session.

- `scarletquartz <path>` reads files and reports known weaknesses, such as a private key left in a file or a program segment that is both writable and executable. It never changes anything.
- `+sina scarletquartz --sina <path> [tries]` also runs the scripts and programs it finds, without permissions, on generated input. It reports crashes and hangs together with the input that caused them.
- `denetim` prints the audit log: logins, wrong passwords, refused permissions and crashes. A copy is kept in `/disk/denetim.kayit`.
- `+denetim midas <path>` checks that the saved log is intact and looks for suspicious activity involving that path.

A clean result means none of the known patterns matched. It does not prove that a file is safe.

## Connecting a board

Plug in the board, find its port in Device Manager and pass it to `run.ps1`:

```powershell
./run.ps1 -Kart COM3
```

| Command | What it does |
|---|---|
| `kart` | shows the counters for the port |
| `calistir +kart kart sor <text>` | sends a line and waits for the answer |
| `calistir +kart kart dinle [ms]` | prints what the board sends |
| `calistir -o +kart kart sohbet` | opens a two-way conversation |
| `calistir +kart +ekran cizici` | plots lines such as `temp:23.5 hum:40` |
| `calistir +kart +ekran mantik` | draws hex samples as up to eight digital channels |

In the plotter, Space pauses and Esc closes the window. Only one program can use the board at a time.

`devre` does circuit arithmetic and needs no board. It understands values like `4k7`, `100n` and `20m`:

```
raiden> devre led 5 2 20m
led: R 150 ohm; E12 150 ohm ile 20 mA, direncte 60 mW (en az 1/8 W)
raiden> devre rc 1k 1u
rc: tau 1 ms, kesim frekansi 159.2 Hz, 5 tau 5 ms (%99.3 dolma)
```

Type `devre` alone to see its other calculations.

## AirBlade: pairing a phone

1. Start the system with `./run.ps1 -AirBlade`, which forwards port 8443 on your PC to RaidenOS. Windows Firewall may ask for permission.
2. In RaidenOS, type `root`, then `airblade`. The window shows a six-digit code and a certificate fingerprint.
3. On a phone on the same network, open `https://<your PC's address>:8443`. The browser warns about the certificate because RaidenOS signs it itself. Compare the fingerprint with the one in the window before you continue.
4. Enter the code.

You can then send files up to 8 MB to `/disk/airblade` and download what is there. One phone can be paired at a time.

A browser can't change phone settings, so there is a small Android app for that. Build it with `./tools/android-derle.ps1` and install it with `adb install build/android/airblade-yardimci.apk`. It can switch the torch, silent mode and Do Not Disturb, and each one has to be allowed on the phone first. There is no iOS app.

## Start options

`run.ps1` remembers the memory, disk, core and accelerator settings in `ayarlar.json`.

| Option | Default | Notes |
|---|---|---|
| `-Bellek 8G` | `4G` | RAM; Windows keeps at least 2 GB |
| `-Cekirdek 8` | `4` | cores, up to 8 |
| `-Disk 2G` | `256M` | grows the disk and keeps the files; it can't shrink |
| `-Hizlandirici tcg` | `otomatik` | `whpx` uses hardware virtualisation, `tcg` is software only |
| `-Cozunurluk 1920x1080` | fits your screen | the largest mode that fits this size |
| `-Kart COM3` | off | connects a board |
| `-AirBlade` | off | lets a phone on your network connect |
| `-Ayarlar` | | prints the settings and exits |

The disk image is `build/disk.img`. Copy it somewhere safe before you delete the `build` folder.
