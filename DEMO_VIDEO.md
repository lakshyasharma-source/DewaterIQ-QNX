# Demo video

[![Watch the DewaterIQ QNX demonstration](https://img.youtube.com/vi/thsdzrPmh4c/hqdefault.jpg)](https://youtu.be/thsdzrPmh4c)

- [Watch the public YouTube demo](https://youtu.be/thsdzrPmh4c) (2 minutes 14 seconds).
- [Download the MP4 demonstration](DewaterIQ_QNX_Demo.mp4).

The video shows the native QNX 8.0.0 x86_64/QEMU run, invalid-sample rejection,
stale-data detection and recovery, and the resulting logs and telemetry.
The equipment data is synthetic; the HOLD state is advisory.

## Recording guide

Use this sequence after the native QNX build and run_demo.sh pass.
Target length: 2 minutes 30 seconds.

0:00–0:20 — Problem

"DewaterIQ is an oilfield dewatering automation prototype. Operators need to
distinguish equipment trends from missing or invalid telemetry. This QNX
component separates acquisition and monitoring into independent processes."

0:20–0:45 — Show the implementation

Open qnx/monitor.c and qnx/acquire.c in VS Code. Show MsgReceive, MsgSend,
MsgReply and TimerTimeout. Explain that the existing C equipment model and
detector were reused, while this native IPC and freshness component is new.

0:45–1:05 — Show QNX

Show uname -a in the QNX console. State the exact QNX version and that the
target is x86_64 QEMU. The input represents synthetic centrifuge operation.

1:05–1:55 — Run the real demonstration

Run sh /data/run_demo.sh. Explain the invalid sample and 2.2-second pause.
Show SAMPLE_REJECTED, COMMS_LOSS, RECOVERED and the actual summary. Then show
a bearing_trend_rising entry from the generated monitor.log.

1:55–2:15 — Show evidence

Show the directory containing system.txt, monitor.log, acquire.log and
telemetry.ndjson. Mention the two PIDs shown in the start records and the
59 accepted telemetry records. Use the actual counts from the completed run.

2:15–2:30 — Scope and next step

"This demonstration verifies native QNX messaging and data-freshness recovery
using simulated equipment. The next integration step is a hardware acquisition
adapter with equipment-specific validation."

Do not present host tests as QNX runtime evidence or the logged HOLD advisory
as a physical actuator command. Show the output of the actual target run.
