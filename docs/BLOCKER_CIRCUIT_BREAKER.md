# Wave 0 circuit breakers

Recorded 2027-01-01T21:34:22+08:00.

| Blocker | Evidence | Next action |
|---|---|---|
| Git CLI push missing credentials | Exact origin guard PASS; actual git push exit 128: could not read Username, terminal prompts disabled | Configure scoped Git CLI push authorization (never paste credentials in chat). API write access is not guard-push proof. |
| Toolchain partial | CMake/Ninja and required Android SDK/NDK/Gradle/JDK 17 not available; verified JDK 21 available for host only | Supply verified tool archives or authorized package source; regenerate TOOL_LOCK. |
| cgroup limit files hidden | /proc/self/cgroup exists; /sys/fs/cgroup absent | Conservative 2 global, 1 per compile/link; do not claim cgroup limit fully verified. |
| Scope and review | Full existing-game fidelity reproduction excluded; user-owned reference subset alone does not establish eight interface contracts | Review original-engine design and grant explicit baseline approval. |
| Continuous backup | Only diagnostic/partial backups can be attempted until Git credential and five approved refs exist | Resume real guarded push, SHA readback and snapshot ledger; no unattended scheduler guaranteed. |

Disk startup threshold changed to 10 GiB by user. Auto GC begins at 80% for closed,
regenerable files only; 85% and <5 GiB stop new jobs, >=90% or <3 GiB hard stop.
No raw source or protected reference material is in repository artifacts.
