# 5-Day Plan (complete version)

**Robotics Software Engineer** · every topic of the full plan, in 5 days, with Claude writing the code and real robot recordings (NVIDIA r2b)

| Day | Focus | She ends the day with |
|---|---|---|
| 1 | C++ foundations + 3 warm-up programs | All Part 1 labs, mission tracker, logger, caching proxy |
| 2 | Project 1: Robot sensor pipeline | ROS 2 + DDS pipeline, latency, QoS, sync, CI |
| 3 | Project 2: Edge AI vision + data logging | Inference node, optimization table, black box, triage |
| 4 | Linux, debugging, hardware, fleet | Jitter, core dump, virtual CAN + ros2_control, Fleet Monitor F1–F4 |
| 5 | Capstone + interview | One-command robot stack, demo video, system design, 2 mocks |

**Pace:** Claude writes the code. Her job is to predict, run, check and explain.

## The loop for every step

| Step | What happens |
|---|---|
| 1. Learn | Claude explains the idea in simple words, with a tiny example |
| 2. Predict | She writes what she expects before running (counts, crash or not, which is faster) |
| 3. Build | Claude writes the code and walks her through every important line |
| 4. Check | She runs it. Tests, ASan/TSan and benchmarks decide if it's right |
| 5. Explain | She writes 3–5 lines in `CONCEPTS.md` in her own words. Claude grades them |
| 6. Quiz | 3 interview questions per step, 5 more at the end of the day |

The graded `CONCEPTS.md` files become her interview revision notes.

## Fast-track CLAUDE.md (put it at the top of the repo)

```markdown
# Fast-track tutor mode
I'm preparing for an interview. Explain from zero, simply.
- Write the code for me, then walk me through every important line.
- Before I run anything, ask me to predict the result. After, compare.
- Check everything with tools: tests, ASan, TSan, benchmarks.
- After each step I write 3-5 lines in CONCEPTS.md. Grade them: what's wrong,
  what's missing, what an interviewer would ask next.
- Then ask me 3 interview questions. At the end of the day, 5 more and a list
  of what to revise.
- Keep moving: about 30-45 minutes per step.
```

## Making it work in practice

| Tip | Why |
|---|---|
| She hand-writes 3 things from memory: the bounded queue, the data-race fix, a basic ROS 2 publisher/subscriber | These are the likely live-coding questions |
| Check progress at the end of Day 1 | If she's more than 2–3 steps behind, start using the drop order right away |
| Go deepest on: threads + queue, move semantics, QoS/DDS, Jetson optimization, debugging | The topics interviews ask most |

---

## Setup

| Machine | Use it for |
|---|---|
| Linux laptop (Ubuntu 24.04) | Main machine: ROS 2 Jazzy (native), Docker, gdb, perf, Valgrind, TSan, virtual CAN, v4l2loopback, core dumps, TensorRT if it has an NVIDIA GPU |
| MacBook M3 | C++ labs (use lldb, not gdb), ARM64 Docker images (same chip family as a Jetson) |
| Foxglove Studio | Desktop app to see live ROS 2 data (plots, images, 3D). Connects to `foxglove_bridge` running in Docker or on the Linux laptop |
| Real robot data | **NVIDIA r2b dataset 2023**: one small sequence (LiDAR + stereo camera + IMU, time-synced, CC BY 4.0). Backup: **JKK sample MCAP**. Replaces the webcam. Check each licence before a public repo |
| Fleet Monitor repo | Her existing project (Stage 4 done). Used on Day 4 (F1–F4) and in the capstone |

No NVIDIA GPU is needed for the plan. Only the optional TensorRT part of Day 3 step 6 needs one, on the Linux laptop. On the Mac, Docker runs on the CPU, and Apple's CoreML (outside Docker) is the hardware-acceleration comparison.

### Repo layout

```text
robotics-learning/
  CLAUDE.md               <- fast-track tutor mode
  day1-cpp/               <- labs 1.1-1.6 + warm-ups 2.1-2.3
  project1-sensor-pipe/   <- Docker, ROS 2, DDS, pipelines
  project2-edge-ai/       <- camera HAL, inference, bags, black box
  day4-systems/           <- Linux, debugging, CAN, ros2_control
  capstone/               <- the mini robot stack
  notes/                  <- graded CONCEPTS.md + revision sheets
Fleet Monitor stays in its own repo (new folders: ros2_bridge/, triage/)
```

## Ideas that come back

