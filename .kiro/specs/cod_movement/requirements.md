# Requirements: Call of Duty-style Movement

Scope: first-person movement for `AJukedCharacter` in the Juked UE 5.9 project. Weapons, animation assets and netcode beyond movement prediction are out of scope.

Test level: `/Game/Movement/Lvl_MovementBox` (60 m x 60 m room, 14 m ceiling, four tall thin walls).

## Glossary
- **Sprint states:** Sprint and Tactical Sprint.
- **Stance:** Standing, Crouch, Prone.

## Requirements

### R1 Responsive ground movement
**User story:** As a player, I want movement to start and stop almost instantly so that I can strafe and change direction precisely.
1. WHEN move input is applied on the ground, THEN the character reaches 90% of target speed within 0.15 s.
2. WHEN move input is released on the ground, THEN the character stops within 0.15 s from walk speed.
3. WHEN move input changes direction by 180 degrees, THEN the velocity reverses without a visible arc (no slide-through).
4. Acceleration, braking and friction values are tunable properties.

### R2 Walk and run
1. The default ground state is Walk, at `BaseSpeed`.
2. Speed is scaled by the active stance and weapon-state multiplier (R3, R9).

### R3 Stance speed modifiers
1. Crouch speed is `BaseSpeed * CrouchMultiplier`. Prone speed is `BaseSpeed * ProneMultiplier`.
2. ADS speed is `BaseSpeed * ADSMultiplier`. Multipliers combine by multiplication.
3. Every multiplier is a tunable property.

### R4 Sprint
1. WHEN the sprint input is held AND the character moves forward (within 50 degrees of facing) on the ground, THEN the character enters Sprint at `BaseSpeed * SprintMultiplier`.
2. WHILE sprinting, look turn rate is not limited, but strafe input is reduced to `SprintStrafeScale`.
3. WHEN sprint input is released, move input stops, or the character is not on the ground, THEN Sprint ends.
4. Sprint is blocked while in ADS and while Prone.

### R5 Tactical sprint
1. WHEN sprint input is double-tapped or held for `TacSprintHoldTime` while sprinting, THEN the character enters Tactical Sprint at `BaseSpeed * TacSprintMultiplier`.
2. Tactical Sprint lasts at most `TacSprintDuration` seconds, then returns to Sprint. A cooldown of `TacSprintCooldown` seconds applies afterward.

### R6 Jump and air control
1. Jump height depends on how long the jump input is held (variable height), between `MinJumpHeight` and `MaxJumpHeight`.
2. In the air, steering is limited to `AirControl`. Horizontal momentum from sprint or slide is preserved.
3. Jump is allowed from Walk, Sprint, Tactical Sprint, Slide and Crouch (stands first if there is headroom).

### R7 Slide
1. WHEN the crouch input is pressed during a Sprint state, THEN the character enters Slide.
2. Slide applies an initial speed boost of `SlideBoostMultiplier` (capped at `SlideMaxSpeed`), then decays using `SlideFriction`.
3. Slide ends when speed drops below `SlideEndSpeed`, when `SlideMaxDuration` is reached, or on jump. It ends in Crouch or, if sprint is still held and there is headroom, in Sprint.
4. Slide cannot start in the air or from Walk.
5. The capsule shrinks to crouch height during Slide.

### R8 Dive
1. WHEN the prone input is pressed during a Sprint state, THEN the character enters Dive: a forward launch with `DiveLaunchSpeed` and `DiveUpImpulse`.
2. On landing, the character enters Prone. Prone then allows crawl at `ProneMultiplier`, and stand-up on request.
3. Dive cannot start from Walk, Crouch or Slide.

### R9 Mantle and vault
1. WHEN the character is airborne or sprinting AND moving toward a ledge between `MantleMinHeight` and `MantleMaxHeight` AND the top surface is walkable with enough clearance for the standing capsule, THEN a Mantle starts.
2. During Mantle, player movement input is locked and the character moves along a short path to the ledge top over `MantleDuration`.
3. Mantle ends in Walk, or in Sprint if sprint is held.
4. Detection uses a forward trace and an upward trace (see design).

### R10 Input
1. All actions use Enhanced Input: Move (Axis2D), Look, Sprint (hold), Crouch/Slide, Prone/Dive, Jump, ADS.
2. Slide is Sprint plus Crouch. Dive is Sprint plus Prone.

### R11 Networking
1. Movement is server-authoritative with client prediction using CMC saved moves and compressed flags.
2. Sprint, Slide, Dive, Mantle and Tactical Sprint produce no correction under 100 ms simulated latency in a normal run.
3. Given identical input sequences, the movement result is deterministic.

### R12 Verifiability
1. Every state and every allowed transition in the design has an automated test.
2. Every disallowed transition has a test that confirms it is rejected.
