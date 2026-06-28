# Moving Platform PoC (Standalone)

This is a standalone DayZ mod proof of concept for a free-walk moving platform.

## What it does

- Spawns a moving platform (`Land_Container_1Bo`) on server start.
- Moves it back and forth between 2 waypoints.
- Uses the same high-level approach as HypeTrain for non-driver passengers: no explicit passenger carry delta and no `LinkToLocalSpaceOf` attachment.
- Relies on engine-side interaction with the moving platform for rider behavior.

## Folder layout

- `addons/moving_platform_poc/config.cpp`
- `addons/moving_platform_poc/MovingPlatformPOC/scripts/5_Mission/MovingPlatformController.c`
- `missions/movingplatformpoc.chernarusplus/init.c`
- `mod.cpp`
- `meta.cpp`

## Quick test notes

1. Pack `addons/moving_platform_poc` into a PBO.
2. Launch with this mod loaded.
3. Run mission folder `movingplatformpoc.chernarusplus`.
4. Platform route defaults to around `4550 168 9600`.

## Tune points

In `MovingPlatformController.c`:

- `startPos`
- `endPos`
- `speedMps`

These are set in `MissionServer.OnInit()`.

## Stable baseline (2026-06-27)

Status: validated in-game as stable for rider camera behavior (jitter fixed).

Baseline deploy hash:

- C856342ECA0321A3DDE056FDE1A3B3665AFAF85C

Baseline architecture rules:

- Keep simulation trigger cadence aligned with HypeTrain:
	- Multiplayer simulation rate 0.1 (10 Hz)
	- Accumulator pattern with one Phase1 call when threshold is reached
	- PostSim flag pattern with paired Phase2 call
- Keep mission-driven trigger OnUpdate pumping both phases.
- Keep transform interpolation active for motion updates.
- Do not reintroduce idle force-pin calls each tick.
- Keep Start and Stop as the only run-state transition API in simulation logic.
- Keep per-trigger simulation binding for multi-system support (no global simulation singleton).

If a future change regresses rider smoothness, restore this baseline first and then iterate.
