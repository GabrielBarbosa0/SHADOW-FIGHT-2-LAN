# Round lifecycle investigation (p153/p154)

Baseline: `bbab618` (experimental first-round HP authority), with `80da9de`
preserved as the pre-combat rollback. This is NOT a validated combat checkpoint.

## Evidence from p152

`tmp/p152-hp-final-5557.log` records repeated frame-pacing holds after timeout:
`local=8941 remoto=0 lead=8941`, continuing from 14:22:06 to 14:22:50.
The other peer had reset its clock. Holding FixedUpdate across the round
boundary prevents the waiting peer from completing its native lifecycle.
This explains a freeze, but does not by itself explain every missing actor.

## Native mapping

- `FightScene.RestartFight`, RVA `0x3234C64`: effectively returns if Fight is
  non-null; it is not a usable restart implementation in this binary.
- `CPPLNBDPBGM.FIHEOBGELEE`, RVA `0x34EBBF4`: stage transition.
  Fight `+0x190` is `BOBOOHEAMNP.DKBILAKHNJD`: 1=start stance, 2=fight,
  3=end stance. It is not a round counter.
- `CPPLNBDPBGM.JIPGBKGMLHJ`, RVA `0x34EDC50`: round completion. The code at
  `0x34EDE50` increments winner Profile `+0x118`, sets `+0x10C`, and later
  enters end stance. For PvpTimeOut (6), it compares the two profile HP values
  itself; the nominal winner argument alone does not dictate the result.
- Fight `+0xD8`: result enum. `0x34ED648` creates result-related snapshots;
  it is not the stage setter.

## Changes

p153 adds read-only before/after stage and round-finish hooks. Logs include
role, tick, generation, stage, result, actual/cached Fighter addresses,
Profile/controller/action addresses, HP and wins. This distinguishes actor
replacement from stale action state without changing gear, saves or AI.

p154 additionally permits frame-pacing waits only in active combat (stage 2,
result 0), never in start/end stance or after a terminal result. START session
coordination remains unchanged. The native predicate rejects non-finite and
negative clocks. The JNI HP receiver now rejects unknown result enums.

The pacing fix is not a round protocol: epoch negotiation, authoritative
KO/result agreement, stale action rejection and next-round reset are still
pending. First-round-only HP restrictions remain intentionally enabled.

## Validation

- 61 Python tests passed.
- Eight native pacing assertions compiled for ARM64 and passed on MuMu
  `127.0.0.1:5555`, including the observed `8941 -> 0` timeout case.
- Runtime: first timeout/draw transition completed on both MuMu; see below.
- Original APK/users.xml untouched; no completed combat checkpoint created.

## Build identity

`dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-154-round-pacing.apk`

SHA-256: `48EDBC69E6449347F48DEA845AA38CB5B4427BE663C530A96E90EA0386F58EBF`.
Signed v2/v3, installed successfully on MuMu ports 5555 and 5557 only.
The intermediate p153 APK contains observation hooks only, not the pacing fix.

## MuMu evidence, 2026-11-28

Compact records: `evidence/p154-lifecycle-5555.txt` and
`evidence/p154-lifecycle-5557.txt`. Full local logs: `tmp/p154-final-5555.log`
and `tmp/p154-final-5557.log`; screenshots have the same stem with `.png`.

- One owner damage write and one replica application in each direction;
  both HP values reached `0.98399967`. The HP auditor passed with zero errors
  and two suppressed non-owner damage writes. This is not a KO certification.
- Timeout entered end stance at 15:13:40.873 (role 1) and 15:13:40.895
  (role 2). Both had equal HP and zero wins: this was a draw.
- Both entered start stance at 15:13:43.247/43.252 and active fight again
  at 15:13:45.937/45.958. No persistent pacing hold appeared.
- Both screenshots show two visible canonical fighters after the transition.
  Screenshots were taken sequentially, so their displayed seconds differ by 1.
- Actual and cached Fighter addresses match across these lifecycle events;
  native rounds reuse the actors and keep `lan_fight_generation=1`. Action
  pointers are cleared/reinstalled during preparation. Do not assume a new
  CreateFight callback or reset all sequence counters at every native round.
- Profile wins remain zero after the draw. This directly confirms that the
  existing HP epoch (sum of wins) cannot distinguish consecutive drawn rounds.

Next required protocol work: a separate round epoch shared by HP/action/state
messages, terminal owner HP agreement before deciding the winner, and an
acknowledged reset barrier before accepting fresh-round input. Stage changes
alone are observations, not distributed consensus. Do not simply remove the
first-round HP gate or replay round completion on every incoming snapshot.

### Second timeout: P1 winner

After the draw, one further P1 attack reduced owner P2 HP to `0.98399967`;
P1 remained at 1. At 15:16:14.968/14.990 both processes finished with
`wins(P1)=1`, `wins(P2)=0`, identical HP and result 6. Both returned to stage 2.
`tmp/p154-winner-5555.png` and `tmp/p154-winner-5557.png` show all fighters
visible and the same P1 victory marker. No persistent pacing hold was logged.

After this transition, controlled inputs published P1 `KatanaStepBack` and
P2 `KatanaStepForward` (sequence 205 on each stream), with peer application.
The updated compact evidence includes these action records and both timeouts;
full logs are `tmp/p154-stop-5555.log` and `tmp/p154-stop-5557.log`.
The HP auditor reports owner writes P1=1/P2=2, matching replica applications,
three suppressed non-owner writes and no errors.

Important limitation: after the first victory the old epoch gate disables HP
authority. No damage tests were attempted beyond that gate. Native timeout
agreement under these controlled conditions is not a network result protocol,
and KO/final match victory remain unvalidated. Both game processes were stopped
after evidence collection; p154 remains installed. No checkpoint was created.
