#include "protocol.h"
#include "runtime.h"
#include <inttypes.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <unistd.h>

static void usage(const char *program) {
    fprintf(stderr,
        "Usage: %s [--scenario NAME] [--samples N] [--period-ms N]\n"
        " [--seed N] [--pause-after N] [--pause-ms N]\n"
        " [--inject-invalid-at N] [--telemetry-file PATH]\n", program);
}

int main(int argc, char **argv) {
    Scenario scenario = S_BEARING;
    uint32_t samples = 60, period_ms = 100, seed = 7;
    uint32_t pause_after = 0, pause_ms = 2200, invalid_at = 0;
    const char *telemetry_path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (i + 1 >= argc) { usage(argv[0]); return 2; }
        const char *option = argv[i];
        const char *value = argv[++i];
        int invalid = 0;
        if (!strcmp(option, "--scenario"))
            invalid = !scenario_parse(value, &scenario);
        else if (!strcmp(option, "--samples"))
            invalid = diq_uint(value, 1000000, &samples) || !samples;
        else if (!strcmp(option, "--period-ms"))
            invalid = diq_uint(value, 10000, &period_ms) || !period_ms;
        else if (!strcmp(option, "--seed"))
            invalid = diq_uint(value, UINT32_MAX, &seed);
        else if (!strcmp(option, "--pause-after"))
            invalid = diq_uint(value, 1000000, &pause_after);
        else if (!strcmp(option, "--pause-ms"))
            invalid = diq_uint(value, 60000, &pause_ms);
        else if (!strcmp(option, "--inject-invalid-at"))
            invalid = diq_uint(value, 1000000, &invalid_at);
        else if (!strcmp(option, "--telemetry-file"))
            telemetry_path = value;
        else
            invalid = 1;
        if (invalid) { usage(argv[0]); return 2; }
    }
    if ((pause_after && pause_after >= samples) || invalid_at > samples) {
        usage(argv[0]);
        return 2;
    }
    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    if (diq_signals()) { perror("sigaction"); return 1; }
    int coid = name_open(DIQ_SERVICE, 0);
    if (coid == -1) {
        perror("name_open: start diq_monitor first");
        return 1;
    }
    FILE *telemetry = NULL;
    if (telemetry_path && !(telemetry = fopen(telemetry_path, "w"))) {
        perror("telemetry file");
        (void)name_close(coid);
        return 1;
    }
    printf("ACQUIRE_START pid=%ld scenario=%s samples=%" PRIu32
           " period_ms=%" PRIu32 " data_source=synthetic\n",
           (long)getpid(), scenario_name(scenario), samples, period_ms);
    Simulator sim;
    sim_init(&sim, scenario, seed);
    uint32_t accepted = 0, expected_rejections = 0;
    int exit_code = 0;
    for (uint32_t sequence = 1; sequence <= samples && !diq_stopping; ++sequence) {
        if (pause_after && sequence == pause_after + 1U) {
            printf("INJECT_PAUSE after=%" PRIu32 " pause_ms=%" PRIu32 "\n",
                   pause_after, pause_ms);
            if (diq_sleep_ms(pause_ms)) { exit_code = 1; break; }
        }
        Record record;
        sim_step(&sim, &record);
        DiqSample message;
        diq_pack(&message, &record, sequence);
        if (sequence == invalid_at) {
            message.sensor_valid = 0;
            printf("INJECT_INVALID seq=%" PRIu32 "\n", sequence);
        }
        DiqReply reply = {0};
        uint64_t send_timeout_ns = UINT64_C(2000000000);
        uint64_t started_ms = diq_now_ms();
        if (TimerTimeout(CLOCK_MONOTONIC,
                         _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY,
                         NULL, &send_timeout_ns, NULL) == -1) {
            perror("TimerTimeout send");
            exit_code = 1;
            break;
        }
        int result = MsgSend(coid, &message, sizeof(message), &reply, sizeof(reply));
        if (result == -1) {
            if (sequence == invalid_at && errno == EINVAL) {
                ++expected_rejections;
                printf("EXPECTED_REJECTION seq=%" PRIu32 "\n", sequence);
            } else {
                perror("MsgSend");
                exit_code = 1;
                break;
            }
        } else {
            if (sequence == invalid_at ||
                reply.version != DIQ_PROTOCOL_VERSION ||
                reply.sequence != sequence ||
                !memchr(reply.event, '\0', sizeof(reply.event))) {
                fprintf(stderr, "Invalid acknowledgement at seq=%" PRIu32 "\n",
                        sequence);
                exit_code = 1;
                break;
            }
            ++accepted;
            printf("ACK seq=%" PRIu32 " round_trip_ms=%" PRIu64 " event=%s\n",
                   sequence, diq_now_ms() - started_ms, reply.event);
            record.event = reply.event;
            if (telemetry) {
                char run_id[80];
                (void)snprintf(run_id, sizeof(run_id),
                    "qnx-%s-seed%" PRIu32, scenario_name(scenario), seed);
                print_json(telemetry, &record, run_id);
            }
        }
        if (sequence < samples && diq_sleep_ms(period_ms)) {
            exit_code = 1;
            break;
        }
    }
    if (diq_stopping) exit_code = 1;
    if (telemetry) {
        if (ferror(telemetry)) {
            fprintf(stderr, "Telemetry output failed\n");
            exit_code = 1;
        }
        if (fclose(telemetry)) { perror("telemetry close"); exit_code = 1; }
    }
    if (name_close(coid) == -1) { perror("name_close"); exit_code = 1; }
    if (accepted + expected_rejections != samples) exit_code = 1;
    printf("ACQUIRE_SUMMARY accepted=%" PRIu32 " expected_rejections=%" PRIu32 "\n",
           accepted, expected_rejections);
    return exit_code;
}
