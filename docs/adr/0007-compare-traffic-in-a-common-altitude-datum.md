---
status: accepted
---
# Compare aircraft in a common altitude datum

Use pressure altitudes for both aircraft when available, otherwise use their GNSS altitudes on a common datum. Skip a pair with neither comparison available. Mixing pressure and geometric altitude introduces a weather-dependent error. Separate successive altitude samples before estimating vertical speed so quantization does not read as a climb.

Keep the detector alive across updates to preserve alert hysteresis and climb rate. Use a second engine for guidance bands over the smaller set of urgent targets. Yield between guides so traffic updates can run. Publish a completed set of guides together for an unchanged encounter. Display the span evaluated by the engine so an untested region cannot appear clear.

Prefer the motion a target reports. When it lacks a rate, derive it from its history. Use the longest available legs about a common midpoint to reduce position noise. Mute persists while the table holds a target, with ADS-B and ADS-B-other sharing a mute for an address. Sample all slots at the same instant using one history-ring head. Repeated coordinates from the receiver are identical until a new position arrives. A full table evicts its least recent report.

Use ten seconds of stable recovery guidance. With the three-second DAIDALUS default the way out changed from one second to the next. Keep targets in conflict visible through the altitude filter, and keep a target inside ring-boundary hysteresis on its previous side. When the main detector omits a target, test whether straight flight toward the stationary target could lose well clear before marking it.
