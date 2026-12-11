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

# This repo
- Day 2 of "Robotics Interview 5-Day Plan v4.md": Project 1, robot sensor pipeline.
- Runs on a MacBook M3 (arm64, 8 GB RAM). ROS 2 Jazzy runs only inside Docker
  containers, not natively. Keep containers small; 8 GB is tight.
- Day 1 was not done first. When a Day 2 step needs Day 1 code (Sensor interface
  for step 4, BoundedQueue for step 6), detour to that Day 1 lab, build it in
  `day1-cpp/`, then come back.
