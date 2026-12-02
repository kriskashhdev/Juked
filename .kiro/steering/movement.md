# Movement Steering Rules

- Use CharacterMovementComponent (subclass `UJukedMovementComponent`) for all locomotion.
- Movement must be responsive: high acceleration and high braking/friction.
- Every movement mode exposes its speed modifier as an `EditAnywhere` property. No magic numbers in logic.
- Slide and dive trigger only from the sprint states.
- Mantle detection uses a forward trace and an upward trace.
- Enhanced Input is required for all movement actions. Reuse `IA_Move`, `IA_Jump`, `IA_Look` from `Content/Input`.
- A single state machine governs transitions. No ad-hoc branching on input in `AJukedCharacter`.
- Any state that changes speed, capsule size or velocity must be replicated through CMC saved moves (compressed flags), not through RPCs.
- Units are centimeters and seconds. Test maps: `/Game/Movement/Lvl_MovementBox`.
- Project module is `Juked` (UE 5.9). Follow the existing `AJukedCharacter` style: tabs, `UPROPERTY` categories, Epic copyright header on new files.
