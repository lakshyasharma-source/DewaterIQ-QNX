#include "protocol.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int reject(DiqMonitor *state, char *reason, size_t cap, const char *why) {
    state->rejected++;
    if (reason && cap) (void)snprintf(reason, cap, "%s", why);
    return -1;
}

static int label_valid(const char *s, size_t capacity) {
    const char *end = memchr(s, '\0', capacity);
    if (!end || end == s) return 0;
    for (const char *p = s; p != end; ++p) {
        unsigned char c = (unsigned char)*p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
    }
    return 1;
}

void diq_pack(DiqSample *out, const Record *in, uint32_t sequence) {
    memset(out, 0, sizeof(*out));
    out->type = DIQ_MSG_SAMPLE;
    out->version = DIQ_PROTOCOL_VERSION;
    out->length = (uint32_t)sizeof(*out);
    out->sequence = sequence;
    out->tick = in->tick;
    out->sensor_valid = in->sensor_valid;
    out->controller_saturated = in->controller_saturated;
    out->rpm = in->rpm;
    out->flow = in->flow;
    out->amps = in->amps;
    out->torque_pct = in->torque_pct;
    out->vibration = in->vibration;
    out->bearing_temp = in->bearing_temp;
    out->source_level = in->source_level;
    (void)snprintf(out->scenario, sizeof(out->scenario), "%s", in->scenario);
    (void)snprintf(out->drive, sizeof(out->drive), "%s", in->drive);
    (void)snprintf(out->quality, sizeof(out->quality), "%s", in->quality);
    (void)snprintf(out->fault, sizeof(out->fault), "%s", in->fault);
}

int diq_accept(DiqMonitor *s, const DiqSample *p, size_t bytes,
               uint32_t sender, uint64_t now_ms, DiqReply *reply,
               char *reason, size_t cap) {
    if (bytes != sizeof(*p))
        return reject(s, reason, cap, "message_length");
    if (p->type != DIQ_MSG_SAMPLE || p->version != DIQ_PROTOCOL_VERSION ||
        p->length != sizeof(*p))
        return reject(s, reason, cap, "protocol_header");
    if (!p->sequence || p->tick <= 0)
        return reject(s, reason, cap, "sequence_or_tick");
    if (s->has_data && sender == s->sender && p->sequence <= s->last_sequence)
        return reject(s, reason, cap, "duplicate_or_out_of_order");
    if (p->sensor_valid != 1 ||
        (p->controller_saturated != 0 && p->controller_saturated != 1))
        return reject(s, reason, cap, "sensor_invalid");
    if (!isfinite(p->rpm) || !isfinite(p->flow) || !isfinite(p->amps) ||
        !isfinite(p->torque_pct) || !isfinite(p->vibration) ||
        !isfinite(p->bearing_temp) || !isfinite(p->source_level))
        return reject(s, reason, cap, "nonfinite_value");
    if (!label_valid(p->scenario, sizeof(p->scenario)) ||
        !label_valid(p->drive, sizeof(p->drive)) ||
        !label_valid(p->quality, sizeof(p->quality)) ||
        !label_valid(p->fault, sizeof(p->fault)))
        return reject(s, reason, cap, "invalid_label");
    Scenario scenario;
    if (!scenario_parse(p->scenario, &scenario))
        return reject(s, reason, cap, "unknown_scenario");
    if (strcmp(p->drive, "running") && strcmp(p->drive, "fault"))
        return reject(s, reason, cap, "unknown_drive_state");
    if (strcmp(p->quality, "acceptable") && strcmp(p->quality, "wet") &&
        strcmp(p->quality, "unknown"))
        return reject(s, reason, cap, "unknown_quality");

    /* Reconstruct only the fields used by the unchanged upstream detector. */
    Record r = {0};
    r.tick = p->tick;
    r.rpm = p->rpm;
    r.flow = p->flow;
    r.amps = p->amps;
    r.torque_pct = p->torque_pct;
    r.vibration = p->vibration;
    r.bearing_temp = p->bearing_temp;
    r.source_level = p->source_level;
    r.sensor_valid = p->sensor_valid;
    r.controller_saturated = p->controller_saturated;
    r.scenario = p->scenario;
    r.drive = p->drive;
    r.quality = p->quality;
    r.fault = p->fault;
    if (!s->has_data || sender != s->sender)
        memset(&s->detector, 0, sizeof(s->detector));

    memset(reply, 0, sizeof(*reply));
    reply->version = DIQ_PROTOCOL_VERSION;
    reply->sequence = p->sequence;
    reply->recovered = (uint32_t)s->link_lost;
    (void)snprintf(reply->event, sizeof(reply->event), "%s",
                   detect_event(&s->detector, &r));
    if (s->link_lost) s->recoveries++;
    s->link_lost = 0;
    s->has_data = 1;
    s->sender = sender;
    s->last_sequence = p->sequence;
    s->last_valid_ms = now_ms;
    s->accepted++;
    if (reason && cap) reason[0] = '\0';
    return 0;
}

int diq_check_timeout(DiqMonitor *s, uint64_t now_ms, uint32_t timeout_ms) {
    if (!s->has_data || s->link_lost || now_ms < s->last_valid_ms ||
        now_ms - s->last_valid_ms < timeout_ms) return 0;
    s->link_lost = 1;
    s->timeouts++;
    return 1;
}

uint32_t diq_wait_ms(const DiqMonitor *s, uint64_t now_ms,
                     uint32_t timeout_ms) {
    const uint32_t poll_ms = 250;
    if (!s->has_data || s->link_lost || now_ms < s->last_valid_ms)
        return poll_ms;
    uint64_t elapsed = now_ms - s->last_valid_ms;
    if (elapsed >= timeout_ms) return 1;
    uint64_t remaining = timeout_ms - elapsed;
    return remaining < poll_ms ? (uint32_t)remaining : poll_ms;
}
