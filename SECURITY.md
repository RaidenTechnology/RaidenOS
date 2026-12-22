# Security

RaidenOS is a hobby and research system. It has not been reviewed by anyone outside the project, and it includes cryptography I wrote myself. Please don't use it to protect real data.

## Reporting a problem

Use GitHub's private reporting: open the **Security** tab of this repository and choose **Report a vulnerability**. If that button is missing, open an issue that only says you have a security problem to report, without the details, and I will arrange a private way to talk.

The most useful report has the exact commands, script or input that triggers the problem and says what an attacker gains from it. I will answer as soon as I can, but this is a one-person project and I can't promise a deadline. RaidenOS has no paid bug bounty.

Only the latest version of `main` gets fixes.

## What it is meant to guarantee

A way around any of these is a security bug:

- A process can't read or change the memory of the kernel or of another process.
- A process can't do something its permissions don't allow, and it can't give itself or its children more permissions than it has.
- Only a root session can hand out permissions, apart from the fixed ones built-in commands such as `ping` receive.
- Bad input doesn't corrupt kernel memory. That includes network packets, FAT32 disks, ELF files and syscall arguments.
- Port scans stay on the local network.
- No process can change or delete the saved audit log from inside RaidenOS.
- An unpaired device can't read or send files through AirBlade.
- `https` with `-p` only talks to the server with that certificate fingerprint.

## Known gaps

These are known, so there is no need to report them:

- **The default root password is public.** It is `raiden`. Set `RAIDEN_ROOT_PAROLA` before you build.
- **Whoever controls the PC controls RaidenOS.** The disk isn't encrypted and the kernel image isn't signed. The audit log's hash chain has no secret key, so someone with access to the disk image can rewrite the log and recalculate it.
- **Every process can read every file** except the saved audit log. There are no per-user or per-file permissions.
- **`+ekran` covers the whole desktop.** A program that has it can move or close other programs' windows and read the state of the mouse and keyboard locks.
- **`+ag` can reach any address.** Only port scanning is limited to the local network.
- **Programs load at fixed addresses**, and there are no stack canaries. Neither the kernel nor programs randomise their memory layout.
- **There are no mitigations for Spectre, Meltdown or similar processor flaws.**
- **HTTPS doesn't check certificate chains or host names.** Trust comes only from the fingerprint.
- **A fake DHCP server on the same network can hand RaidenOS an address.** DHCP has no way to prove who is answering.
- **Root sessions don't time out**, and the delay after wrong passwords is reset by a restart.

ScarletQuartz and Midas only find patterns they know. An empty report from them is not proof that a file or a system is clean.

## Scanning and testing responsibly

RaidenOS includes a port scanner, a packet inspector and a fuzzer. Use them on machines and programs that are yours, or that you have permission to test.
