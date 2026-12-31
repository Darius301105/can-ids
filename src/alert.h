#ifndef ALERT_H
#define ALERT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "detector.h"

#define ALERT_INTERVAL_MS 1000
#define ALERT_RULES       (VERDICT_BUS_FLOOD + 1)

struct alert {
	enum verdict rule;
	uint32_t id;
	bool extended;
	uint8_t dlc;
	uint32_t count;
	int64_t time_ms;
};

struct alert_group {
	struct alert pending[ALERT_RULES];
	int64_t next_ms[ALERT_RULES];
};

void alert_init(struct alert_group *g);

void alert_add(struct alert_group *g, enum verdict rule, uint32_t id,
	       bool extended, uint8_t dlc, int64_t now_ms);

bool alert_next(struct alert_group *g, int64_t now_ms, struct alert *out);

int alert_to_json(const struct alert *a, char *buf, size_t size);

#endif
