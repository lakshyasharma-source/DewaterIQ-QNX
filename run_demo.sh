#!/bin/sh
set -eu
if [ "$(uname -s)" != QNX ]; then
    echo "Run this script inside the QNX VM after copying the two QNX binaries."
    exit 2
fi
cd "$(dirname "$0")"
chmod +x ./diq_monitor ./diq_acquire
diq_demo_dir="/data/dewateriq-run-$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$diq_demo_dir"
diq_monitor_pid=""
diq_cleanup() {
    if [ -n "$diq_monitor_pid" ]; then
        kill "$diq_monitor_pid" 2>/dev/null || :
        wait "$diq_monitor_pid" 2>/dev/null || :
    fi
}
trap diq_cleanup 0
trap 'exit 130' 2
trap 'exit 143' 15
uname -a > "$diq_demo_dir/system.txt"
echo "Starting two QNX processes; evidence: $diq_demo_dir"
./diq_monitor --timeout-ms 1000 --max-messages 60 > "$diq_demo_dir/monitor.log" 2>&1 &
diq_monitor_pid=$!
diq_ready=0
diq_attempt=0
while [ "$diq_attempt" -lt 10 ]; do
    if grep -q '^MONITOR_READY ' "$diq_demo_dir/monitor.log"; then
        diq_ready=1
        break
    fi
    if ! kill -0 "$diq_monitor_pid" 2>/dev/null; then
        cat "$diq_demo_dir/monitor.log"
        exit 1
    fi
    sleep 1
    diq_attempt=$((diq_attempt + 1))
done
if [ "$diq_ready" -ne 1 ]; then
    echo "Monitor did not become ready; see $diq_demo_dir/monitor.log"
    exit 1
fi
echo "Sending 60 bearing-scenario messages; rejecting one invalid sample; pausing for 2.2 seconds."
if ! ./diq_acquire --scenario bearing --samples 60 --period-ms 100 \
    --inject-invalid-at 10 --pause-after 25 --pause-ms 2200 \
    --telemetry-file "$diq_demo_dir/telemetry.ndjson" > "$diq_demo_dir/acquire.log" 2>&1; then
    cat "$diq_demo_dir/acquire.log"
    cat "$diq_demo_dir/monitor.log"
    exit 1
fi
if ! wait "$diq_monitor_pid"; then
    diq_monitor_pid=""
    cat "$diq_demo_dir/monitor.log"
    exit 1
fi
diq_monitor_pid=""
grep -E '^(MONITOR_|SAMPLE_REJECTED|SEQUENCE_GAP|COMMS_LOSS|RECOVERED)' "$diq_demo_dir/monitor.log"
grep -E '^(ACQUIRE_|INJECT_|EXPECTED_)' "$diq_demo_dir/acquire.log"
grep -q '^MONITOR_SUMMARY accepted=59 rejected=1 timeouts=1 recoveries=1$' "$diq_demo_dir/monitor.log"
grep -q '^ACQUIRE_SUMMARY accepted=59 expected_rejections=1$' "$diq_demo_dir/acquire.log"
grep -q 'event=bearing_trend_rising' "$diq_demo_dir/monitor.log"
diq_line_count=$(wc -l < "$diq_demo_dir/telemetry.ndjson")
test "$diq_line_count" -eq 59
echo "QNX_DEMO_PASSED"
echo "QNX_DEMO_PASSED" > "$diq_demo_dir/result.txt"
echo "Logs and 59 telemetry records saved in $diq_demo_dir"
