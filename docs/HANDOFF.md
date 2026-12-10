# Engineering handoff

## Baseline

- Repository: `DIME-TILL-DEATH/15G_UPPM`
- Baseline branch: `main`
- Baseline commit: `37f1681011a1a39bff344e3b46ebd3dec4f4db7b` — `fdk and ack frames`, 2026-12-10.
- Target: WCH CH32V307, bare-metal RISC-V firmware.
- Build configuration: see `ARCHITECTURE.md`.

## Product/network constraint

The device belongs to a special-purpose network in which reaction time is critical. The required direction is a compact custom Ethernet implementation with fixed IP configuration and only the network features needed by the device. A full general-purpose Ethernet/TCP/IP stack is unnecessary and is not a target.

Before changing network behavior, confirm the required fixed addresses, subnet/gateway behavior, MAC assumptions, UDP ports, supported frame types, and timing budget with the product owner. Do not add dynamic network configuration or unrelated protocols.

## Current implementation map

- `User/main.c`: startup and main-loop orchestration.
- `User/interfaces/ethernet.c`: application-level Ethernet/UDP handling.
- `NetLib/eth_driver.c`: low-level MAC/DMA driver and Ethernet ISR path.
- `User/interfaces/uart.c`: UART interfaces.
- `User/protocol/frame_parser.c`: protocol frame parsing and generation.
- `User/protocol/command_fifo.c`: command FIFO.
- `User/interfaces/uppm_control.c`: hardware control outputs/timing.
- `User/veeprom.c`: Flash-backed device data.
- `Ld/Link.ld`: memory layout and reserved user-data region.

## Audit findings to triage with product owner

The following are observations from source inspection, not all confirmed product defects. Some may be intentional, obsolete, or outside the intended product scope. Decide for each whether to **fix**, **keep**, **redesign**, or **remove from future implementation** before scheduling code changes.

1. **Array comparison starts at index 1.** The inspected `compareArrays()` loop appeared to skip byte zero. Confirm all call sites and intended comparison semantics; if unintended, correct and test it.
2. **TIM3 FDK scheduling path may be inactive.** A `TIM3_IRQHandler()` exists, but the inspected initialization appeared not to enable the NVIC interrupt (and related interrupt setup was commented). Confirm whether periodic FDK transmission is still required and identify the intended scheduler.
3. **Incoming frame validation is incomplete or unclear.** The parser appeared to cast payload pointers to protocol structures without first proving all required lengths, offsets, signature and field bounds. Confirm the protocol's validation rules and required malformed-packet behavior.
4. **FDK payload contains placeholder values.** `getFdkFramePayload()` appeared to populate multiple status/temperature fields with constants. Confirm which fields must be real measurements, fixed values, reserved, or removed.
5. **VEEPROM/Flash validity and update behavior need review.** The inspected implementation appeared to lack a validity/version/CRC strategy and did not obviously refresh its RAM copy after writes. Confirm actual power-up, erase, write and recovery requirements before changing the format.
6. **Command FIFO lifecycle is unclear.** FIFO initialization, consumer/command execution path, and synchronization between interrupt and main context were not evident in the inspected call paths. Confirm whether the FIFO is still part of the intended architecture and define producer/consumer ownership.
7. **Ethernet receive path needs bounded-buffer review.** The inspected ISR copies a received frame into a fixed-size buffer and caps the recorded length. Verify maximum supported packet size, truncation behavior, descriptor ownership/rearming, and whether the copy in interrupt context meets latency requirements.
8. **Network stack scope needs an explicit boundary.** Existing code contains Ethernet/IP/UDP-related handling, but the final required subset must be specified. Keep fixed addressing and deterministic low-latency behavior; avoid implementing a full general-purpose stack.

## Decisions required before implementation

The product owner should annotate the findings above with one of: **FIX**, **KEEP**, **REDESIGN**, or **REMOVE**. Also clarify:

- Which UPPM frame families and fields are mandatory?
- Which FDK values are actual telemetry, constants, reserved fields, or no longer needed?
- Is periodic FDK transmission required? If yes, what period and jitter are acceptable?
- Is the command FIFO required, or should commands be handled by a different deterministic path?
- What exact Ethernet frame/IP/UDP features and fixed network parameters are required?
- What Flash data must persist across power cycles, and what recovery behavior is expected?

## Next engineering step

Do not start broad refactoring yet. First obtain product-owner decisions on the findings, then update `ROADMAP.md` to reflect the accepted scope. Implement one agreed item at a time on a dedicated branch and submit a PR.
