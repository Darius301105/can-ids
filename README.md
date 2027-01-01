# CAN bus intrusion detection sensor

A small sensor that listens to a CAN bus, learns what normal traffic looks like and raises an alert when something doesn't fit. It runs on an NXP FRDM-MCXN236 board and sends its alerts to Wazuh.

CAN is the network that connects the control units in a car. Messages on it don't say who sent them, so anything connected to the bus can pretend to be something else. I built this to see how far simple, explainable rules can go in catching that.

<img src="docs/boards.jpg" alt="The two boards connected over CAN" width="700">

Left: FRDM-MCXA156, the USB-CAN adapter. Right: FRDM-MCXN236, the sensor.

## How it works

```
laptop -> MCXA156 (USB-CAN) -> CAN bus -> MCXN236 (sensor) -> logger.py -> Wazuh
```

For the first 10 seconds the sensor only learns: which IDs exist, what length their messages have and how often they appear. After that it checks every message in this order:

| Alert | When | Wazuh level | MITRE ATT&CK |
| --- | --- | --- | --- |
| `bus_flood` | The whole bus is above 2x its learned rate, plus 200 messages | 12 | T1498 |
| `unknown_id` | The ID never appeared while learning | 10 | T1200 |
| `bad_length` | A known ID has a length it never had before | 7 | T1565.002 |
| `high_rate` | An ID is above 1.5x its learned rate, plus 2 messages | 10 | T1565.002 |

Rates are counted per second. The flood check comes first because a flood usually uses an unknown ID and would otherwise be reported only as `unknown_id`. Each rule sends at most one alert per second, with a count, so a flood doesn't produce thousands of lines.

The board LED is blue while learning, green while monitoring and red on an alert.

![Alerts in Wazuh](docs/wazuh-dos.png)

## Results

I ran the same `detector.c` on a PC against recorded traffic from two real cars, using the public [can-train-and-test](https://bitbucket.org/brooke-lampe/can-train-and-test) dataset.

| Car | Attack types detected | Attack seconds detected | False alarm seconds |
| --- | --- | --- | --- |
| 2011 Chevrolet Impala | 10 of 10 | 674 of 678 | 4 of 5,000 |
| 2016 Chevrolet Silverado | 10 of 10 | 551 of 551 | 3 of 3,173 |

An attack second counts as detected if there was at least one alert in it.

My first version alerted at 2x the learned rate and caught only 229 of the 678 seconds on the Impala. Two attacks doubled the rate of an ID exactly, which stayed just under the limit. I lowered it to 1.5x and then checked the new value on the second car.

On the board, the sensor analysed about 3,900 messages per second during a flood at 500 kbit/s.

To repeat the measurement you don't need the boards. Each command downloads about 400 MB:

```
scripts/evaluate.sh impala
scripts/evaluate.sh silverado
```

## Hardware

- FRDM-MCXN236, the sensor
- FRDM-MCXA156, used as a USB-CAN adapter with the [CANnectivity](https://github.com/CANnectivity/cannectivity) firmware
- 3 female-to-female jumper wires
- 2 USB cables and a Linux laptop

Both boards already have a CAN transceiver, so no extra module is needed.

| Signal | MCXN236 (J13) | MCXA156 (J22) |
| --- | --- | --- |
| CAN_H | pin 2 | pin 2 |
| GND | pin 3 | pin 3 |
| CAN_L | pin 4 | pin 4 |

Leave pin 1 (5 V) unconnected. The connectors face different directions, so follow the pin names. With the boards unpowered you should measure about 60 ohms between CAN_H and CAN_L. I got 62.1.

## Setup

I used ParrotOS. You need the [Zephyr dependencies](https://docs.zephyrproject.org/latest/develop/getting_started/index.html), [LinkServer](https://www.nxp.com.cn/design/design-center/software/development-software/mcuxpresso-software-and-tools-/linkserver-for-microcontrollers:LINKSERVER) on your `PATH`, `can-utils` and, for Wazuh, Docker with the Compose plugin.

1. Create the workspace:

   ```
   mkdir -p ~/frdm-ids && cd ~/frdm-ids
   python3 -m venv .venv
   source .venv/bin/activate
   pip install west pyserial
   west init -m https://github.com/CANnectivity/cannectivity --mr v1.5.0 .
   west update
   west packages pip --install
   west zephyr-export
   west sdk install -t arm-zephyr-eabi
   git clone https://github.com/Darius301105/can-ids
   ```

2. Connect only the MCXA156, through J21, and flash the adapter. Then move its cable to J23:

   ```
   west build -p -b frdm_mcxa156 -d build/usbcan cannectivity/app
   west flash -d build/usbcan
   ```

3. Connect the MCXN236 through J10 and flash the sensor:

   ```
   west build -p -b frdm_mcxn236 -d build/ids can-ids
   west flash -d build/ids
   ```

4. Start Wazuh. It listens only on localhost and uses the default credentials:

   ```
   can-ids/wazuh/wazuh.sh setup
   can-ids/wazuh/wazuh.sh start
   ```

   Open `https://localhost:8443`, go to Threat Hunting and search for `rule.groups: can_ids`.

## Running it

From `~/frdm-ids/can-ids`, save the alerts in one terminal:

```
source ../.venv/bin/activate
python tools/logger.py
```

Send normal traffic in another:

```
sudo ip link set can0 up type can bitrate 500000
scripts/normal.sh
```

When the LED turns green, attack from a third one:

```
cansend can0 7A1#DEADBEEF
cansend can0 100#1122334455
scripts/attack_rate.sh
scripts/attack_dos.sh
```

The unit tests run on the laptop:

```
gcc -Wall -Isrc tests/test_detector.c src/detector.c -o /tmp/test_detector && /tmp/test_detector
gcc -Wall -Isrc tests/test_alert.c src/alert.c -o /tmp/test_alert && /tmp/test_alert
```

## Code

- `src/detector.c`: learning and the four rules. It doesn't depend on the board, so the tests and the evaluation use the same file.
- `src/main.c`: receives CAN messages into a queue, calls the detector and drives the LED.
- `src/alert.c`: groups the alerts and writes them as JSON.
- `tools/logger.py`: adds a timestamp and saves the alerts.
- `tools/evaluate.c`: runs the detector on recorded traffic.
- `wazuh/`: Wazuh rules and the Docker setup.

## Problems I ran into

- **The boards didn't talk to each other.** One of them went into `error-passive`. The wiring was fine, but the other board was still running an old program and nobody acknowledged the messages.
- **The flood rule never fired.** I was updating the learned maximum during the attack too, so the limit grew with it. A unit test caught it.
- **The flood alert was missing in Wazuh.** Wazuh loads its rules at startup and was still using the old ones.

## Limitations

- If an attack is running during the 10 seconds of learning, it becomes normal.
- IDs that appear rarely can be missed while learning and cause false alarms.
- It doesn't look at the data inside messages, so a false value sent at a normal rate passes.
- It doesn't notice messages that stop arriving.
- At the start of each second of a flood, the first few hundred messages can still be reported as `unknown_id`.
- The recorded car traffic was tested on a PC, not replayed through the board.

Use the attack scripts only on your own test bus, never on a car.

## Credits

I did the wiring, flashing, testing and debugging. An AI assistant helped with the design and wrote much of the code. The project builds on Zephyr, CANnectivity, can-utils and Wazuh.
