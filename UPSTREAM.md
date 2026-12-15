# Upstream provenance

Upstream project: DewaterIQ

Repository: https://github.com/lakshyasharma-source/DewaterIQ

The following files were retrieved from the upstream main branch on
15 December 2026 and copied without source changes:

- embedded/Makefile
- embedded/include/dewateriq.h
- embedded/src/main.c
- embedded/src/simulator.c
- embedded/src/detector.c
- embedded/src/telemetry.c
- LICENSE

These files implement the existing C99 synthetic centrifuge model, trend
detector and bounded schema 1.1 JSON serializer. Their upstream modification
date was 30 October 2026. A source SHA-256 manifest accompanies this package.

New files are the qnx/ IPC component, shared protocol/freshness tests, root
Makefile, runtime demonstration script, VS Code tasks and QNX documentation.
The QNX extension reuses the upstream simulator and detector rather than
claiming those October components as new hackathon work.

No QNX SDK, runtime image, proprietary header, license certificate, API key
or Git metadata is included in this source package.
