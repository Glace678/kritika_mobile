# Wave 0.5 evidence — original-engine scope, pending approval

Input manifest SHA-256: `2cdad8b7aef0d29e7d6b72e2e396b3dbc6b2193372f358aa5b47a4f652143ca0`.

## Verified without reproducing a third-party game

- User-provided archive CRC and the 17 admitted Java/Python server-reference file hashes.
- Server repository read-only reference `c76e293b7c4418ee9f28afb345869eede2877633`; no server repository writes.
- The archive is a selected source subset, not a complete standalone build or exhaustive wire schema.
- The archive also contains third-party-game-specific resource identifiers and rules; these are **excluded** from reproduction and runtime data generation.
- Three draft behavior-neutral contracts compile with the original Wave 0 implementation: Platform/Memory, VFS, RHI.
- No official action timing, character/level definitions, audio, VFX, game scripts, or shader recreation is undertaken.

## Next contract review

Design an original engine's eight module interfaces using general-purpose types, explicit ownership,
bounded message/asset views and synthetic test fixtures. User-owned service API wire compatibility can
be considered independently of third-party game behavior. Do not infer unknown fields or claim parity.
The remaining five contracts are not approved/frozen. No original-fidelity test is claimed or
authorized by this evidence file. Review and an explicit approval for the original-engine interface
specification are required before freezing and creating development worktrees.
