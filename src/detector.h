#ifndef DETECTOR_H
#define DETECTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DETECTOR_MAX_IDS  128
#define DETECTOR_LEARN_MS 10000
#define DETECTOR_WINDOW_MS 1000
#define DETECTOR_BUS_SLOT DETECTOR_MAX_IDS

enum verdict {
	VERDICT_LEARNING,
	VERDICT_OK,
	VERDICT_UNKNOWN_ID,
	VERDICT_BAD_LENGTH,
	VERDICT_HIGH_RATE,
	VERDICT_BUS_FLOOD,
};

struct detector {
	uint32_t known[DETECTOR_MAX_IDS];
	uint16_t dlc_seen[DETECTOR_MAX_IDS];
	int64_t window_start[DETECTOR_MAX_IDS + 1];
	uint32_t window_count[DETECTOR_MAX_IDS + 1];
	uint32_t max_rate[DETECTOR_MAX_IDS + 1];
	size_t count;
	bool started;
	bool table_full;
	int64_t start_ms;
};

void detector_init(struct detector *d);

enum verdict detector_process(struct detector *d, uint32_t id, bool extended,
			      uint8_t dlc, int64_t now_ms);

bool detector_is_armed(const struct detector *d, int64_t now_ms);

#endif
