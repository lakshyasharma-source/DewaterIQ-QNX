#ifndef DIQ_QNX_PROTOCOL_H
#define DIQ_QNX_PROTOCOL_H

#include "dewateriq.h"
#include <stddef.h>
#include <stdint.h>

#define DIQ_SERVICE "dewateriq_monitor"
#define DIQ_MSG_SAMPLE UINT16_C(0x5001)
#define DIQ_PROTOCOL_VERSION UINT16_C(1)

/* Local IPC between binaries built for the same QNX ABI. No pointers cross
 * the process boundary. Length/version are checked before use. */
typedef struct {
    uint16_t type, version;
    uint32_t length, sequence;
    int32_t tick, sensor_valid, controller_saturated;
    double rpm, flow, amps, torque_pct, vibration, bearing_temp, source_level;
    char scenario[32], drive[16], quality[16], fault[32];
} DiqSample;

typedef struct {
    uint32_t version, sequence, recovered;
    char event[64];
} DiqReply;

typedef struct {
    Detector detector;
    uint64_t last_valid_ms, accepted, rejected, timeouts, recoveries;
    uint32_t last_sequence, sender;
    int has_data, link_lost;
} DiqMonitor;

void diq_pack(DiqSample *out, const Record *in, uint32_t sequence);
int diq_accept(DiqMonitor *state, const DiqSample *sample, size_t bytes,
               uint32_t sender, uint64_t now_ms, DiqReply *reply,
               char *reason, size_t reason_capacity);
int diq_check_timeout(DiqMonitor *state, uint64_t now_ms, uint32_t timeout_ms);
uint32_t diq_wait_ms(const DiqMonitor *state, uint64_t now_ms,
                     uint32_t timeout_ms);

#endif
