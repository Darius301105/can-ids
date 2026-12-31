#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "detector.h"

#define MAX_SECONDS 100000
#define RULES       (VERDICT_BUS_FLOOD + 1)

static const char *const rule_names[RULES] = {
	[VERDICT_UNKNOWN_ID] = "unknown_id",
	[VERDICT_BAD_LENGTH] = "bad_length",
	[VERDICT_HIGH_RATE] = "high_rate",
	[VERDICT_BUS_FLOOD] = "bus_flood",
};

struct row {
	double time;
	uint32_t id;
	bool extended;
	uint8_t dlc;
	bool attack;
};

static bool read_row(FILE *f, struct row *r)
{
	char line[256];

	while (fgets(line, sizeof(line), f)) {
		char id[16];
		char data[160];
		int attack;

		if (sscanf(line, "%lf,%15[0-9A-Fa-f],%159[0-9A-Fa-f],%d",
			   &r->time, id, data, &attack) != 4) {
			data[0] = '\0';
			if (sscanf(line, "%lf,%15[0-9A-Fa-f],,%d",
				   &r->time, id, &attack) != 3) {
				continue;
			}
		}
		r->id = (uint32_t)strtoul(id, NULL, 16);
		r->extended = strlen(id) > 3;
		r->dlc = (uint8_t)(strlen(data) / 2);
		r->attack = attack != 0;
		return true;
	}
	return false;
}

static FILE *open_or_exit(const char *path)
{
	FILE *f = fopen(path, "r");

	if (f == NULL) {
		perror(path);
		exit(1);
	}
	return f;
}

static int64_t learn(struct detector *d, const char *path)
{
	FILE *f = open_or_exit(path);
	struct row r;
	double start = -1;
	int64_t now = 0;

	detector_init(d);
	while (read_row(f, &r)) {
		if (start < 0) {
			start = r.time;
		}
		now = llround((r.time - start) * 1000);
		if (now >= DETECTOR_LEARN_MS) {
			break;
		}
		detector_process(d, r.id, r.extended, r.dlc, now);
	}
	fclose(f);
	return DETECTOR_LEARN_MS;
}

static void evaluate(const struct detector *learned, int64_t offset, const char *path)
{
	static bool attacked[MAX_SECONDS];
	static bool alerted[MAX_SECONDS];
	struct detector d = *learned;
	FILE *f = open_or_exit(path);
	long rules[RULES] = {0};
	struct row r;
	double start = -1;
	double first_attack = -1;
	double first_alert = -1;
	int seconds = 0;
	int attack_s = 0, hit_s = 0, normal_s = 0, false_s = 0;

	memset(attacked, 0, sizeof(attacked));
	memset(alerted, 0, sizeof(alerted));

	while (read_row(f, &r)) {
		if (start < 0) {
			start = r.time;
		}
		double t = r.time - start;
		int s = t < 0 ? 0 : (int)t;

		if (s >= MAX_SECONDS) {
			break;
		}
		if (s + 1 > seconds) {
			seconds = s + 1;
		}
		if (r.attack) {
			attacked[s] = true;
			if (first_attack < 0) {
				first_attack = t;
			}
		}
		enum verdict v = detector_process(&d, r.id, r.extended, r.dlc,
						  offset + llround(t * 1000));
		if (v == VERDICT_OK || v == VERDICT_LEARNING) {
			continue;
		}
		rules[v]++;
		alerted[s] = true;
		if (first_attack >= 0 && first_alert < 0) {
			first_alert = t;
		}
	}
	fclose(f);

	for (int s = 0; s < seconds; s++) {
		if (attacked[s]) {
			attack_s++;
			hit_s += alerted[s];
		} else {
			normal_s++;
			false_s += alerted[s];
		}
	}

	const char *name = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;

	printf("%s,%d,%d,%d,%d,", name, attack_s, hit_s, normal_s, false_s);
	if (first_alert >= 0) {
		printf("%.0f", (first_alert - first_attack) * 1000);
	}
	for (int v = VERDICT_UNKNOWN_ID; v < RULES; v++) {
		printf(",%ld", rules[v]);
	}
	printf("\n");
}

int main(int argc, char **argv)
{
	struct detector d;

	if (argc < 3) {
		fprintf(stderr, "Usage: %s attack-free.csv capture.csv...\n", argv[0]);
		return 1;
	}

	int64_t offset = learn(&d, argv[1]);

	printf("capture,attack_seconds,detected_seconds,normal_seconds,false_alarm_seconds,first_alert_ms");
	for (int v = VERDICT_UNKNOWN_ID; v < RULES; v++) {
		printf(",%s", rule_names[v]);
	}
	printf("\n");
	for (int i = 2; i < argc; i++) {
		evaluate(&d, offset, argv[i]);
	}
	return 0;
}
