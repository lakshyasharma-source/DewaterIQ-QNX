#include "protocol.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

static DiqSample good_sample(uint32_t sequence) {
    Simulator simulator;
    Record record;
    sim_init(&simulator, S_STABLE, 7);
    sim_step(&simulator, &record);
    DiqSample sample;
    diq_pack(&sample, &record, sequence);
    return sample;
}

static void test_detector_preserved(void) {
    int saw_bearing = 0, saw_power = 0;
    for (int scenario = 0; scenario < S_COUNT; ++scenario) {
        Simulator simulator;
        Detector baseline = {0};
        DiqMonitor state = {0};
        sim_init(&simulator, (Scenario)scenario, 7);
        for (uint32_t seq = 1; seq <= 60; ++seq) {
            Record record;
            sim_step(&simulator, &record);
            const char *expected = detect_event(&baseline, &record);
            DiqSample sample;
            DiqReply reply;
            char reason[80];
            diq_pack(&sample, &record, seq);
            CHECK(diq_accept(&state, &sample, sizeof(sample), 123,
                             (uint64_t)seq * 100, &reply,
                             reason, sizeof(reason)) == 0);
            CHECK(!strcmp(reply.event, expected));
            CHECK(reply.sequence == seq && !reply.recovered);
            if (!strcmp(expected, "bearing_trend_rising")) saw_bearing = 1;
            if (!strcmp(expected, "drive_fault_observed")) saw_power = 1;
        }
        CHECK(state.accepted == 60 && state.rejected == 0);
    }
    CHECK(saw_bearing && saw_power);
    puts("PASS: all 13 scenarios x 60 records preserve upstream detector events");
}

static void test_invalid_does_not_refresh(void) {
    DiqMonitor state = {0};
    DiqSample good = good_sample(1), bad;
    DiqReply reply;
    char reason[80];
    CHECK(diq_accept(&state, &good, sizeof(good), 11, 100,
                     &reply, reason, sizeof(reason)) == 0);
#define REJECT_BAD(message, bytes) do { \
    CHECK(diq_accept(&state, &(message), (bytes), 11, 1099, \
                     &reply, reason, sizeof(reason)) == -1); \
    CHECK(state.last_valid_ms == 100 && state.last_sequence == 1); \
    CHECK(state.accepted == 1 && reason[0]); \
} while (0)
    bad = good_sample(2);
    REJECT_BAD(bad, sizeof(bad) - 1);
    REJECT_BAD(bad, sizeof(bad) + 1);
    bad.version++; REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); bad.type = 0; REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); bad.length--; REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(0); REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); bad.tick = 0; REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); bad.sensor_valid = 0; REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); bad.controller_saturated = 2; REJECT_BAD(bad, sizeof(bad));
#define REJECT_NONFINITE(field) do { \
    bad = good_sample(2); bad.field = NAN; REJECT_BAD(bad, sizeof(bad)); \
    bad = good_sample(2); bad.field = INFINITY; REJECT_BAD(bad, sizeof(bad)); \
} while (0)
    REJECT_NONFINITE(rpm);
    REJECT_NONFINITE(flow);
    REJECT_NONFINITE(amps);
    REJECT_NONFINITE(torque_pct);
    REJECT_NONFINITE(vibration);
    REJECT_NONFINITE(bearing_temp);
    REJECT_NONFINITE(source_level);
    bad = good_sample(2); memset(bad.fault, 'x', sizeof(bad.fault));
    REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); (void)snprintf(bad.fault, sizeof(bad.fault), "bad\"label");
    REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); (void)snprintf(bad.scenario, sizeof(bad.scenario), "unknown");
    REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); (void)snprintf(bad.drive, sizeof(bad.drive), "unrecognized");
    REJECT_BAD(bad, sizeof(bad));
    bad = good_sample(2); (void)snprintf(bad.quality, sizeof(bad.quality), "unrecognized");
    REJECT_BAD(bad, sizeof(bad));
    CHECK(state.rejected == 28);
    CHECK(diq_check_timeout(&state, 1099, 1000) == 0);
    CHECK(diq_check_timeout(&state, 1100, 1000) == 1);
    CHECK(state.link_lost && state.timeouts == 1);
    bad = good_sample(2); bad.sensor_valid = 0;
    REJECT_BAD(bad, sizeof(bad));
    CHECK(state.link_lost && state.recoveries == 0);
    puts("PASS: malformed/nonfinite/invalid frames never refresh freshness or recover link");
#undef REJECT_BAD
#undef REJECT_NONFINITE
}

static void test_timeout_recovery_and_sequence(void) {
    DiqMonitor state = {0};
    DiqReply reply;
    char reason[80];
    DiqSample sample = good_sample(1);
    CHECK(!diq_check_timeout(&state, 100000, 1000));
    CHECK(diq_wait_ms(&state, 100000, 1000) == 250);
    CHECK(diq_accept(&state, &sample, sizeof(sample), 101, 1000,
                     &reply, reason, sizeof(reason)) == 0);
    CHECK(!diq_check_timeout(&state, 1999, 1000));
    CHECK(diq_wait_ms(&state, 1999, 1000) == 1);
    CHECK(diq_check_timeout(&state, 2000, 1000));
    CHECK(!diq_check_timeout(&state, 3000, 1000));
    CHECK(diq_accept(&state, &sample, sizeof(sample), 101, 3000,
                     &reply, reason, sizeof(reason)) == -1);
    CHECK(state.link_lost && state.recoveries == 0);
    sample = good_sample(3);
    CHECK(diq_accept(&state, &sample, sizeof(sample), 101, 3100,
                     &reply, reason, sizeof(reason)) == 0);
    CHECK(reply.recovered && state.recoveries == 1 && !state.link_lost);
    sample = good_sample(2);
    CHECK(diq_accept(&state, &sample, sizeof(sample), 101, 3200,
                     &reply, reason, sizeof(reason)) == -1);
    CHECK(state.last_sequence == 3 && state.last_valid_ms == 3100);
    sample = good_sample(1);
    CHECK(diq_accept(&state, &sample, sizeof(sample), 102, 3300,
                     &reply, reason, sizeof(reason)) == 0);
    CHECK(!reply.recovered && state.last_sequence == 1);
    CHECK(state.detector.count == 1);
    puts("PASS: timeout boundary, one-shot alarm, recovery, replay rejection and new sender");
}

int main(void) {
    test_detector_preserved();
    test_invalid_does_not_refresh();
    test_timeout_recovery_and_sequence();
    printf("HOST_TESTS_PASSED message_bytes=%zu reply_bytes=%zu\n",
           sizeof(DiqSample), sizeof(DiqReply));
    return 0;
}
