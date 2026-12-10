# Project architecture

## Overview

15G_UPPM is a bare-metal embedded firmware project for the **WCH CH32V307** RISC-V microcontroller. It is firmware running directly on the MCU, not an application for a general-purpose operating system; no RTOS is assumed by the current project.

The repository is configured as an **Eclipse CDT / GNU MCU Eclipse** project and contains WCH-specific project and peripheral support. Main functional areas currently present in the source tree:

- Ethernet networking and UDP packet handling;
- UART interfaces;
- the project-specific UPPM protocol;
- Flash-backed persistent device data;
- hardware control and timing-related code.

The UPPM protocol code handles several frame families, notably **Command**, **FDK**, and **Raw Communication** frames (including their acknowledgement/response variants).

## Build configuration

The checked-in `.cproject` currently specifies:

| Setting | Configured value |
|---|---|
| IDE/project format | Eclipse CDT / GNU MCU Eclipse |
| Compiler toolchain | GNU MCU RISC-V GCC |
| Tool prefix | `riscv-none-embed-` |
| ISA configuration | RV32I with M, A and C extensions (RV32IMAC) |
| Optimization | Size (`-Os`) |
| Linker script | `Ld/Link.ld` |

The linker script declares the following memory regions:

| Region | Declared size |
|---|---:|
| FLASH | 254 KiB |
| USER_DATA | 2 KiB |
| RAM | 64 KiB |
| Stack reservation | 2 KiB |

These are linker-script declarations, not a measured report of the final linked image. Confirm the exact MCU variant and memory map against the board and device datasheet before changing them.

## Ethernet design constraint

The device operates in a **special-purpose, controlled network** where reaction time and predictable latency are priorities. The intended networking solution is a **small custom Ethernet/IP implementation with fixed, preconfigured IP parameters** and only the protocols/features actually required by this device.

A full general-purpose Ethernet/TCP/IP stack is not a goal. Avoid adding DHCP, DNS, TCP, IPv6, dynamic network configuration, or broad protocol support unless a concrete system requirement is approved. Keep packet handling bounded and deterministic, minimize unnecessary processing and copying, and document the exact supported Ethernet frame types, IP/UDP behavior, addressing and ports.

This is an architectural requirement for future work; it does not mean every desired optimization or limitation has already been fully implemented in the current code.

## Repository baseline

At the time these notes were prepared, `main` pointed to commit:

- `37f1681011a1a39bff344e3b46ebd3dec4f4db7b`
- `fdk and ack frames`
- 2026-12-10 (commit timestamp: 09:10:06 UTC)

The source and build configuration should be treated as the source of truth. This document is a concise orientation, not a complete protocol specification.
