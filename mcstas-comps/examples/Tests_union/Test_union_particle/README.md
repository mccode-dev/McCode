# Union Particle Regression

`Test_union_particle` runs nested, rotated Union volumes with a test process,
scattering loggers and absorption loggers that record the particle they receive.
Its `%Test` lines expect the same detector result with either `safe_mode`
setting, with or without a magnetic field. With `safe_mode=1`, the run stops if
a process or surface callback breaks its particle contract. With
`field_test=1`, the test compares spin at the logged absorption time and at the
Union exit against uniform-field precession.

## Callback Migration

The Union callback API is now particle-based, including CPU fallback callbacks
and process/surface templates. External components must update their signatures
to match `union-lib.h`; the former parallel position, wavevector, time and weight
arguments are no longer passed. Process particles are in the process frame;
surface and logger particles are in the master frame. Absorption event particles
retain their full pre-attenuation weight, with absorbed weight passed separately.

`safe_mode=1` stops the simulation with an error when a process or surface
callback changes a standard particle field it may not change: anything but the
RNG state in a query, and anything but velocity/wavevector, weight and RNG state
in scattering callbacks. McStas surface callbacks may also change spin. The
check does not cover instrument USERVARS, writes through pointers or shared
process storage. Loggers, absorption loggers
and conditionals receive the particle as `const` in the master frame, so the
compiler rejects writes to it; safe mode does not apply to them.

Compared with the previous implementation, explicit particle RNG forwarding in
focus and sampling helpers changes seeded trajectories. Reduced representation
conversions can also change rounding. McXtrace propagation now updates phase via
`PROP_DL`, and its previously inactive absorption-event bookkeeping is connected
to the particle-based absorption logger API.
Absorption-distance sampling is skipped when no absorption logger can consume the
event, so changing logger coverage can change subsequent seeded trajectories.