| Idea | First learned | Comes back in |
|---|---|---|
| A sensor behind an interface | Day 1 step 10 | D2 lifecycle drivers · D3 camera HAL · capstone |
| Passing data between threads | Day 1 step 14 | D1 caching proxy · D2 logger · D3 frame queue, black box |
| Dropping old data on purpose | Day 1 step 15 | D2 QoS "keep last", slow consumer · D3 frame queue |
| Not copying big data | Day 1 step 8 | D2 composition · D3 shared memory, moving frames |
| Safe sharing between threads | Day 1 step 11 | D1 caching proxy · D4 race in ROS 2 |
| Automatic cleanup (RAII) | Day 1 step 4 | D4 graceful shutdown · D4 CAN hardware interface |
| Building and packaging | Day 1 step 1 | D2 Docker + CI · D4 Fleet Monitor CI |
| Measuring before optimizing | Day 1 step 9 | D2 latency · D3 optimization ladder · D4 jitter |

## When stuck, go back to

| If this is confusing | Go back to (max 30 minutes, then redo its quiz) |
|---|---|
| Executors, callback groups, races in a node | Day 1 steps 11–14 (threads, queue) |
| QoS "keep last", dropped messages | Day 1 step 15 (drop-oldest queue) |
| Composition, zero-copy, slow pipelines | Day 1 steps 8–9 (copies and moves) |
| Lifecycle drivers, plugins, camera HAL | Day 1 step 10 (sensor interface) |
| A ROS 2 package that won't build | Day 1 steps 1–2 (CMake) |
| Leaks or crashes in a node | Day 1 steps 4–6 (RAII, smart pointers), then build with ASan |

## Real recordings vs fake sensors

| Use real r2b recordings for | Keep fake sensors for (why) |
|---|---|
| Detector on real LiDAR (D2 step 5) | Lifecycle drivers: she controls the states (D2 step 4) |
| Camera + IMU sync (D2 step 11) | Latency harness: exact sizes, 1 KB–4 MB (D2 step 10) |
| Foxglove dashboard (D2 step 14) | QoS loss + slow consumer: controlled rates (D2 steps 7, 12) |
| Camera HAL, big images, inference (D3 steps 2–7) | MockSensor and all tests: fixed values |
| Bag toolkit + triage (D3 steps 9, 11) | Fleet Monitor F1–F4: its fault log is the answer key |
| Virtual camera feed (D4 step 9) + capstone (D5) | — |

---

## Day 1: C++ foundations + warm-up programs (about 10 hours)

**In simple words:** the C++ ideas all robot software is built on, one small lab each, plus three small complete programs. Days 2–4 reuse this code.

| # | Step (her plan section) | Learns | Checked by |
|---|---|---|---|
| 1 | **1.1.1** Repo skeleton: one library, one program, one test; Debug + Release | CMake targets, linking | Builds from a clean folder with one command |
| 2 | **1.1.2** Tooling: GoogleTest, ASan/TSan switches, `CMakePresets.json` | Test setup, sanitizers | `--preset asan` catches a planted bug |
| 3 | **2.1** Robot mission tracker: CLI + JSON file | Classes, `enum class`, JSON | Unit test per command |
| 4 | **1.2.1** RAII `SerialPort` wrapper: no copy, move allowed | RAII, rule of 5 | Open-file count same before and after |
| 5 | **1.2.2** Build your own `UniquePtr<T>` | Templates, ownership | Matches `std::unique_ptr` in tests; ASan clean |
| 6 | **1.2.3** Ownership puzzle: `shared_ptr` cycle, fixed with `weak_ptr` | Reference cycles | LeakSanitizer: leak before, none after |
| 7 | **2.2** Sensor reading logger: avg/min/max, time ranges, CSV | chrono, map, algorithms | Known inputs give known answers |
| 8 | **1.3.1** Copy counter: 4 MB `ImageFrame` | Copies vs moves, RVO | Predictions match the counts |
| 9 | **1.3.2** Copy vs move benchmark: 1,000 frames, 3-step pipeline | Measuring properly | Averaged results table |
| 10 | **1.4.1–1.4.2** Sensor interface + factory (FakeLidar, FakeImu, MockSensor) | Virtual, override, vtable, slicing, factory | ASan catches missing virtual destructor |
| 11 | **1.5.1** Data race lab: fix with mutex, then atomic | Mutex, atomic | TSan silent; count exact |
| 12 | **1.5.2** Deadlock lab: find with debugger, fix with `scoped_lock` | Deadlocks | 10,000 rounds, no freeze |
| 13 | **1.5.3** Wait-for-data + clean shutdown (`condition_variable`, `jthread`) | Predicates, spurious wakeups | Exits within 1 s; TSan clean |
| 14 | **1.6.1** Blocking `BoundedQueue<T>` with `close()` | Producer–consumer | 1M items exactly once, 100 runs under TSan |
| 15 | **1.6.2** Drop-oldest queue: fast producer, slow consumer | Dropping old data | Table of data age and drops |
| 16 | **2.3** Caching proxy: sockets, thread pool on the queue, LRU cache | Thread pools, LRU, sockets | Load test; hits faster than misses; TSan clean |

