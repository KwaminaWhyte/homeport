# The compiler inside Homeport

Homeport carries clang and lld, so that a player needs neither Xcode nor Homebrew. `app/parts.sh` takes them from `out/` here. Without `out/` it takes Homebrew's `llvm@22` and `lld@22`, which are the same version, but built for the newest macOS only.

| Part | Version | Licence |
| --- | --- | --- |
| LLVM, clang and lld | 22.1.8, the source that LLVM released | Apache 2.0 with LLVM exceptions |

`fetch.sh` then `build.sh` give `out/`. No patches.

The app checks (`app/tests/run.sh`) make games with it. To compare it with another build of the same version, compile the same converted files with both: the object files are the same byte for byte.
