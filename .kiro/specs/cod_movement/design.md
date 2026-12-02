# Design: Call of Duty-style Movement

Implements `requirements.md`. Module: `Juked` (UE 5.9). Base class today: `AJukedCharacter` (capsule 34 x 96, `AirControl 0.5`, `BrakingDecelerationFalling 1500`, inputs `IA_Move`, `IA_Jump`, `IA_Look`, `IA_MouseLook`).

## Architecture

| Piece | Responsibility |
|---|---|
| `UJukedMovementComponent : UCharacterMovementComponent` | Owns the state machine, speed/friction per state, slide/dive/mantle physics, saved-move flags |
| `FJukedSavedMove` / `FJukedNetworkMoveData` / `FJukedSavedMove_Client` prediction data | Replicate sprint, crouch, prone, ADS, slide, dive, mantle intent through compressed flags |
| `AJukedCharacter` | Creates the component (`SetDefaultSubobjectClass`), binds Enhanced Input, forwards intent to the component. No transition logic here |
| `UJukedMovementConfig : UDataAsset` | All tunable values (below). One asset per feel preset |
| `UJukedMantleDetector` (plain struct/functions in the component) | Forward and upward traces |
| `UJukedAnimInstance` (later) | Reads state from the component, no gameplay logic |

The component subclass is installed with `ObjectInitializer.SetDefaultSubobjectClass<UJukedMovementComponent>(ACharacter::CharacterMovementComponentName)` in the `AJukedCharacter` constructor. Blueprint children of `AJukedCharacter` keep working.

## State machine

```cpp
UENUM(BlueprintType)
enum class EJukedMoveState : uint8
{
    Idle, Walk, Sprint, TacSprint, Crouch, Slide, Prone, Dive, Airborne, Mantle
};
```

Slide, Dive and Mantle run as `MOVE_Custom` modes (`ECustomMove`). The rest use `MOVE_Walking` and `MOVE_Falling`, with speed and friction chosen per state. `Airborne` covers jump and fall.

### Transition table (single source of truth)

| From | Allowed to |
|---|---|
| Idle | Walk, Sprint (only with forward input, so it passes through Walk), Crouch, Prone, Airborne |
| Walk | Idle, Sprint, Crouch, Prone, Airborne |
| Sprint | Walk, Idle, TacSprint, Slide, Dive, Airborne, Mantle |
| TacSprint | Sprint, Slide, Dive, Airborne |
| Slide | Crouch, Sprint, Walk (stand), Airborne (jump) |
| Dive | Prone |
| Airborne | Walk, Sprint (landing with sprint held), Crouch, Mantle, Prone (landing from Dive only) |
| Mantle | Walk, Sprint |
| Crouch | Walk, Idle, Prone, Airborne |
| Prone | Crouch, Walk (stand), Airborne. Sprint is not allowed from Prone |

Rules not in the table are rejected. The table lives in one `static const` map in `JukedMovementComponent.cpp`, and `RequestTransition(NewState)` is the only function that changes `CurrentState`. `Slide` and `Dive` accept entry only from `Sprint` or `TacSprint` (steering rule).

Changes from the original sketch: `Idle -> sprint` goes through Walk, `Dive -> stand` becomes Dive -> Prone -> stand, and Jump and fall are merged into `Airborne` so the table stays small.

## Tunables (`UJukedMovementConfig`, all `EditAnywhere`)