**Evening:** revision sheet R1 (C++) + Claude quiz. Practise writing the bounded queue from memory.

> *"Day 1 of my 5-day plan, step 1: repo skeleton. Follow CLAUDE.md."*

---

## Day 2: Project 1, Robot sensor pipeline (about 10 hours)

**In simple words:** real robot recordings (NVIDIA r2b) and fake sensors publish data. A detector spots obstacles in real LiDAR data and tells a motor to stop. The pipeline is measured: latency, lost messages, sensor sync. Everything is containerized and tested by CI.

| # | Step (her plan section) | Learns | Checked by |
|---|---|---|---|
| 1 | **3.2.1** Slim multi-stage Docker image | Layers, caching | Size table before/after |
| 2 | **3.2.2** Build for amd64 + arm64 (`buildx`; arm64 native on the Mac) | Chip types | `uname -m` right in both |
| 3 | **3.3.1** Hello ROS 2: talker, listener, service, launch file | Nodes, topics, services | Drawing matches `rqt_graph` |
| 4 | **3.3.2** Fake LiDAR + IMU as lifecycle nodes, using the Day 1 Sensor interface | Lifecycle, parameters, bring-up | Publishes only when active |
| 5 | **+** Replay r2b with `ros2 bag play`; detector finds obstacles in the real LiDAR point cloud; custom alert message; fake motor that stops | Real sensor data, messages, actuators | Motor stops on real obstacles |
| 6 | **+** Logger thread using the Day 1 queue | RAII, producer–consumer | No lost rows |
| 7 | **3.3.3** QoS mismatch + packet loss with `tc netem` | Reliable vs best effort | Loss table at 0%, 5%, 20% |
| 8 | **3.3.4** DDS discovery in two containers: domain IDs, Fast DDS vs Cyclone DDS | How DDS finds nodes | She explains discovery step by step |
| 9 | **3.3.5** tf2 + URDF: robot body in RViz, convert camera point to base frame | Frames, transforms | Test converts a known point |
| 10 | **3.4.1** Latency harness: separate processes vs composition | Zero-copy | Latency chart, averages and worst case |
| 11 | **3.4.2** Sync the **real r2b camera + IMU** with `message_filters` | Timestamps, clock drift | Pairs within tolerance |
| 12 | **3.4.3** Slow consumer: vary queue depth and QoS | Backpressure | Age and drops table + recommendation |
| 13 | **+** Python analysis tool (p50/p95/p99 + chart) + pytest | Python tooling | Matches the raw data |
| 14 | **+** Stream to Foxglove Studio with `foxglove_bridge` in Docker: real LiDAR, camera, alerts, latency | Streaming for downstream teams | Live dashboard on the Mac |
| 15 | **3.2.3** GitHub Actions: build, tests under ASan, publish image | CI/CD | A broken test turns it red |

**+** = our addition to her plan. **r2b** = NVIDIA r2b real robot recordings.

**Evening:** revision sheet R4 (robot OS and fleet) + Claude quiz.

> *"Day 2: Project 1, robot sensor pipeline in ROS 2 Jazzy on my Linux laptop. Reuse my Day 1 Sensor interface and queue, and the NVIDIA r2b recordings. Follow CLAUDE.md, step 1."*

---

## Day 3: Project 2, Edge AI vision + data logging (about 10 hours)

**In simple words:** real robot camera frames (r2b) go to an AI model that finds objects, and she makes it fast under small-computer limits. Everything is recorded, a black box saves the moments before a problem, and a tool diagnoses recordings.

