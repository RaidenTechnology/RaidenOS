# RaidenOS

RaidenOS is an x86-64 operating system I am writing from scratch, starting with the UEFI bootloader. There is no Linux or BSD code underneath. Its native language is [RaidenScript](https://github.com/RaidenTechnology/RaidenScript), which I also wrote: you can type it straight at the prompt, and most of the file, network and security tools are RaidenScript files you can read and change.

![RaidenOS desktop with the RaidenIDE editor and a terminal running a script](docs/img/desktop.png)

It runs in QEMU. I have not booted it on a real machine yet, and I would not trust it with anything you care about.

## Why I am building it

On Windows or Linux, getting at a serial port, a raw packet or the segments of a binary means working through several layers first. I want those to be ordinary things to do from the system's own scripting language, without handing every script full access to the machine.

This script scans the ports of a computer on the local network:

```python
include ag

try:
    print(ag.tara("10.0.2.2", 18070, 18090))
catch e:
    print(e.message)
```

Run it with no permissions and the kernel refuses. Run it from a root session with `+tara` ("scan") and it works:

```
raiden# rs /disk/scan.rai
ag.tara: izin yok; rs +tara ile baslatin
raiden# rs +tara /disk/scan.rai
18081
```

The first answer means "no permission; start it with `rs +tara`". Being root did not help, because a program only gets the permissions you name when you start it.

## What works

- **Kernel:** preemptive multitasking on up to 8 cores, separate address spaces, and memory that is never writable and executable at once. A crash prints a stack trace on screen and on the serial port.
- **Programs:** ELF binaries in ring 3 with per-process permissions. Refused requests go into an audit log.
- **RaidenScript:** the full interpreter, a REPL and a step debugger. It runs as a normal process on my own subset of the C++ standard library.
- **Files:** a RAM disk, plus a persistent FAT32 disk with long and Turkish file names.
- **Network:** DHCP, DNS, ping, TCP and UDP, HTTP, TLS 1.3 as client and server, a port scanner and a packet inspector.
- **Desktop:** windows, a taskbar, a file explorer and RaidenIDE, an editor with hints, run and debug.
- **Electronics:** a serial plotter, a logic analyser and circuit calculators for a board such as an ESP32 connected to your PC.
- **Security tools:** ScarletQuartz looks for weaknesses in files and fuzzes programs. Midas searches the audit log for traces of an attack.
- **AirBlade:** pairs a phone over TLS to exchange files and, with the Android app, switch its torch or silent mode.

![Boot screen: a crow drawn in ones and zeros next to the kernel's self-test log](docs/img/boot.png)

## Build and run

You need Windows and four tools:

| Tool | Used for | Install |
|---|---|---|
| [w64devkit](https://github.com/skeeto/w64devkit/releases) | the bootloader | unpack to `C:\w64devkit` or `%USERPROFILE%\tools\w64devkit` |
| LLVM | the kernel and programs | `winget install LLVM.LLVM` |
| Rust | the FAT32 driver | `winget install Rustlang.Rustup`, then `rustup target add x86_64-unknown-none` |
| QEMU | running it | `winget install SoftwareFreedomConservancy.QEMU` |

Then, in PowerShell:

```powershell
git clone https://github.com/RaidenTechnology/RaidenOS
cd RaidenOS
./run.ps1
```

The first build takes a minute or two. `run.ps1` also creates a 256 MB disk image and opens the QEMU window.

If it does not start:

- **"running scripts is disabled on this system"**: run `powershell -ExecutionPolicy Bypass -File run.ps1`.
- **"Bellek en cok ... olabilir"**: the default of 4 GB of RAM is too much for your PC. Try `./run.ps1 -Bellek 2G`.
- **It is very slow**: turn on "Windows Hypervisor Platform" in Windows Features. Without it QEMU emulates the processor in software, which is roughly ten times slower.

## First five minutes

Shell commands are in Turkish. Click the QEMU window, or use the terminal you started it from, and try these:

| Type | What happens |
|---|---|
| `yardim` | lists every command |
| `1 + 2` | opens the RaidenScript REPL with that as its first line; `.cik` leaves |
| `ls /bin` | shows the tools written in RaidenScript |
| `cat /bin/ls.rai` | prints the source of the `ls` you just ran |
| `devre ohm V=5 R=220` | works out current and power for a resistor |
| `ping 10.0.2.2` | pings your own PC through QEMU's network |
| `root` | asks for the password, which is `raiden` unless you change it |
| `calistir +ekran +yaz gezgin /disk` | opens the file explorer with write access (needs root) |

[docs/USAGE.md](docs/USAGE.md) covers the rest, including permissions, scripting, the phone app and connecting a board.

## Tests

The test suite boots the system in QEMU without a window, types into it, and checks the serial output and the pixels on screen. There are 140 scenarios. About two dozen crash the kernel on purpose, to check that it stops for the right reason.

```powershell
./tools/boot-testi.ps1                    # one boot
./tools/tum-testler.ps1 -Yalniz rs,repl   # chosen scenarios
./tools/tum-testler.ps1                   # all of them
```

The kernel also tests itself every time it boots. That is most of the text you see in the terminal.

## What is missing

The goal is to install RaidenOS on an ordinary PC. That still needs drivers for USB, SATA and NVMe disks, wired network cards and sound, plus power management and an installer. I write drivers from the published specifications and test them against QEMU's emulated devices first.

## Documentation

- [docs/USAGE.md](docs/USAGE.md): commands, permissions, scripting
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how the system is put together, and why
- [CONTRIBUTING.md](CONTRIBUTING.md): building, testing and changing it
- [SECURITY.md](SECURITY.md): what the system protects, known gaps, reporting a problem
- [docs/GUNLUK.md](docs/GUNLUK.md): the full development log, in Turkish

Names and comments in the source are in Turkish too.

## How it is made

I decide what gets built and how it should behave, and I write the code together with Claude, Anthropic's AI model. The commits say so in their `Co-Authored-By` line.

## License

[MIT](LICENSE). The license covers the code. It does not cover the RaidenOS and Raiden Technology names or logos, so please don't present a fork as the official RaidenOS.
