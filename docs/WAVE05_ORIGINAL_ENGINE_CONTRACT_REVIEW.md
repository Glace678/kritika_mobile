# Proposed original-engine v1 interface review — not frozen

This original architecture deliberately does not encode a particular existing game's wire
opcode list, character/action tables, world layout, audiovisual content, UI layout or timing
equivalence. A user-owned server adapter is a separate boundary with an explicitly approved
API schema/version before any interoperability claim.

| Header | Original interface | Ownership and invalidation |
|---|---|---|
| i_platform_mem.hpp | Fixed-width scalars, generic Result/Error, checked arithmetic, frame allocator | Caller owns storage; reset invalidates temporary views |
| i_vfs_data.hpp | Canonical relative path, read-only positional byte I/O and data views | Provider owns input; copies into caller buffer or explicit lease |
| i_net_session.hpp | Transport status, bounded message view, local request ID and authenticated connection abstraction | App adapter owns serialization; no wire fields or rules inferred |
| i_combat_world.hpp | Fixed-step intent and immutable entity transform/status snapshot | Simulation owns state; client intent is not authoritative outcome |
| i_rhi_gfx.hpp | Resource/command/device lifetime and submission | Backend owns native handles; invalidate on destroy/device loss |
| i_vfx_particle.hpp | Generic emitter description/handle and bounded spawn budget | Renderer owns particles; original/generated assets only |
| i_audio_video.hpp | Frame-counted PCM buffers, async voice lifetime and capture abstraction | Producer owns PCM until copy/lease complete |
| i_ui_input.hpp | Monotonic timestamped pointer events, app-defined intents, immutable display model | Platform owns touch state; UI does not author game truth |

Shared requirements: C++20; explicit error/capacity/ownership semantics; transactional failure
where appropriate; no ABI-specific pointers in persisted or wire data; deterministic tests using
original geometry, procedural test signals and invented entity names. Any API encoding follows
an independently approved app schema rather than guesses from an external resource manifest.

Review this original engine direction, its independently specified user-owned API boundary, and
the admitted manifest hash against the exact candidate SHA. This document is not owner approval,
does not authorize reproduction of a specific existing game, and freezes none of the eight headers.