| # | Step (her plan section) | Learns | Checked by |
|---|---|---|---|
| 1 | **+** Export a small YOLO model to ONNX (Python) | Model deployment | Runs on one image |
| 2 | **3.7.1** Camera HAL with `pluginlib`: simulated, video-file, **recorded (r2b bag)** and mock cameras | HAL, plugins | Switch camera by parameter, no rebuild |
| 3 | **3.4.4** Real high-res r2b images between containers: buffers, `--network host`, `--ipc host`, shared memory | Fragmentation, shared memory | FPS and drops after each fix |
| 4 | **3.8.1** Inference node on **real robot frames**; time each stage | AI enablement, profiling | Per-stage chart |
| 5 | **+** Frame queue = Day 1 drop-oldest queue; move frames, never copy | Zero-copy | Frame age and drops |
| 6 | **3.8.2** Optimization ladder: FP32 → graph optimizations → INT8. **If NVIDIA GPU:** TensorRT FP16 and INT8 | Quantization, speed vs accuracy | Speed, memory, accuracy on 100 images |
| 7 | **3.8.3** Small budget (`--cpus=2 --memory=2g`), cut CPU mid-run, one-page "real Jetson" write-up | Edge and thermal limits | Claude interviews her as a Jetson engineer |
| 8 | **+** Health monitor (Python, psutil): FPS, latency, CPU, RAM | Monitoring | One status line per second |
| 9 | **3.5.1** rosbag2 toolkit on **real r2b bags**: MCAP, compression, replay at ½× and 2×, Python rate/gap report | Recording, replay | Rates match `ros2 bag info` |
| 10 | **3.5.2** Black box: last 30 s in a ring buffer, saved on `/error` | Capturing what matters | Bag holds the 30 s before the error |
| 11 | **3.5.3** Triage report: plant problems in a **real bag** (cut a sensor, add a delay), then find them | Diagnosis from data | Finds every planted problem |

**Evening:** revision sheet R2 (Python) + Claude quiz.

> *"Day 3: Project 2, edge AI vision with ROS 2 and ONNX Runtime on NVIDIA r2b camera recordings. Reuse my Day 1 interface and drop-oldest queue. Follow CLAUDE.md, step 1."*

---

## Day 4: Linux, debugging, hardware, fleet (about 10 hours)

| # | Step (her plan section) | Learns | Checked by |
|---|---|---|---|
| 1 | **3.1.1** Bash health-check script (CPU, memory, disk, temperature, processes) | Bash, `/proc`, exit codes | `shellcheck` clean; full-disk alert works |
| 2 | **3.1.2** Graceful shutdown on SIGINT/SIGTERM | Signals | File never corrupted when killed |
| 3 | **3.1.3** Run it as a systemd service with restart | systemd, journalctl | `kill -9` → back within 2 s |
| 4 | **3.6.1** Jitter study: idle, `stress-ng`, `chrt -f`, `taskset` | Scheduling, real-time Linux | Four histograms |
| 5 | **3.6.2** Race in ROS 2, fixed with callback groups | Executors | TSan clean |
| 6 | **3.6.3** Broken program clinic: slow function, leak, freeze | perf, Valgrind, gdb | Names each bug and tool before the reveal |
| 7 | **3.6.4** Crash from the field: core dump + black-box bag | Post-mortem debugging | Names the line and the input |
| 8 | **3.7.3** Virtual CAN + fake motor controller + `ros2_control` hardware interface + `diff_drive_controller` | CAN, ros2_control, bring-up | `/cmd_vel` turns wheels; `candump` shows traffic |
| 9 | **3.7.3 extra** Virtual camera (`v4l2loopback`) fed with **real r2b frames** + `v4l2_camera` + udev rule | Drivers, device names | Fixed `/dev/robot_camera` |
| 10 | **F1** Fleet Monitor: Docker Compose, health checks, CI with recall gate, amd64 + arm64 | Multi-service CI | Lower recall → pipeline red |
| 11 | **F2** ROS 2 bridge for the simulator, 3 s deadline QoS | rclpy, QoS events | Comms loss detected within 3 s |
| 12 | **F3** Fault triage from bags, scored against `fault_log` | Diagnosis, scoring | "x of 6 faults found" + reasons |
| 13 | **F4** Black box triggered by robot error codes | Realistic triggers | One bag per injected fault |

**Evening:** revision sheets R3 (design patterns) and R5 (Jetson) + Claude quiz.

> *"Day 4: Linux and debugging on my Linux laptop, then F1–F4 in my Fleet Monitor repo. Follow CLAUDE.md, step 1."*

---

