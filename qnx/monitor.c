#include "protocol.h"
#include "runtime.h"
#include <inttypes.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/iomsg.h>
#include <sys/neutrino.h>
#include <unistd.h>

int main(int argc, char **argv) {
    uint32_t timeout_ms = 1000, max_messages = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--timeout-ms") && i + 1 < argc) {
            if (diq_uint(argv[++i], 60000, &timeout_ms) || !timeout_ms) return 2;
        } else if (!strcmp(argv[i], "--max-messages") && i + 1 < argc) {
            if (diq_uint(argv[++i], 1000000, &max_messages)) return 2;
        } else {
            fprintf(stderr, "Usage: %s [--timeout-ms 1000] [--max-messages N]\n",
                    argv[0]);
            return 2;
        }
    }
    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    if (diq_signals()) { perror("sigaction"); return 1; }
    name_attach_t *attach = name_attach(NULL, DIQ_SERVICE, 0);
    if (!attach) {
        perror("name_attach dewateriq_monitor");
        return 1;
    }
    printf("MONITOR_READY pid=%ld channel=%d timeout_ms=%" PRIu32
           " data_source=synthetic\n", (long)getpid(), attach->chid, timeout_ms);

    DiqMonitor state = {0};
    uint32_t received = 0;
    int exit_code = 0;
    while (!diq_stopping && (!max_messages || received < max_messages)) {
        uint64_t now_ms = diq_now_ms();
        if (diq_check_timeout(&state, now_ms, timeout_ms)) {
            printf("COMMS_LOSS age_ms=%" PRIu64
                   " state=STALE advisory=HOLD_DATA_STALE\n",
                   now_ms - state.last_valid_ms);
        }
        uint64_t wait_ns =
            (uint64_t)diq_wait_ms(&state, now_ms, timeout_ms) * UINT64_C(1000000);
        union {
            uint16_t type;
            struct _pulse pulse;
            DiqSample sample;
        } message = {0};
        struct _msg_info info = {0};
        /* Arm immediately before MsgReceive: intervening kernel calls can
         * disarm a TimerTimeout timeout. */
        if (TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE,
                         NULL, &wait_ns, NULL) == -1) {
            perror("TimerTimeout receive");
            exit_code = 1;
            break;
        }
        rcvid_t rcvid = MsgReceive(attach->chid, &message, sizeof(message), &info);
        if (rcvid == -1) {
            if (errno == ETIMEDOUT || errno == EINTR) continue;
            perror("MsgReceive");
            exit_code = 1;
            break;
        }
        if (rcvid == 0) {
            if (message.pulse.code == _PULSE_CODE_DISCONNECT)
                (void)ConnectDetach(message.pulse.scoid);
            /* Requests are always replied to before the next receive. Thus
             * an unblock pulse cannot refer to a retained pending request. */
            continue;
        }
        if (message.type == _IO_CONNECT) {
            (void)MsgReply(rcvid, EOK, NULL, 0);
            continue;
        }
        if (message.type <= _IO_MAX) {
            (void)MsgError(rcvid, ENOSYS);
            continue;
        }
        ++received;
        now_ms = diq_now_ms();
        /* Check before accepting a late queued sample as well as after
         * receive timeouts, so a late sample cannot conceal a stale gap. */
        if (diq_check_timeout(&state, now_ms, timeout_ms)) {
            printf("COMMS_LOSS age_ms=%" PRIu64
                   " state=STALE advisory=HOLD_DATA_STALE\n",
                   now_ms - state.last_valid_ms);
        }
        DiqReply reply;
        char reason[80];
        uint32_t previous = state.last_sequence;
        uint32_t previous_sender = state.sender;
        int had_data = state.has_data;
        size_t received_bytes = info.msglen == info.srcmsglen
                                ? (size_t)info.srcmsglen : 0;
        if (diq_accept(&state, &message.sample, received_bytes,
                       (uint32_t)info.pid, now_ms, &reply,
                       reason, sizeof(reason)) == -1) {
            printf("SAMPLE_REJECTED reason=%s last_valid_seq=%" PRIu32 "\n",
                   reason, state.last_sequence);
            if (MsgError(rcvid, EINVAL) == -1) perror("MsgError");
            continue;
        }
        if (reply.recovered)
            printf("RECOVERED seq=%" PRIu32 " state=FRESH\n", reply.sequence);
        if (had_data && previous_sender == state.sender &&
            reply.sequence - previous > 1U)
            printf("SEQUENCE_GAP skipped=%" PRIu32 "\n",
                   reply.sequence - previous - 1U);
        printf("SAMPLE seq=%" PRIu32 " scenario=%s flow=%.1f rpm=%.1f "
               "vib=%.2f temp=%.1f event=%s\n", reply.sequence,
               message.sample.scenario, message.sample.flow, message.sample.rpm,
               message.sample.vibration, message.sample.bearing_temp,
               reply.event);
        if (MsgReply(rcvid, EOK, &reply, sizeof(reply)) == -1)
            perror("MsgReply");
    }
    printf("MONITOR_SUMMARY accepted=%" PRIu64 " rejected=%" PRIu64
           " timeouts=%" PRIu64 " recoveries=%" PRIu64 "\n",
           state.accepted, state.rejected, state.timeouts, state.recoveries);
    if (name_detach(attach, 0) == -1) { perror("name_detach"); exit_code = 1; }
    return exit_code;
}
