# Laser tracking turret (in build)

A small pan-tilt turret that uses an on-device AI vision module to detect a ball and swing a low-power laser onto it. It aims only at ball targets, and it is designed so that safety comes first.

![Build in progress](build.jpg)

## How it works

1. A camera feeds the **Grove Vision AI Module V2**, which runs ball detection on the module itself.
2. The module reports the ball's position to a **Raspberry Pi Pico 2 W** over I2C.
3. The Pico drives two **SG90 servos** on a pan-tilt head to point the laser at the ball.
4. A buzzer and LED signal a hit.

## Safety by design

Because it uses a laser (5 mW, 650 nm, Class 3R), I planned the safety before anything else:

- **Off at power-up:** the laser is switched through a transistor with a pull-down resistor, so it stays off while the controller boots.
- **Physical kill switch** in the laser's power line.
- **Tilt stop** below eye level.
- **Backstop** behind the targets, so the beam never leaves the test area.
- **Person-detection cut-off:** the laser turns off if a person is detected.

## Power design

A 12 V supply feeds a 5 V step-down converter that powers the servos only, never the Pico or the laser. Large capacitors beside the servo connectors smooth out current spikes, so moving servos can't disturb the controller.

## Hardware

| Part | Purpose |
| --- | --- |
| Raspberry Pi Pico 2 W | Main controller |
| Grove Vision AI Module V2 + OV5647 camera | On-device ball detection |
| Mini pan-tilt kit + 2 × SG90 servos | Aiming |
| 5 mW 650 nm laser diode in a fixed mount | Pointer |
| PN2222 transistor, 1 kΩ and 10 kΩ resistors | Laser switching, off at boot |
| 12 V 2 A supply + 5 V 3 A UBEC | Separate servo power |
| 470 µF capacitors | Smoothing servo current |
| Toggle switch | Laser kill switch |
| Piezo buzzer, red LED | Hit and status signals |
| LED ring light | Even lighting for steadier detection |
| ProtoMate proto board | Soldered circuit |

## Software so far

Both sketches run on the Pico 2 W (Arduino), and each is tested over the Serial Monitor before the camera is added.

| Sketch | What it tests |
| --- | --- |
| [`practice_tracking`](practice_tracking/practice_tracking.ino) | The tracking loop without a camera. You type where a "ball" is, the sketch works out where it would appear in a 240×240 camera frame, and a proportional controller steers the head towards it, with a gain you can tune while it runs. A "person in view" switch freezes everything and blocks firing, and stays frozen for 2 seconds after the person leaves. |
| [`laser_strafe_test`](laser_strafe_test/laser_strafe_test.ino) | Laser control with no camera. The head sweeps across a window you set over the backstop and only fires while it is inside that window and tilted down. It starts disarmed, disarms itself after a timeout, and any unknown command disarms it immediately. An LED shows where the laser *would* fire, so you can dry-run with the kill switch off. |

## How I built it

I wrote the code together with an AI coding assistant. I decided what it should do, worked through the code with the assistant, and tested every version on the real hardware, finding faults and checking the fixes until it worked reliably.

## Status

The hardware is soldered and assembled, and the tracking and firing logic are tested separately. Next comes connecting the Grove Vision AI module so real detections drive the tracking loop.
