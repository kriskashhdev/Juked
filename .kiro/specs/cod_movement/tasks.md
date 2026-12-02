# Tasks: Call of Duty-style Movement

Each task lists the requirements it covers. Check off when its tests pass.

- [ ] 1. Movement component foundation (R1, R2, R3)
  - [ ] 1.1 Create `UJukedMovementConfig` data asset with all tunables from design.md
  - [ ] 1.2 Create `UJukedMovementComponent` (subclass of CMC) and install it in `AJukedCharacter`
  - [ ] 1.3 Apply `MaxAcceleration`, `BrakingDeceleration`, `GroundFriction` and `AirControl` from the config
  - [ ] 1.4 Tests: reach 90% speed within 0.15 s, stop within 0.15 s, 180-degree reversal

- [ ] 2. State machine (R12)
  - [ ] 2.1 Add `EJukedMoveState` and the static transition table
  - [ ] 2.2 Implement `RequestTransition` as the only way to change state, with enter/exit hooks
  - [ ] 2.3 Tests: every allowed transition succeeds, every other pair is rejected

- [ ] 3. Enhanced Input (R10)
  - [ ] 3.1 Create `IA_Sprint`, `IA_Crouch`, `IA_Prone`, `IA_ADS` and add them to `IMC_Default`
  - [ ] 3.2 Bind them in `AJukedCharacter::SetupPlayerInputComponent`; handlers only set intent on the component
  - [ ] 3.3 Keep existing `IA_Move`, `IA_Jump`, `IA_Look`, `IA_MouseLook` working

- [ ] 4. Stances and speed modifiers (R3, R4)
  - [ ] 4.1 Crouch and Prone with capsule resize and headroom check
  - [ ] 4.2 Combine Crouch/Prone/ADS multipliers
  - [ ] 4.3 Sprint (hold), forward-cone check, strafe scale, blocked in ADS and Prone
  - [ ] 4.4 Tests: speed per state equals `BaseSpeed * multipliers`

- [ ] 5. Tactical sprint (R5)
  - [ ] 5.1 Hold or double-tap trigger, duration and cooldown timers
  - [ ] 5.2 Tests: lasts `TacSprintDuration`, respects cooldown

- [ ] 6. Jump and air control (R6)
  - [ ] 6.1 Variable jump height from hold time
  - [ ] 6.2 Preserve horizontal momentum, apply `AirControl`
  - [ ] 6.3 Tests: min/max height, momentum kept from sprint

- [ ] 7. Slide (R7)
  - [ ] 7.1 `MOVE_Custom` Slide: boost, friction decay, capsule shrink
  - [ ] 7.2 End conditions: speed, duration, jump; exit to Crouch or Sprint
  - [ ] 7.3 Tests: only from Sprint states, never from Walk or the air, ends correctly

- [ ] 8. Dive (R8)
  - [ ] 8.1 `MOVE_Custom` Dive launch, landing into Prone
  - [ ] 8.2 Tests: only from Sprint states, lands in Prone, stand-up works

- [ ] 9. Mantle and vault (R9)
  - [ ] 9.1 Forward trace plus downward ledge trace plus clearance overlap
  - [ ] 9.2 `MOVE_Custom` Mantle path with input lock
  - [ ] 9.3 Tests in `Lvl_MovementBox`: ledges below min, within range, above max; blocked-by-ceiling case

- [ ] 10. Networking (R11)
  - [ ] 10.1 Saved move with compressed flags for sprint, crouch/slide, prone/dive, ADS
  - [ ] 10.2 Mantle data and state carried in move data
  - [ ] 10.3 Tests: determinism replay; zero corrections at 100 ms simulated latency

- [ ] 11. Animation hooks
  - [ ] 11.1 `UJukedAnimInstance` exposes `EJukedMoveState` and speed. No gameplay logic
  - [ ] 11.2 Animation assets are tracked separately (none exist yet)

- [ ] 12. Tuning pass in `Lvl_MovementBox`
  - [ ] 12.1 Adjust config values for feel and record the final numbers in design.md
