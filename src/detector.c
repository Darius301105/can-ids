#include "detector.h"
 
#include <string.h>
 
static uint32_t make_key(uint32_t id, bool extended)
{
	return extended ? (id | 0x80000000u) : id;
}
 
static int find(const struct detector *d, uint32_t key)
{
	for (size_t i = 0; i < d->count; i++) {
		if (d->known[i] == key) {
			return (int)i;
		}
	}
	return -1;
}
 
static uint32_t count_in_window(struct detector *d, int idx, int64_t now_ms)
{
	if (now_ms - d->window_start[idx] >= DETECTOR_WINDOW_MS) {
		d->window_start[idx] = now_ms;
		d->window_count[idx] = 0;
	}
	d->window_count[idx]++;
	return d->window_count[idx];
}
 
void detector_init(struct detector *d)
{
	memset(d, 0, sizeof(*d));
}
 
bool detector_is_armed(const struct detector *d, int64_t now_ms)
{
	return d->started && (now_ms - d->start_ms) >= DETECTOR_LEARN_MS;
}
 
enum verdict detector_process(struct detector *d, uint32_t id, bool extended,
			      uint8_t dlc, int64_t now_ms)
{
	uint32_t key = make_key(id, extended);
	int idx = find(d, key);
 
	if (!d->started) {
		d->started = true;
		d->start_ms = now_ms;
	}
 
	uint32_t bus_rate = count_in_window(d, DETECTOR_BUS_SLOT, now_ms);
 
	if (!detector_is_armed(d, now_ms)) {
		if (bus_rate > d->max_rate[DETECTOR_BUS_SLOT]) {
			d->max_rate[DETECTOR_BUS_SLOT] = bus_rate;
		}
 
		if (idx < 0) {
			if (d->count >= DETECTOR_MAX_IDS) {
				d->table_full = true;
				return VERDICT_LEARNING;
			}
			idx = (int)d->count++;
			d->known[idx] = key;
		}
 
		d->dlc_seen[idx] |= 1u << dlc;
 
		if (count_in_window(d, idx, now_ms) > d->max_rate[idx]) {
			d->max_rate[idx] = d->window_count[idx];
		}
 
		return VERDICT_LEARNING;
	}
 
	if (bus_rate > 2 * d->max_rate[DETECTOR_BUS_SLOT] + 200) {
		return VERDICT_BUS_FLOOD;
	}
 
	if (idx < 0) {
		return VERDICT_UNKNOWN_ID;
	}
 
	uint32_t rate = count_in_window(d, idx, now_ms);
 
	if ((d->dlc_seen[idx] & (1u << dlc)) == 0) {
		return VERDICT_BAD_LENGTH;
	}
 
	if (rate > d->max_rate[idx] + d->max_rate[idx] / 2 + 2) {
		return VERDICT_HIGH_RATE;
	}
 
	return VERDICT_OK;
}
 