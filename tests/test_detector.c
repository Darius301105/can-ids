#include <stdio.h>

#include "detector.h"

static int failures;

#define CHECK(cond)                                                            \
	do {                                                                   \
		if (!(cond)) {                                                 \
			printf("FAILED line %d: %s\n", __LINE__, #cond);       \
			failures++;                                            \
		}                                                              \
	} while (0)

int main(void)
{
	struct detector d;

	detector_init(&d);
	CHECK(!detector_is_armed(&d, 60000));
	CHECK(detector_process(&d, 0x100, false, 8, 60000) == VERDICT_LEARNING);
	CHECK(detector_process(&d, 0x200, false, 8, 69999) == VERDICT_LEARNING);
	CHECK(d.count == 2);

	CHECK(detector_is_armed(&d, 70000));
	CHECK(detector_process(&d, 0x100, false, 8, 70000) == VERDICT_OK);
	CHECK(detector_process(&d, 0x7A1, false, 8, 70001) == VERDICT_UNKNOWN_ID);

	CHECK(detector_process(&d, 0x7A1, false, 8, 70002) == VERDICT_UNKNOWN_ID);

	CHECK(detector_process(&d, 0x100, true, 8, 70003) == VERDICT_UNKNOWN_ID);

	detector_init(&d);
	detector_process(&d, 0x100, false, 8, 0);
	detector_process(&d, 0x100, false, 8, 1);
	CHECK(d.count == 1);

	detector_init(&d);
	for (uint32_t i = 0; i <= DETECTOR_MAX_IDS; i++) {
		detector_process(&d, i, false, 8, 0);
	}
	CHECK(d.count == DETECTOR_MAX_IDS);
	CHECK(d.table_full);

	detector_init(&d);
	detector_process(&d, 0x100, false, 2, 0);
	detector_process(&d, 0x200, false, 4, 1);
	detector_process(&d, 0x200, false, 8, 2);
	CHECK(detector_process(&d, 0x100, false, 2, 10000) == VERDICT_OK);
	CHECK(detector_process(&d, 0x100, false, 8, 10001) == VERDICT_BAD_LENGTH);
	CHECK(detector_process(&d, 0x100, false, 0, 10002) == VERDICT_BAD_LENGTH);

	CHECK(detector_process(&d, 0x200, false, 4, 10003) == VERDICT_OK);
	CHECK(detector_process(&d, 0x200, false, 8, 10004) == VERDICT_OK);

	detector_init(&d);
	for (int64_t t = 0; t < 10000; t += 100) {
		detector_process(&d, 0x100, false, 2, t);
	}
	CHECK(d.max_rate[0] == 10);
	for (int64_t t = 10000; t < 20000; t += 100) {
		CHECK(detector_process(&d, 0x100, false, 2, t) == VERDICT_OK);
	}
	int alerts = 0;
	for (int64_t t = 20000; t < 21000; t += 10) {
		if (detector_process(&d, 0x100, false, 2, t) == VERDICT_HIGH_RATE) {
			alerts++;
		}
	}
	CHECK(alerts > 0);
	for (int64_t t = 22000; t < 24000; t += 100) {
		CHECK(detector_process(&d, 0x100, false, 2, t) == VERDICT_OK);
	}

	detector_init(&d);
	for (int64_t t = 0; t < 10000; t += 100) {
		detector_process(&d, 0x100, false, 2, t);
		detector_process(&d, 0x200, false, 4, t);
	}
	CHECK(d.max_rate[DETECTOR_BUS_SLOT] == 20);
	int floods = 0;
	for (int64_t t = 10000; t < 11000; t++) {
		if (detector_process(&d, 0x000, false, 8, t) == VERDICT_BUS_FLOOD) {
			floods++;
		}
	}
	CHECK(floods > 500);
	CHECK(detector_process(&d, 0x100, false, 2, 12500) == VERDICT_OK);

	if (failures) {
		printf("%d checks failed\n", failures);
	} else {
		printf("All tests passed\n");
	}
	return failures != 0;
}
