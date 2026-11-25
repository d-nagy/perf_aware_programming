# Performance Aware Programming Intro
At a high level:
- CPU does all the work
- Instructions go in, and CPU completes them

Performance is about how quickly CPU can complete a set of instructions.

What levers can we pull, theoretically?
1. number of instructions
2. speed of instructions

1 is straightforward.

2 is less so - CPUs have a max clock speed. However, different CPUs can take
different amounts of clock cycles to execute different instructions.

This course will always focus on these two things.

### Opinion on what happened to make software 1000x slower today than it should be
Programmers used to have a sense of the number of instructions that are running
on the CPU for a program.

CPUs also got very complicated very quickly.

Now, programmers may be less aware of what high level code gets translated down
to: lots of CPU instructions.
