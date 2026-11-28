# Authoritative timeout terminal p158

Base: p155 HP/epoch work, with commit `80da9de` still preserved as the broad
spatial rollback. This is an intermediate combat result, not the full combat
checkpoint: real KO and final match victory remain unvalidated.

## Authority rule

- A zero-health or ring-out event belongs only to the owner of the defeated
  Fighter.
- P1 is the deterministic timeout authority because neither Fighter owns the
  round clock.
- A non-authoritative local terminal call is suppressed and its provisional
  Fight `+0xD8` result is rolled back to `None`.
- The peer accepts one fresh terminal packet for the current epoch, writes the
  canonical result to Fight `+0xD8`, and replays
  `CPPLNBDPBGM.JIPGBKGMLHJ` (`0x34EDC50`) once on the simulation thread.
- `combat_terminal_epoch` prevents a second terminal application in the same
  round. The existing packet sequence rejects duplicate snapshots.

The packet schema remains unchanged. Its formerly observational `dead` and
`result` fields now authorize only the terminal cases above; regular HP still
requires result zero.

## Failed intermediates retained only in history

- p156 proved that a remote replay updates stage and Profile wins, but revealed
  that the callee expects its caller to preselect Fight `+0xD8`.
- p157 wrote that canonical result before replay, then exposed a race: P2's
  native timeout selected result 6 two milliseconds before P1 committed. The
  suppressed call left that provisional result set and blocked the packet.
- p158 rolls the provisional result back during suppression. This is the first
  build in this series that passed the aligned timeout race.

## Runtime validation - 2026-11-28

Build:

- `Shadow-Fight-2-Definitive-Edition-LAN-prototype-158-terminal-race.apk`
- SHA-256 `C1CC6C1880EA4D43F8FE3DC804A84C7959A9867E7DCEE6C2D8E98EFF4D565653`
- signed with APK Signature Scheme v2/v3;
- installed only on MuMu `127.0.0.1:5555` and `127.0.0.1:5557`;
- original APK and original `users.xml` files untouched.

Observed sequence:

1. P1 damaged P2; owner and replica both reached `0.98399967`.
2. P1 committed `PvpTimeOut=6` at 16:13:44.502.
3. P2 attempted a local timeout at 16:13:44.515 and suppressed it.
4. P2 applied P1's event at 16:13:44.533 and committed the remote replay at
   16:13:44.541. Both lifecycle traces carried result 6.
5. Both Profiles showed P1 wins=1/P2 wins=0 and both screens showed one blue
   P1 marker.
6. Both advanced `epoch 0 -> 1` within 55 ms and restarted the round.
7. P2 then damaged P1 in epoch one; owner and replica both reached
   `0.98399967`. This proves controls and HP survived the terminal barrier.
8. AI remained disabled throughout.

Automated results:

```text
terminal_evidence_pass: true
local_commits: 1
remote_commits: 1
remote_applications: 1
terminal errors: []

hp_evidence_pass: true
owner_damage_writes: P1=1, P2=1
replica_applications: P1=1, P2=1
suppressed_non_owner_writes: 2
hp errors: []
```

Python: 66 tests passed. Native ARM64 terminal-decision assertions passed on
MuMu. Compact evidence is in `docs/evidence/p158-terminal-5555.txt` and
`docs/evidence/p158-terminal-5557.txt`. The corresponding compressed captures
are `docs/evidence/p158-after-timeout-5555.jpg` and
`docs/evidence/p158-after-timeout-5557.jpg`.

## Remaining before combat checkpoint

- Produce a genuine zero-health KO through gameplay and validate the same
  single-author/single-replay path. A diagnostic HP write does not count.
- Validate the second victory and final match exit on both screens.
- Synchronize or reconcile the displayed clock more strictly; sequential p158
  screenshots differed by one second.
- Validate draw, double-KO policy, packet loss during terminal state, and the
  next-round reset barrier under delay.

Therefore p158 is a successful authoritative-timeout milestone, but not yet the
requested KO/round/victory checkpoint and should not be described as finished
multiplayer.
