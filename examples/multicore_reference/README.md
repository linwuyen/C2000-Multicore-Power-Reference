# Public multicore reference

A portable CPU1 → CPU2 ownership example for a safety-oriented C2000 portfolio.

```text
CPU1 command owner
  sequence + command + reference + flags
                 ↓ checksum / IPC transport
CPU2 applied-state owner
  validate magic, checksum, sequence, command
                 ↓
  apply reference or force safe zero
```

## Demonstrated properties

- one producer owns command sequencing;
- one consumer owns the applied reference;
- frame corruption is detected before application;
- repeated or out-of-order frames are rejected;
- sequence wrap from `0xFFFFFFFF` to `0` is accepted as the next frame;
- unsupported commands fail to safe zero;
- missing commands time out to safe zero;
- an explicit safe-zero command cannot carry a nonzero reference;
- host tests are deterministic and independent of TI libraries.

Run:

```text
cd examples/multicore_reference
make test
```

## Sequence rule

A frame is newer when its sequence is ahead of the last accepted one by 1 to `0x7FFFFFFF`, modulo 2^32. Anything else is stale and forces safe zero.

The consumer cannot tell a restarted producer from a replay. If CPU1 restarts its sequence, the target adapter must detect that reset and call `MulticoreCpu2_init()`, which returns to safe zero, before accepting new frames. Until then, new frames can be rejected as stale.

## Timeout rule

CPU2 calls `MulticoreCpu2_tick()` at a fixed period from its own time base. If no frame is accepted for `timeout_ticks` calls, the output goes to safe zero and `timeout_count` increases. The next fresh frame is applied again; a product that needs a latched fault must add that in its own adapter.

The caller must not run `MulticoreCpu2_tick()` and `MulticoreCpu2_consumeFrame()` concurrently on the same state. The tick period and the limit depend on the target and are not chosen here.

## Mapping to F2838x

A target integration can transport the same semantic frame through IPC flags, Message RAM, FSI, SPI, or another reviewed channel. The target adapter must separately define and validate:

- ABI width, alignment, endianness, and atomic publication;
- producer/consumer ownership;
- memory barriers and notification ordering;
- timeout value, tick source, and missing-pulse behavior;
- boot synchronization and stale Message RAM contents;
- reset behavior of either CPU;
- safe output state when validation fails;
- telemetry acknowledging command vs applied state.

The portable checksum is for accidental corruption and deterministic tests; it is not cryptographic authentication.

## Evidence boundary

This example proves only its portable host behavior on the exact tested commit. It does not claim a CCS CPU1/CPU2 build, IPC timing, board behavior, or production qualification.