## Day 5: Capstone + interview (about 9 hours)

| Time | Do | Checked by |
|---|---|---|
| Morning | **Capstone:** one software robot. Camera + IMU drivers (plugins, lifecycle) → pipeline (composition, right QoS) → inference node → black box + health monitor → errors and bags sent to the Fleet Monitor, live view in Foxglove, all running on replayed r2b robot data. One `docker compose up`. Optional: TurtleBot in Gazebo as the camera | README results table + 2-minute demo video: start it, see detections, kill a node, black box saves, replay |
| Midday | **R6 system design** out loud, all 6 questions | Claude plays the interviewer |
| Afternoon | **Mock 1, technical:** C++, threads, ROS 2, Linux, debugging | Claude's feedback list |
| Late afternoon | **Mock 2, projects:** capstone + Fleet Monitor, every design choice questioned + 30-second pitch + 5 STAR stories | Claude's feedback list |
| Evening | Company research (Agile Robots and its subsidiaries) + redo every quiz answer she got wrong | — |

**Capstone pitch:** "I built both ends: the ROS 2 stack on the robot, and the fleet tool that turns its errors into a diagnosis."

### R6 system design questions

| # | Question |
|---|---|
| 1 | Data logging for 100 robots, 50 GB a day each, slow upload |
| 2 | How should several software teams ship their apps onto the robot? |
| 3 | Roll out a new AI model to the whole fleet safely |
| 4 | "The robot sometimes stops for half a second." How do you investigate? |
| 5 | Camera-to-AI pipeline on a Jetson: 4 cameras at 30 FPS |
| 6 | Bring up a new lidar, from unboxing to customer robots |

For each: what's needed → sketch the parts → estimate the numbers → what can fail → trade-offs.

| If she falls behind, drop in this order | Never drop |
|---|---|
| 2.1, 2.2 warm-ups → 1.2.2 own unique_ptr → 3.7.3 extra camera → Gazebo in the capstone → F1 | Mocks, R6, the bounded queue |

---

## Revision sheets (she writes them, Claude grades + 15-question quiz)

| Sheet | When | Covers |
|---|---|---|
| R1 C++ | Day 1 | Stack vs heap, undefined behaviour, references vs pointers, const, lvalues/rvalues, lambdas, optional/variant/string_view, cache locality, no allocation in real-time loops, volatile is not for threads |
| R4 Robot OS + fleet | Day 2 | Namespaces and cgroups, container flags for robots (`--network host`, `--ipc host`, `--device`), NVIDIA container runtime, Yocto/Buildroot, read-only root, OTA A/B updates + rollback (Mender, RAUC, SWUpdate), canary rollout, TCP vs UDP, multicast |
| R2 Python | Day 3 | GIL, threading vs asyncio vs multiprocessing, context managers, generators, decorators, dataclasses, type hints, rclpy executors, when to use Python on a robot |
| R3 Patterns | Day 4 | RAII, factory, plugin, adapter, observer, strategy, state machine, producer–consumer, thread pool, dependency injection, why not singleton |
| R5 Jetson | Day 4 | Orin family and Thor, JetPack/L4T, CUDA, unified memory, TensorRT engines, DLA, GStreamer + NVMM, Isaac ROS/NITROS, nvpmodel, jetson_clocks, tegrastats, Nsight Systems |
| R6 System design | Day 5 | The 6 questions on the Day 5 page |

## Job ad → covered on

| Job ad | Covered on |
|---|---|
| AI Enablement | Day 3 |
| Jetson optimization, memory, thermal | Day 3 (ladder, TensorRT, small budget) + R5 |
| Sensor latency, throughput, high bandwidth | Day 2 (latency, QoS, sync) + Day 3 (4 MB frames) |
| Data logging + streaming | Day 2 logger + Foxglove streaming + Day 3 bags, black box, triage |
| Lightweight environments, containers, interfaces | Day 2 slim images, multi-arch, custom messages |
| ROS 2 integration: sensors, actuators, compute | Days 2–4 (incl. ros2_control) |
| Hardware bring-up, driver conflicts | Day 2 lifecycle drivers + Day 4 CAN, v4l2, udev |
| Timing bottlenecks, race conditions | Day 1 labs + Day 4 jitter, ROS 2 race, clinic |
| Fleet feedback | Day 3 triage + Day 4 crash, F1–F4 + capstone |
| Linux, Shell, Python, C++ | Days 1–4 (Bash on Day 4) |
| DDS | Day 2 QoS and discovery + Day 3 shared memory |
| Architecture, patterns, concurrency | Day 1 + Day 3 plugins + R3 |
| CI/CD with Docker | Day 2 + Day 4 F1 |
| English, interview | Day 5 |

