# How RaidenOS is put together

This is a map for someone about to read the source. It explains how the parts connect and why I made the less obvious choices. The [development log](GUNLUK.md) (Turkish) has the details of each part and its known limits.

## Overview

```
ring 3   RaidenScript tools    /bin/*.rai
         rs                    the RaidenScript interpreter
         programs              /prog/*: shell, file explorer, RaidenIDE, AirBlade, ...
         runtime               user/rt, user/cxx, user/std
------------------------ syscall + permission check ------------------------
ring 0   processes, files, network, windows, permissions, audit log
         scheduler, memory, interrupts, drivers
----------------------------------------------------------------------------
         UEFI loader           boot/
```

Each language is where it is for a reason:

| Language | Where | Why |
|---|---|---|
| Assembly | interrupt and syscall entry, context switch, waking the other cores | these need registers and instructions C++ can't reach |
| C | the UEFI loader | UEFI is specified as a C API |
| C++20 | the kernel, the compiled programs, the RaidenScript interpreter | the kernel is built without exceptions or RTTI; the interpreter has both |
| Rust (`no_std`) | the FAT32 driver | whatever is on a disk is untrusted input, and Rust turns a bad index into a panic instead of memory corruption |
| RaidenScript | most tools in `/bin` | they can be read and changed inside the system |

PowerShell and Python only run on the PC that builds and tests the system. Java is used for the AirBlade Android app.

## Boot

1. The firmware starts `BOOTX64.EFI` (`boot/main.c`). It picks a screen mode, draws the logo and reads `cekirdek.elf` from the EFI partition.
2. The loader places the kernel's segments, builds temporary page tables, leaves boot services and jumps to the kernel with a `BootInfo` structure. `boot/bootinfo.h` is compiled into both sides, and a size check breaks the build if they disagree.
3. `cekirdek_main` in `kernel/main.cpp` brings the parts up in order: memory, interrupts, time, tasks, files, processes, the other cores, drivers, network, screen.
4. Most parts run a self-test as soon as they are up. If one fails, the kernel panics instead of carrying on with a broken part.

The programs in `/prog` and the scripts in `/bin` are embedded in the kernel image, so the system starts without a disk.

## Memory

| Address | Contents |
|---|---|
| `0x0000000000400000` | program code |
| `0x0000010000000000` | program heap |
| `0xFFFF800000000000` | all physical memory, mapped directly |
| `0xFFFFC00000000000` | kernel heap |
| `0xFFFFE00000000000` | kernel stacks |
| `0xFFFFFFFF80000000` | the kernel itself |

Physical memory comes from a buddy allocator with blocks from 4 KB to 4 MB (`kernel/bellek/fiziksel.cpp`). The kernel heap on top of it detects double frees and writes to freed memory.

No page is both writable and executable. Every kernel stack has an unmapped guard area below it, so an overflow stops with a clear crash report instead of overwriting another task.

## Tasks and cores

Tasks are preempted every 10 ms. Each core has its own run queue, and a task stays on the core where it was created. That keeps locking simple, and the price is that nothing balances the load: drivers, the shell and all processes currently run on the first core.

When a page is unmapped, the other cores are told to drop their cached copy and the kernel waits for all of them to answer. When one core crashes, it stops the others so that only one report is written.

## Processes and permissions

A process has its own address space, a kernel stack and a set of permission bits. Up to 16 can exist at once, counting finished ones that are still listed. The syscalls and permission bits are defined in `user/rt/abi.hpp`, which the kernel includes too.

The kernel never follows a pointer from a process directly. It walks that process's page table, checks every page and copies the data.

Permissions follow three rules:

- Whoever starts a program chooses its permissions. A program cannot add to its own.
- A program started by another program never gets more than its parent. When the file explorer opens a file in RaidenIDE, only `+ekran` and `+yaz` can pass through, and only if the explorer has them.
- The check is in the kernel, in the syscall switch in `kernel/surec/surec.cpp`. A refusal is written to the audit log.

The shell follows the same model. It is a ring 3 program (`user/programlar/kabuk.cpp`), and the table that says which built-in command gets which permission is in the kernel (`KABUK_KURALLARI`), so a bug in the shell cannot widen it. Line editing, history and Tab completion are still in the kernel and will move out later.

## RaidenScript

The first plan was to put the interpreter inside the kernel. I moved it to ring 3 because it is a recursive C++ program that throws exceptions, and a single overflow would have taken the whole system down. Now only `rs` dies.

Running it as an ordinary program meant writing the parts of the C++ runtime it needs:

- `user/cxx`: stack unwinding, exceptions, RTTI, the heap and number formatting
- `user/std`: the part of the standard library the interpreter uses, such as `string`, `vector`, `unordered_map` and `iostream`

`user/rs/src` is a copy of the upstream interpreter with three small additions for the debugger, listed in [UPSTREAM.md](../user/rs/UPSTREAM.md). To check the runtime, the `rs` test runs 20 scripts and compares their output byte for byte with the same interpreter built by g++ on Windows.

## Files

`kernel/dosya` puts two file systems behind one interface: the RAM disk (`/bin`, `/prog`, `/betik`, `/veri`) and FAT32 on `/disk`.

FAT32 writes go in a fixed order: data first, then the cluster chain, then the directory entry. If power is lost halfway, the worst result is some unused space marked as taken. The driver tests this at every boot by interrupting writes at 53 points and by reading 400 damaged disk images.

## Network

`kernel/ag` handles ARP, IPv4, ICMP, UDP, TCP and DHCP over a virtio network card. TLS 1.3 is in user space (`user/rt/tls_*.hpp`) with its own ChaCha20-Poly1305, X25519 and P-256 code. A bug there can bring down one process, but not the kernel.

The limit that keeps port scans on the local network is enforced in the kernel. A modified scanner can't get around it.

The network stack is C++ today. I plan to move it to Rust for the same reason FAT32 is there.

## Screen

Everything on the desktop is drawn into memory first. One compositor task (`kernel/gosteri/pencere.cpp`) combines the desktop, the windows and the cursor in 32-pixel tiles and copies only the tiles that changed.

A program with `+ekran` draws its own pixels and hands them to the kernel, and gets clicks and keys back as events. There is no shared widget library yet. The file explorer and AirBlade share some drawing code in `user/rt/tuval_ham.hpp`.

## When something crashes

A kernel crash prints the registers, the reason and a stack trace to the serial port and the screen. During tests, `llvm-symbolizer` turns the addresses into function names and line numbers. A process that crashes is reported and removed, and the rest of the system keeps running.

## Finding your way around the source

Names are Turkish. These are the ones you will meet first:

| Name | Meaning | | Name | Meaning |
|---|---|---|---|---|
| `cekirdek` | kernel or core | | `kesme` | interrupt |
| `bellek` | memory | | `kilit` | lock |
| `sayfa` | page | | `surucu` | driver |
| `obek` | heap | | `dosya` | file |
| `yigin` | stack | | `ag` | network |
| `gorev` | task | | `yetki` | authority (root) |
| `surec` | process | | `yetenek` | permission |
| `zaman` | time | | `cokme` | crash |
| `kur` | set up | | `oz_sinama` | self-test |

```
boot/      UEFI loader
kernel/    kernel; arch/x86_64, bellek, surec, dosya, ag, surucu, gosteri, rust
user/      rt, cxx, std: runtime    programlar: programs    rs: RaidenScript
android/   the AirBlade app
tools/     build and test helpers for the PC
docs/      this documentation and the logos
```
