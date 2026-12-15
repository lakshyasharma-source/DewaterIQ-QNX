# Validation record

Date: 15 December 2026

## Existing simulator on QNX

The project owner cross-compiled the upstream C simulator with QNX qcc and
ran it in QNX 8.0.0 x86_64 under QEMU 6.2.0. The command

    /data/dewateriq_sim --scenario stable --samples 5 --seed 7

produced five schema 1.1 synthetic telemetry records. This runtime observation
applies to the upstream simulator.

## New portable protocol and state checks

The accompanying HOST_TEST_RESULTS.txt records checks executed on a Linux
host with GCC. They cover:

- 780 samples spanning all 13 scenarios, with event equality against the
  unchanged upstream detector.
- Rejection of incorrect message length/header, nonfinite numbers, invalid
  sensor flags, unsafe or unterminated labels and unknown scenario/state labels.
- An invalid sample leaves the last-valid timestamp unchanged.
- Exact freshness boundary, one alarm per stale interval, valid-data recovery,
  duplicate/out-of-order rejection and detector reset for a new sender.
- AddressSanitizer and UndefinedBehaviorSanitizer, with leak detection disabled
  because the hosted environment uses ptrace. See the exact command and result
  in HOST_TEST_RESULTS.txt.

## New native QNX IPC component

The project owner built all three QNX executables with the QNX SDK and ran
the two-process demonstration on the QNX 8.0.0 x86_64 guest on 15 December 2026.
The observed console output is retained in evidence/qnx-build-console.txt and
evidence/qnx-demo-console.txt.

The native demo reported:

- 59 accepted samples and one deliberately invalid sensor sample rejected.
- One skipped sequence identified after the rejection.
- One stale-data observation at an elapsed age of 1001 ms.
- Recovery on sequence 26 after the deliberate acquisition pause.
- One timeout and one recovery in the monitor summary.
- 59 schema 1.1 NDJSON telemetry records saved on the guest.
- QNX_DEMO_PASSED after the script checked the real logs and record count.

This verifies the native name service, MsgSend/MsgReceive/MsgReply and
TimerTimeout path used by the demo. The 1001 ms value is one observed VM run,
not a guaranteed maximum detection latency.

Full target evidence directory:

    /data/dewateriq-run-20261215-151552-770069

The console transcripts are included in this source package. The full files
remain on the owner's guest and can be copied to the source project with:

    mkdir -p evidence
    scp -r root@172.31.1.201:/data/dewateriq-run-20261215-151552-770069 evidence/

Reproduce the check by building with make and running run_demo.sh on QNX.