---

## Glossary

| Term | Meaning in simple words |
|---|---|
| Action (ROS 2) | A long task with progress updates and the option to cancel |
| amd64 / arm64 | Most laptops' chips vs Jetson and Apple M-series chips |
| ASan | Compiler tool that finds memory bugs while the program runs |
| Atomic | A value threads can update safely without a lock |
| Backpressure | Data arriving faster than it can be handled |
| Bag (rosbag2) | A recording of ROS 2 topics that can be replayed |
| Callback group | ROS 2 setting for which callbacks may run at the same time |
| CAN bus | Simple, reliable wire protocol between the computer and motor controllers |
| CI/CD | Automatic build, test and release on every change |
| CMake target | One thing CMake builds: a library or a program |
| Composition | Several ROS 2 nodes in one process, to avoid copying |
| Condition variable | Lets a thread sleep until another thread signals a change |
| Container / image | An image is a packed program; a container is a running image |
| Core dump | Snapshot of a program's memory at the moment it crashed |
| CUDA | NVIDIA's way of running work on the GPU |
| Data race | Two threads touch the same data at once, at least one writing |
| DDS | The delivery system under ROS 2: finds nodes, moves messages |
| Deadlock | Threads waiting on each other forever |
| Domain ID | A number that splits ROS 2 networks so they can't see each other |
| Executor | Decides which ROS 2 callbacks run, on which threads |
| Factory | Code that creates the right object from a name |
| FP16 / INT8 | Smaller number formats that make models faster |
| Fragmentation | Cutting a big message into many small network packets |
| Frame (tf2) | A part's own position and direction, such as the lidar's |
| GIL | Python's lock: only one thread runs Python code at a time |
| HAL | Hardware abstraction layer: one interface hiding device details |
| Inference | Running a trained AI model on new data |
| JetPack | NVIDIA's Jetson software bundle: Linux, CUDA, TensorRT |
| Jitter | How much a repeating task's timing wobbles |
| Latency / throughput | Time for one message / data per second |
| Lifecycle node | A ROS 2 node with states: unconfigured, inactive, active |
| LRU cache | When full, forgets the least recently used item |
| MCAP | The modern file format for ROS 2 bags |
| Move semantics | Handing an object's insides over instead of copying them |
| Mutex | A lock only one thread can hold at a time |
| NITROS | NVIDIA's way of passing ROS 2 data without copying it to the CPU |
| Node / topic / service | One program with one job / a named channel / a question with one answer |
| ONNX | A standard file format for AI models |
| OTA update | Updating a robot over the network, with rollback |
| Plugin | A part loaded by name at runtime |
| Polymorphism | Many types used through one shared interface |
| QoS | Delivery rules: reliable or best effort, how many to keep |
| Quantization | Storing model numbers with less precision to make it faster |
| r2b | NVIDIA's free dataset of real robot recordings (LiDAR, cameras, IMU) |
| RAII | Grab a resource in the constructor, free it in the destructor |
| Real-time | A guarantee that work finishes on time |
| ros2_control | ROS 2 motor framework: controllers on top, hardware interfaces below |
| Rule of 0/3/5 | Which special functions a class must define |
| RVO | The compiler skipping a copy when a function returns an object |
| Shared-memory transport | Messages passed through shared memory, skipping the network |
| Signal (Linux) | A message to a process, such as "please stop" |
| Smart pointer | A pointer that frees memory automatically |
| Spurious wakeup | A sleeping thread waking up for no reason |
| systemd | The Linux program that starts and restarts other programs |
| TensorRT | NVIDIA's fast AI runtime for its GPUs |
| tf2 / URDF | Tracks and converts between frames / file describing the robot's body |
| Thermal throttling | A chip slowing itself down when too hot |
| Thread pool | A fixed group of worker threads sharing tasks |
| TSan | Compiler tool that finds data races while the program runs |
| udev rule | Gives a device a fixed name, such as /dev/robot_camera |
| Unified memory | On a Jetson, CPU and GPU share the same RAM |
| vtable | Hidden per-class table used to pick the right virtual function |
| Yocto | Builds a small custom Linux with only what the robot needs |
| Zero-copy | Passing data between parts without copying it |
