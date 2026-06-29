# Moving Platform Foundation

DayZ moving-platform base mod in active development.

Current goal:

- provide a stable reusable dependency for mods that need free-walk moving surfaces
- keep physics and server/client behavior aligned with the HypeTrain pattern where that pattern is applicable
- separate route motion, replicated platform presentation, and object carry/inheritance so gondolas, elevators, ferries, and similar systems can build on one core

## Current state

- route-driven moving platform using a singleton simulation manager plus one simulation trigger
- one persistent platform entity per route
- deterministic route registry ordering across restarts
- platform/item behavior aligned closely to HypeTrain for:
  - server simulation cadence
  - client platform presentation
  - dropped/thrown/deployed item inheritance
  - no standing-rider link manager
- current known issue:
  - minor player camera settle jitter can still appear when standing on the platform and snapping look input quickly
  - platform transform jitter is not currently the suspected cause

## Repository layout

- `addons/moving_platform_poc/config.cpp`
- `addons/moving_platform_poc/scripts/3_Game`
- `addons/moving_platform_poc/scripts/4_World`
- `addons/moving_platform_poc/scripts/5_Mission`
- `missions/movingplatformpoc.chernarusplus`

## Architecture direction

Core layers to preserve as this expands into a dependency mod:

- motion solver
  - route/path traversal, dwell handling, direction, velocity
- simulation manager
  - route ownership, runtime registration, restart-safe persistence/bootstrap
- platform entity
  - replicated state, client presentation, object linking/unlinking for supported item flows
- interaction adapters
  - item throw, deploy, hologram, placement, mission bootstrap

## Near-term expansion

- replace PoC-specific route setup with cleaner route definitions/config entry points
- expose a library-facing API for route registration and platform spawning
- support multiple platform archetypes without changing core simulation code
- keep mission runtime state and debug artifacts out of git

## Dev notes

- source tree is rooted at `P:\y\movingplatformpoc`
- this repo is intended to work both as unpacked dev scripts and as packed addon content
- DayZ debug-port path resolution should use `P:\` as the data root for local unpacked development
