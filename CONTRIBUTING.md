# Contributing to RaidenOS

Bug reports, fixes and questions are welcome, in English or Turkish. For anything large, please open an issue first. This is a one-person project with a fairly fixed direction, and I would rather talk about it before you spend a weekend on it.

If you have found a security problem, follow [SECURITY.md](SECURITY.md) instead of opening an issue.

## Reporting a bug

Include what you typed, what you expected and what happened. The text in the PowerShell window helps most, because it holds the whole boot log and the crash report. Add the output of `./run.ps1 -Ayarlar` and say whether it still happens with `./run.ps1 -Hizlandirici tcg`.

## Building

Install the tools listed in the [README](README.md#build-and-run), then:

```powershell
./build.ps1    # only builds
./run.ps1      # builds and opens QEMU
```

Warnings count as errors in our own code. The output goes to `build/`, which git ignores.

## Testing

```powershell
./tools/boot-testi.ps1                     # one boot, no window
./tools/tum-testler.ps1 -Yalniz fat,disk   # chosen scenarios
./tools/tum-testler.ps1                    # all 140
```

Tests expect QEMU in `C:\Program Files\qemu`. Some scenarios need more than that:

| Scenarios | Also need |
|---|---|
| `tls`, `https`, `airblade`, `airbladepencere`, `aktarim`, `aktarimikinci`, `ozellik` | Python 3 with the `cryptography` package |
| `kart`, `cizici`, `mantik`, `dhcpsahte` | Python 3 |
| `yardimci` | a JDK (17 or later) |

The boot log of each scenario is saved as `build/test-<name>.log`, and `build/test/ekran.png` is the last screenshot.

To run two copies of the repository at the same time, set `RAIDEN_PORT_TABANI` to a different port number in one of them, for example `5455`. Set `RAIDEN_HIZLANDIRICI` to `whpx` to test with hardware virtualisation.

Before sending a change, run the scenarios that touch it. If you changed the scheduler, memory or locking, please run all of them, and use `-Tekrar 10` on the relevant ones, because those bugs rarely show up on the first try.

## Adding things

**A RaidenScript tool.** Put `name.rai` in `user/rs/araclar/`. The build adds it to `/bin`, and typing `name` in the shell runs it.

**A compiled program.** Put `name.cpp` in `user/programlar/` and define `extern "C" long ana(long argc, char** argv)`. The build adds it to `/prog`, and `calistir name` runs it. `user/programlar/bekle.cpp` is a short one to copy from.

**A shell command.** Add it to `kernel/kabuk.cpp` (`KOMUTLAR`, for Tab completion) and to `user/programlar/kabuk.cpp`. If it needs a permission without root, that goes in `KABUK_KURALLARI` in `kernel/surec/surec.cpp`. Think twice about that last one.

**A syscall.** Add the number at the end of the list in `user/rt/abi.hpp`. Decide which permission it needs, and treat every argument as hostile. Existing numbers must not change.

**A test scenario.** Add an entry to `$senaryolar` in `tools/tum-testler.ps1`. Look for text only your scenario can produce. "The system stopped" is not enough, because it also appears when the system stops for the wrong reason. A new kind of deliberate crash also has to be added to `test_cokmesi` in `kernel/main.cpp` and to the `-Test` lists in `build.ps1` and `tools/boot-testi.ps1`.

Adding a tool or a program can change the results of the `scarlet` and `scarlet2` scenarios, since they scan `/bin` and `/prog`.

## Style

- Names, messages and commit messages are in Turkish. If you don't speak it, write in English and I will translate.
- New C++ and Rust code has no `//` comments. Put the reasoning in the commit message, where it stays attached to the change.
- Keep the parts of one feature together and leave a blank line only between separate systems.
- Don't copy code from Linux, the BSDs or other systems. Drivers are written from the published specification.
- Keep the kernel free of outside dependencies.

`.gitattributes` keeps source files on LF line endings, except PowerShell scripts.

## Updating RaidenScript

`user/rs/src` comes from the [RaidenScript](https://github.com/RaidenTechnology/RaidenScript) repository. Language bugs should be fixed there first and then copied here. [UPSTREAM.md](user/rs/UPSTREAM.md) explains how, and which changes have to be applied again.

## AI-assisted changes

I use Claude for this project, and you can use an AI tool too. Say so in the commit, and only send code you understand and have tested yourself.

## License

By sending a change you agree to release it under the [MIT license](LICENSE).
