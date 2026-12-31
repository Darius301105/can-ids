#include <stdio.h>
#include <string.h>

#include "alert.h"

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
	struct alert_group g;
	struct alert a;
	char buf[192];

	alert_init(&g);
	CHECK(!alert_next(&g, 0, &a));

	alert_add(&g, VERDICT_UNKNOWN_ID, 0x7A1, false, 4, 100);
	CHECK(alert_next(&g, 100, &a));
	CHECK(a.count == 1);
	alert_to_json(&a, buf, sizeof(buf));
	CHECK(strcmp(buf, "{\"rule\":\"unknown_id\",\"severity\":\"high\",\"can_id\":\"0x7A1\","
			  "\"extended\":false,\"dlc\":4,\"count\":1,\"uptime_ms\":100}") == 0);

	for (int i = 0; i < 50; i++) {
		alert_add(&g, VERDICT_UNKNOWN_ID, 0x7A1, false, 4, 200 + i);
	}
	CHECK(!alert_next(&g, 300, &a));

	alert_add(&g, VERDICT_BAD_LENGTH, 0x100, false, 5, 300);
	CHECK(alert_next(&g, 300, &a));
	CHECK(a.rule == VERDICT_BAD_LENGTH);

	CHECK(alert_next(&g, 1100, &a));
	CHECK(a.rule == VERDICT_UNKNOWN_ID);
	CHECK(a.count == 50);
	CHECK(!alert_next(&g, 5000, &a));

	a.id = 0x1FFFFFFF;
	a.extended = true;
	a.count = 4294967295u;
	a.time_ms = 4294967295;
	CHECK(alert_to_json(&a, buf, sizeof(buf)) < (int)sizeof(buf));

	a.rule = VERDICT_BUS_FLOOD;
	alert_to_json(&a, buf, sizeof(buf));
	CHECK(strstr(buf, "\"rule\":\"bus_flood\",\"severity\":\"critical\"") != NULL);

	if (failures) {
		printf("%d checks failed\n", failures);
	} else {
		printf("All tests passed\n");
	}
	return failures != 0;
}
