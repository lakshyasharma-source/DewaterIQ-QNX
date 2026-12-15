# QNX hackathon submission text

Project title:

DewaterIQ — QNX Foundation for Oilfield Dewatering Automation

Tagline:

Native QNX messaging, telemetry validation and fault monitoring for simulated
oilfield dewatering equipment.

Recommended category:

Open-Source Contribution & Ports

This recommendation is based on the existing open-source C project being
ported and extended for QNX. Publish this package in a new public repository
created during the hackathon period. Reference the upstream URL below.
The supplied package contains no upstream Git history.

Upstream project:

https://github.com/lakshyasharma-source/DewaterIQ

QNX port repository:

https://github.com/lakshyasharma-source/DewaterIQ-QNX

## Inspiration

Dewatering and solids-control equipment produces operating data whose meaning
depends on both equipment trends and data quality. A monitoring component
should distinguish rising load or bearing trends from invalid or stale data.
This prototype explores that distinction using simulated centrifuge operation
and QNX process isolation and messaging.

## What it does

An acquisition process generates synthetic centrifuge, pump and hydraulic
telemetry. A separate QNX monitor receives bounded messages, validates their
contents, applies the existing trend detector, and returns acknowledged event
results. A monotonic-clock freshness watchdog marks an accepted data stream
stale after a configured period without valid samples, then reports recovery
when new valid data arrives.

The equipment data and controller response are simulated. HOLD_DATA_STALE is
a logged advisory state. Physical I/O and actuator integration are future work.

## How we built it

The implementation uses C, QNX SDP 8.0, QNX GCC 12.2.0 and GNU Make. The
target is QNX 8.0.0 x86_64 under QEMU 6.2.0, with Ubuntu 22.04 as the build
host. name_attach/name_open establish the named channel; MsgSend, MsgReceive,
MsgReply and error replies carry the telemetry and acknowledgements.
TimerTimeout and CLOCK_MONOTONIC implement receive waits and sample freshness.

qnx/monitor.c and qnx/acquire.c contain the native QNX process implementation.
qnx/protocol.c provides bounded-message validation, sequence checks and the
freshness state machine. The upstream C simulator, detector and serializer
are retained in embedded/. VS Code build tasks and reproducible build/run
instructions are included.

## Significant updates during this hackathon

The upstream DewaterIQ prototype existed in October 2026. The new work,
prepared and exercised on 15 December 2026, consists of the QNX build,
separate acquisition/monitor processes, native IPC, fixed-size message
protocol, data-validation and sequence checks, freshness timeout/recovery
logic, portable regression tests and the repeatable native QNX demonstration.
The upstream simulation and detector are identified as reused components.

## Challenges

The setup required installing and activating QNX SDP, building a QEMU image,
and adding Ubuntu's bridge utility before booting the guest. The application
port also required separating process-local Record pointers from data sent
through IPC. The extension uses fixed-size strings and numeric fields across
the process boundary. Only an accepted, nonreplayed message refreshes the
last-valid timestamp.

## Accomplishments and validation

The native QNX demo passed. It sent 60 messages, rejected the deliberately
invalid sample at sequence 10, detected the resulting sequence gap, observed
stale data during a 2200 ms pause after sample 25, and recovered at sequence 26.
The observed stale-data age was 1001 ms for a 1000 ms configured threshold.
The monitor reported 59 accepted samples, one rejection, one timeout and one
recovery. The demo retained 59 NDJSON records and printed QNX_DEMO_PASSED after
checking its actual logs.

Portable tests preserve detector events over all 13 scenarios and 780 records.
Additional checks cover malformed messages, NaN/infinity, invalid labels,
repeated sequences, timeout boundaries and recovery. Host AddressSanitizer
and UndefinedBehaviorSanitizer passed with leak detection disabled because
the hosted test environment uses ptrace. Native QNX evidence and host checks
are documented separately.

## What we learned

Portability of the simulator is only one part of the integration. Meaningful
QNX use also requires explicit process boundaries, message ownership, error
replies, timer handling and evidence from the running target.

## What's next

Integrate a hardware acquisition adapter, validate trends against actual
equipment data, calibrate alarm policies with domain experts, and test fault
handling under representative load. QEMU observations do not establish
physical equipment safety or hard real-time latency bounds.

## Built with

C, QNX 8.0, QNX SDP, QNX IPC, QEMU, GCC, GNU Make, Ubuntu, VS Code.

## YouTube metadata

Title:

DewaterIQ QNX 8.0 Demo | Oilfield Dewatering Automation Prototype

Description:

DewaterIQ's QNX extension separates simulated telemetry acquisition and fault
monitoring into two native QNX processes. This demo shows native messaging,
invalid-sample rejection, stale-data detection and recovery on QNX 8.0.0
x86_64 in QEMU.

Observed result: 59 samples accepted, one injected invalid sample rejected,
one timeout and one recovery. The run saves its actual logs and telemetry.

The equipment data is synthetic and the HOLD state is advisory. Hardware
acquisition and physical control integration are future work.

Source code: https://github.com/lakshyasharma-source/DewaterIQ-QNX
Upstream: https://github.com/lakshyasharma-source/DewaterIQ

Record a new video showing the QNX extension and make it Public on YouTube.
Keep it under three minutes. DEMO_VIDEO.md contains the recording sequence.

## Final submission items

Publish the source and MIT LICENSE in a new public repository with README
at its root. Paste that new repository URL into Devpost. Supply the upstream
URL in the porting-category field. Add the new public YouTube demo URL, fill
the remaining required fields and finish the final Submit step.

Official requirements: https://qnx.devpost.com/rules

The verified deadline is 15 December 2026, 2:00 pm EST, equivalent to
16 December 2026, 12:30 am IST.
