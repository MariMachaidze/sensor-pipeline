# A robot in a hallway that stops for people (MuJoCo)

The hallway and the people are measured from a real LiDAR recording. The robot uses the same
stop rules as the ROS 2 package `obstacle_stop`.

## Run

All commands run inside `mujoco-hallway/`. Setup, only once:

```bash
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
```

In a window (on macOS it must be `mjpython`). It repeats until you close it:

```bash
.venv/bin/mjpython sim.py react
.venv/bin/mjpython sim.py replay
.venv/bin/mjpython sim.py react --cut-lidar 2    # no LiDAR data from 2.0 to 3.5 s
```

Without a window, saves a video:

```bash
.venv/bin/python sim.py react --video out/react.mp4
.venv/bin/python sim.py replay --video out/replay.mp4
```

Tests, about 10 s:

```bash
.venv/bin/python -m pytest -q
```

## The two modes

- **react** (17 s): a person walks up to the robot, waits 3 s, turns around and leaves.
  The robot drives, brakes with its wheels, waits, and drives on.
- **replay** (4.8 s): the people from the recording, at the recorded distance from the robot.

On screen: red dots = LiDAR hits in the robot's path, blue dots = other hits. The strip on the
floor is the path up to the stop distance (2.0 m), the white line is the go distance (2.3 m).

## What the recording shows

- The obstacle is **two people side by side**, walking away. The nearest point goes from 1.2 m to 3.1 m.
- The recording robot was **driving too**, at about 0.95 m/s. So the people walked at about 1.3 m/s.
- The walls are not straight. The hallway is between 2.0 m and 3.5 m wide. The floor is at z = -0.53 m.
- The real stop rules on the real scans say GO at 2.62 s. The simulation says GO at 2.60 s.

## Good to know

- `replay` copies the distance to the robot, not the walking speed over the floor. Our robot drives
  slower than the recording robot, so the feet slide a little.
- `min_points` is 5 here, not 10. The real LiDAR reports almost every point twice, the simulated one once.
- Not measured, made up: the wall height, the grey walls at both ends, the robot's weight and motor
  force, and the exact shape of the people.
- MuJoCo 3.3.7 has two bugs that the code avoids: its fast ray casting can look through long walls
  (so walls are built from short pieces), and its distance function sometimes says 0 m for things
  that are far apart (so `nativeccd` is off).

## Files

| File | What it does |
|---|---|
| `sim.py` | the world, the LiDAR, the people, the window and the video |
| `stop_logic.py` | the stop rules, copied from `obstacle_logic.hpp`, `detector.cpp` and `motor.cpp` |
| `extract.py` | measures the recording and writes `hallway.json` (needs the bag) |
| `hallway.json` | the measurements, so `sim.py` runs without the bag |
| `test_sim.py` | the tests |

## Credit

`hallway.json` is measured from the **r2b dataset 2023** (`r2b_hallway`) by NVIDIA, licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Changed: only the LiDAR data was used, and
it was reduced to wall lines, two walking tracks and distances.
