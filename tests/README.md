# Host regression suite (v1.1.0 / 55)

Permanent tests for the Android port. Everything builds and runs in a scratch folder **outside** the repository; no
executables, classes or game data are stored here.

```
python -I tests/tools/run_all.py   --scratch C:\Users\Administrator\AppData\Local\Temp\gtaind_v55_tests\<phase>\run
python -I tests/tools/mutate.py    --scratch C:\Users\Administrator\AppData\Local\Temp\gtaind_v55_tests\<phase>\mut
python -I tests/tools/guard_audit.py            # src/ PC view vs 616e5cb83: 0 unguarded lines
python -I tests/tools/guard_audit.py --self-test
python -I tests/tools/secret_scan.py --repo     # or --apk <file>; prints counts only
python -I tests/tools/refs_snapshot.py compare --base <snapshot outside the repo> [--full]
```

| Folder | What |
|---|---|
| `cpp/` | One program per production header (`test_<name>.cpp`), C++98, built with clang++ **and** g++: `-std=c++98 -Wall -Wextra -Werror -pedantic -Wno-long-long`. `-Wno-long-long` because the production headers use `uint64_t`/`long long`, which the game's gnu++98 build accepts. The platform folder goes in with `-iquote`, so `port/linux/platform/limits.h` never shadows the system `<limits.h>`. |
| `java/` | `*Test.java` in package `mu.alma.gtasa.port`, run with the JDK alone. A `// PRODUCTION:` line names the pure production classes compiled with it. |
| `fixtures/` | Synthetic fixtures and baselines. `home_baseline.properties`: SHA-256 of the four HOME artworks and HOME methods, recorded from 616e5cb83. |
| `mutations/` | Mutations a suite must catch, applied only to scratch copies by `mutate.py`. |
| `tools/` | The runner, mutation runner, guard audit, secret scan and reference snapshot. |

Every case names the REG-/XF- ids it covers. The matrix is in `docs/REGRESSION_MATRIX.md`. Host results never stand in
for device results: anything that needs a phone stays PENDING DEVICE TEST.
