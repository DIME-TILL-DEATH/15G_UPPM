# Agent instructions

These instructions define the working contract for automated agents and the development harness in this repository.

## Project constraints

- Target: **WCH CH32V307**, RISC-V, bare-metal firmware.
- This is not an OS application. Do not introduce an RTOS, scheduler, heap-heavy framework, or OS dependency without explicit approval.
- Preserve the existing Eclipse CDT / GNU MCU Eclipse project configuration unless a task explicitly requires changing it.
- Follow the checked-in toolchain configuration: `riscv-none-embed-`, RV32IMAC extensions, size optimization (`-Os`), and `Ld/Link.ld`.
- Treat hardware behavior, interrupt latency, memory use, and deterministic execution as first-class requirements.

## Ethernet requirements

- The target environment is a controlled special-purpose network with fixed IP configuration and strict reaction-time requirements.
- Prefer a compact, purpose-built Ethernet/IP implementation supporting only the traffic this device actually needs.
- Do not expand toward a full general-purpose TCP/IP stack. Do not add DHCP, DNS, TCP, IPv6, or dynamic addressing without explicit approval.
- Keep packet processing bounded and predictable. Avoid unnecessary copies, allocations, retries, and protocol work.
- Never change IP addresses, masks, gateways, MAC handling, UDP ports, frame layouts, or timing assumptions based only on guesswork. Confirm requirements first.

## Safe change policy

1. Read the relevant source, headers, call sites, interrupt paths, and build settings before editing.
2. Establish the current behavior and expected hardware/protocol behavior. Do not infer the wire format from C structs alone.
3. Preserve protocol compatibility and existing hardware pin/timer assignments unless the task explicitly authorizes a change.
4. Validate packet lengths, offsets, byte order, buffer bounds, and concurrency when touching communications code.
5. Keep interrupt handlers short. Do not add blocking work, logging-heavy code, or unbounded loops to ISRs.
6. Be conservative with Flash writes and linker memory regions. Respect the reserved `USER_DATA` region and stack allocation.
7. Do not silently remove features or implement speculative roadmap items. The product owner must confirm which findings are defects, intentional behavior, or features to retire.
8. Keep changes narrowly scoped. Avoid unrelated formatting or refactoring.

## Workflow and delivery

- Work on a dedicated branch; do not commit directly to `main`.
- Use descriptive branch names (for example, `fix/udp-bounds`, `refactor/ethernet-minimal`, `doc/protocol`).
- Make focused commits with clear messages.
- For code changes, run the available build and relevant checks. If the toolchain or hardware is unavailable, state that explicitly; never claim an unrun build or hardware test passed.
- Review the diff for unintended changes, then open a Pull Request targeting `main`.
- PR descriptions must state scope, rationale, tests actually run, hardware validation status, and any unresolved risks.
- Do not merge a PR unless explicitly requested.

## Harness expectations

The development harness should make the following easy and repeatable:

- inspect repository state and current branch before editing;
- read these instructions plus `ROADMAP.md` and `HANDOFF.md`;
- build with the repository's configured WCH/RISC-V toolchain when available;
- run static checks or focused host-side tests where practical;
- report exact commands, results, limitations, and changed files;
- create a branch and PR for each coherent task.