Speeds and feel: `BaseSpeed` (450), `SprintMultiplier` (1.4), `TacSprintMultiplier` (1.55), `CrouchMultiplier` (0.55), `ProneMultiplier` (0.25), `ADSMultiplier` (0.6), `SprintStrafeScale` (0.6), `MaxAcceleration` (4096), `BrakingDeceleration` (3072), `GroundFriction` (8), `TurnSpeed` (rotation rate, used only for non-first-person views), `AirControl` (0.5).
Jump: `MinJumpHeight` (60), `MaxJumpHeight` (140) (derives `JumpZVelocity` and hold time from gravity).
Tactical sprint: `TacSprintHoldTime` (0.25), `TacSprintDuration` (3), `TacSprintCooldown` (6).
Slide: `SlideBoostMultiplier` (1.15), `SlideMaxSpeed` (850), `SlideFriction` (0.4), `SlideEndSpeed` (300), `SlideMaxDuration` (1.2).
Dive: `DiveLaunchSpeed` (700), `DiveUpImpulse` (250).
Mantle: `MantleMinHeight` (50), `MantleMaxHeight` (170), `MantleDuration` (0.45), `MantleTraceDistance` (80).

Starting values are guesses. Tune them in `Lvl_MovementBox`.

## Capsule and stance

Capsule half-height: standing 96, crouch/slide 60, prone 34, radius stays 34. Resize in `UpdateCharacterStateBeforeMovement` / `UpdateCharacterStateAfterMovement`. Standing up checks headroom with a capsule sweep, and stays in the lower stance if blocked.

## Input (Enhanced Input)

| Action | Asset | Type | Trigger |
|---|---|---|---|
| Move | `IA_Move` (exists) | Axis2D | Triggered |
| Look | `IA_Look`, `IA_MouseLook` (exist) | Axis2D | Triggered |
| Jump | `IA_Jump` (exists) | Bool | Started/Completed |
| Sprint | `IA_Sprint` (new) | Bool | Started/Completed (hold) |
| Crouch/Slide | `IA_Crouch` (new) | Bool | Started (slide from sprint, otherwise toggle crouch) |
| Prone/Dive | `IA_Prone` (new) | Bool | Started (dive from sprint, otherwise toggle prone) |
| ADS | `IA_ADS` (new) | Bool | Started/Completed |

New assets are added to `IMC_Default`. The character only sets intent flags on the component; the component decides the transition.

## Mantle detection

1. Forward trace from the chest (capsule center) along the facing direction, length `MantleTraceDistance`. A blocking hit gives the wall point and normal.
2. Upward trace from a point above `MantleMaxHeight` over the hit, pointing down (downward sweep). The hit gives ledge height; require `MantleMinHeight <= height <= MantleMaxHeight` and a walkable normal (`WalkableFloorZ`).
3. Capsule overlap test at the ledge top for clearance.
4. If all pass, store start/end and run `MOVE_Custom` Mantle for `MantleDuration` with an ease-in-out curve. Input is ignored during it.

## Networking

CMC predicts position, but custom state does not replicate by default. Plan:
- Add compressed flags (`FLAG_Custom_0..3`) for Sprint, Crouch-intent/Slide, Prone/Dive, ADS, in `FSavedMove_Character::GetCompressedFlags` and `UpdateFromCompressedFlags`.
- Custom move data for the mantle target if it is not derivable from state alone.
- `CanCombineWith`, `Clear`, `SetMoveFor`, `PrepMoveFor` carry the same state, so replays after a correction match.
- Server runs the same detection traces. Timers (tac sprint, slide duration) tick in the movement tick with `DeltaTime` from the move, not wall-clock time.
- No gameplay-affecting RPCs for these states (steering rule).

## Testing

- UE Automation Spec tests under `Source/Juked/Tests/`, in a test world with a flat floor and a ledge.
- Per-state tests drive the component with synthetic input and a fixed `DeltaTime`: each allowed transition, each rejected transition, speed per state, slide decay, dive-to-prone, mantle height bounds.
- A determinism test replays the same input list twice and compares final location and velocity.
- A network test uses the `Automation.RunTests` functional test with `-NetEmulation` or a PIE listen-server with latency, and asserts the correction count is zero in a normal run.
- Run: `UnrealEditor-Cmd.exe Juked.uproject -ExecCmds="Automation RunTests Juked.Movement; Quit" -unattended -nullrhi`.
