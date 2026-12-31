#include "alert.h"

#include <stdio.h>
#include <string.h>

static const char *rule_name(enum verdict rule)
{
	switch (rule) {
	case VERDICT_UNKNOWN_ID:
		return "unknown_id";
	case VERDICT_BAD_LENGTH:
		return "bad_length";
	case VERDICT_HIGH_RATE:
		return "high_rate";
	case VERDICT_BUS_FLOOD:
		return "bus_flood";
	default:
		return "none";
	}
}

static const char *rule_severity(enum verdict rule)
{
	switch (rule) {
	case VERDICT_BAD_LENGTH:
		return "medium";
	case VERDICT_BUS_FLOOD:
		return "critical";
	default:
		return "high";
	}
}

void alert_init(struct alert_group *g)
{
	memset(g, 0, sizeof(*g));
}

void alert_add(struct alert_group *g, enum verdict rule, uint32_t id,
	       bool extended, uint8_t dlc, int64_t now_ms)
{
	struct alert *a = &g->pending[rule];

	a->rule = rule;
	a->id = id;
	a->extended = extended;
	a->dlc = dlc;
	a->time_ms = now_ms;
	a->count++;
}

bool alert_next(struct alert_group *g, int64_t now_ms, struct alert *out)
{
	for (int i = 0; i < ALERT_RULES; i++) {
		if (g->pending[i].count > 0 && now_ms >= g->next_ms[i]) {
			*out = g->pending[i];
			g->pending[i].count = 0;
			g->next_ms[i] = now_ms + ALERT_INTERVAL_MS;
			return true;
		}
	}
	return false;
}

int alert_to_json(const struct alert *a, char *buf, size_t size)
{
	return snprintf(buf, size,
			"{\"rule\":\"%s\",\"severity\":\"%s\",\"can_id\":\"0x%X\","
			"\"extended\":%s,\"dlc\":%u,\"count\":%u,\"uptime_ms\":%u}",
			rule_name(a->rule), rule_severity(a->rule),
			(unsigned int)a->id, a->extended ? "true" : "false",
			(unsigned int)a->dlc, (unsigned int)a->count,
			(unsigned int)a->time_ms);
}
