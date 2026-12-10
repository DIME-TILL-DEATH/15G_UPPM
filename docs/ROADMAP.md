# Roadmap

This roadmap records the proposed work sequence. Items are **not authorization to change or remove behavior**: first review the findings in `HANDOFF.md` with the product owner and mark each item as fix, retain-as-is, redesign, or remove.

## 1. Protocol audit

- Verify frame and datagram header sizes, field offsets, packing and alignment.
- Verify byte order conversions at every receive/transmit boundary.
- Check payload sizes, length units, frame type values, and ACK/FDK/Raw Communication behavior.
- Compare implementation with the authoritative UPPM protocol specification and real device captures.
- Document confirmed wire-format rules and add focused tests for parsing/serialization.

## 2. Ethernet audit

- Review the custom Ethernet receive/transmit path, DMA descriptors, buffers, interrupt handling, and packet ownership.
- Check address comparisons, ARP/IP/UDP parsing, packet length validation, and boundary conditions.
- Define and preserve the minimal protocol subset required by the controlled network.
- Use fixed, preconfigured IP parameters. Optimize for bounded processing and predictable low reaction time; do not implement a full general-purpose Ethernet/TCP/IP stack.
- Verify behavior with packet captures and, when available, target hardware measurements.

## 3. Complete the command path

- Trace command reception through parsing and queue insertion.
- Establish queue initialization, producer/consumer ownership, and concurrency rules.
- Implement or confirm the command executor and hardware-control mapping.
- Define ACK semantics: when an ACK is sent, what it confirms, and how errors are represented.
- Test command-to-action-to-ACK behavior end to end.

## 4. Reliability and robustness

- Review Flash persistence and the `USER_DATA` layout, including erased/uninitialized data, validity checks, write behavior, and recovery.
- Add appropriate validation for untrusted or malformed incoming frames before accessing payload fields.
- Review error handling, DMA buffer exhaustion, descriptor recovery, and interrupt/main-loop shared state.
- Add bounded failure behavior and diagnostics that do not compromise timing.
- Keep only the reliability mechanisms justified by the final agreed product requirements.

## Acceptance criteria for roadmap work

- The expected behavior is agreed before implementation.
- Protocol and network changes are backed by a specification, capture, or explicit product-owner decision.
- No out-of-bounds packet access or unbounded packet-processing path is introduced.
- Build results and test/hardware coverage are reported honestly.
- Each task is delivered in a focused PR.
