#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

#include "detector.h"

#define ALERT_LED_MS   1000
#define ALERT_PRINT_MS 200

struct rx_item {
	struct can_frame frame;
	int64_t time_ms;
};

K_MSGQ_DEFINE(rx_queue, sizeof(struct rx_item), 256, 8);

static const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));
static const struct gpio_dt_spec red = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec green = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec blue = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);

static struct detector det;
static atomic_t dropped;

static void on_frame(const struct device *dev, struct can_frame *frame, void *user_data)
{
	struct rx_item item = {.frame = *frame, .time_ms = k_uptime_get()};

	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	if (k_msgq_put(&rx_queue, &item, K_NO_WAIT) != 0) {
		atomic_inc(&dropped);
	}
}

static const char *verdict_text(enum verdict v)
{
	switch (v) {
	case VERDICT_UNKNOWN_ID:
		return "unknown ID";
	case VERDICT_BAD_LENGTH:
		return "wrong length for ID";
	case VERDICT_HIGH_RATE:
		return "abnormal rate for ID";
	default:
		return "none";
	}
}

static void set_leds(bool r, bool g, bool b)
{
	gpio_pin_set_dt(&red, r);
	gpio_pin_set_dt(&green, g);
	gpio_pin_set_dt(&blue, b);
}

static int setup(void)
{
	const struct can_filter std_all = {.id = 0, .mask = 0, .flags = 0};
	const struct can_filter ext_all = {.id = 0, .mask = 0, .flags = CAN_FILTER_IDE};
	int ret;

	if (!device_is_ready(can_dev) || !gpio_is_ready_dt(&red) ||
	    !gpio_is_ready_dt(&green) || !gpio_is_ready_dt(&blue)) {
		printk("Error: CAN or LEDs not ready\n");
		return -ENODEV;
	}

	gpio_pin_configure_dt(&red, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&green, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&blue, GPIO_OUTPUT_INACTIVE);

	ret = can_add_rx_filter(can_dev, on_frame, NULL, &std_all);
	if (ret < 0) {
		printk("Error: standard filter [%d]\n", ret);
		return ret;
	}
	ret = can_add_rx_filter(can_dev, on_frame, NULL, &ext_all);
	if (ret < 0) {
		printk("Error: extended filter [%d]\n", ret);
		return ret;
	}

	ret = can_start(can_dev);
	if (ret != 0) {
		printk("Error: CAN start [%d]\n", ret);
	}
	return ret;
}

int main(void)
{
	struct rx_item item;
	bool announced = false;
	int64_t red_until = 0;
	int64_t next_print = 0;
	uint32_t suppressed = 0;
	atomic_val_t last_dropped = 0;

	if (setup() != 0) {
		return 0;
	}

	detector_init(&det);
	printk("Sensor started. Waiting for normal CAN traffic...\n");

	while (1) {
		bool got = k_msgq_get(&rx_queue, &item, K_MSEC(50)) == 0;
		int64_t now = k_uptime_get();

		if (got) {
			bool ext = (item.frame.flags & CAN_FRAME_IDE) != 0;
			enum verdict v = detector_process(&det, item.frame.id, ext,
							  item.frame.dlc, item.time_ms);

			if (v != VERDICT_LEARNING && v != VERDICT_OK) {
				red_until = now + ALERT_LED_MS;
				if (now >= next_print) {
					printk("ALERT: %s 0x%X (%s), length %u, %u suppressed\n",
					       verdict_text(v), item.frame.id, ext ? "extended" : "standard",
					       item.frame.dlc, suppressed);
					next_print = now + ALERT_PRINT_MS;
					suppressed = 0;
				} else {
					suppressed++;
				}
			}
		}

		bool armed = detector_is_armed(&det, now);

		if (armed && !announced) {
			announced = true;
			printk("Learning done: %u known IDs. Monitoring.\n",
			       (unsigned int)det.count);
			for (size_t i = 0; i < det.count; i++) {
				printk("  0x%X\n", det.known[i] & 0x7FFFFFFFu);
			}
			if (det.table_full) {
				printk("Warning: ID table is full\n");
			}
		}

		if (atomic_get(&dropped) != last_dropped) {
			last_dropped = atomic_get(&dropped);
			printk("Warning: %ld frames dropped in total\n", (long)last_dropped);
		}

		if (now < red_until) {
			set_leds(true, false, false);
		} else {
			set_leds(false, armed, !armed);
		}
	}
}
