# Combat epoch p155

Base: commit `eec1e99` / APK p154. Rollbacks `bbab618` and `80da9de`
remain preserved. This stage extends HP ownership beyond the first round; it
does not claim authoritative KO, score or match result.

## Problem fixed

p152 used the sum of Profile `+0x118` (victories) as the packet epoch and only
accepted epoch zero. That stopped HP authority after the first victory and
could not distinguish consecutive draws. p154 proved that native rounds reuse
the same Fight, Fighter, Profile and controller objects.

## Protocol rule

- A separate native epoch starts at zero for each `lan_fight_generation`.
- `CPPLNBDPBGM.FIHEOBGELEE` (`0x34EBBF4`) advances it exactly on stage
  `3 -> 1` (end stance to the next start stance), including draws.
- Each owner publishes HP with its current epoch. A peer applies an absolute
  snapshot only when session, owner, epoch, result, freshness and sequence all
  pass validation.
- Non-owner HP decreases remain suppressed only during active combat
  (stage 2, result 0). Native full-HP restoration between rounds is allowed.
- The packet layout and schema stay unchanged. The epoch limit is 1000.

This makes delayed previous-round HP harmless: it cannot damage a fighter in
the next round. Sequence numbers stay monotonic across rounds because action
and combat streams are not recreated by the native game.

## Validation required before checkpoint

1. Native epoch unit test on ARM64 MuMu.
2. First-round damage in both directions.
3. Timeout transition with both peers logging epoch `0 -> 1`.
4. Second-round damage in both directions, with `COMBAT_HP_APPLY epoch=1` and
   identical readback on both screens.
5. AI remains disabled and P1/P2 action streams still work.

KO, final victory, score authority and a reset barrier remain later work.

## Implementation and caches

- `sf2_combat_epoch.h` owns the pure `3 -> 1` transition rule and caps the
  wire epoch at 1000.
- `combat_round_epoch` stores the current native round epoch.
- `combat_epoch_generation` ties that cache to `lan_fight_generation`; a new
  Fight generation resets the epoch to zero without reusing Profile wins.
- `combat_applied_sequence` remains monotonic for the Fight and rejects a
  repeated snapshot. Epoch equality rejects a delayed packet from a prior
  round.
- The existing health hook remains on Profile health writes. The stage hook is
  `CPPLNBDPBGM.FIHEOBGELEE` at relative IL2CPP offset `0x34EBBF4`; the native
  Fight stage field is `+0x190` and the observed result field is `+0xD8`.

## MuMu validation - 2026-11-28

Build:

- `Shadow-Fight-2-Definitive-Edition-LAN-prototype-155-combat-epoch.apk`
- SHA-256 `BA8F6C95062193018B2773F21B183D5EBDD9020DA96E515840039B44D82E65CF`
- installed only on `127.0.0.1:5555` and `127.0.0.1:5557`;
- original APK and both original `users.xml` files were not replaced.

Observed in one continuous Fight generation:

1. Epoch zero accepted owner damage in both directions.
2. Both peers logged `0 -> 1` after a drawn timeout.
3. Epoch one accepted owner damage in both directions with exact replica
   readback.
4. Role 1 won the following timed round; both peers logged `1 -> 2`.
5. In epoch two, role 2 owned player 2 HP changes `1 -> 0.993035436 ->
   0.913035452`. Role 1 suppressed both local calculations and applied those
   exact snapshots with exact readback.
6. Both instances logged AI suppression, and the two human controls generated
   the attacks used by the HP audit.

The automated audit result was:

```text
hp_evidence_pass: true
owner_damage_writes: P1=2, P2=5
replica_applications: P1=2, P2=5
suppressed_non_owner_writes: 7
errors: []
ko_round_victory_validated: false
```

The 7-case native epoch test and the existing round-pacing native test were
cross-compiled for ARM64 (`android24`) and both exited with code zero on MuMu
`127.0.0.1:5555`. The Python suite passed all 62 tests.

Compact device evidence is stored in
`docs/evidence/p155-combat-epoch-5555.txt` and
`docs/evidence/p155-combat-epoch-5557.txt`.

## Result

The first-round-only limitation is removed: HP ownership and replication stay
active after draw and victory transitions. This is an intermediate validation,
not the requested full authoritative-combat checkpoint. KO, round score,
timer, restart barrier and final result still need a canonical network state,
so no full combat checkpoint should be claimed from p155 alone.
