# Instructions per clock cycle
The second big multiplier is "IPC" or "ILP":
- IPC: instructions per clock cycle
- ILP: instruction-level parallelism

See scalar_add_loops.c for different loop optimization techniques that work by
trying to improve ILP and thus increase IPC.

Loop unrolling is the first basic technique, which aims to lower the overhead
of loop maintenance by doing more work per loop iteration.

The second basic technique is to split the sum into multiple sums so that the
CPU can issue multiple add instructions in parallel. The naive sum represents
a single, very long, serial dependency chain. Each subsequent add operation
works on the output of the previous, so the CPU has to execute them one by one.

By updating multiple sums within the loop body, we increase the number of serial
dependency chains which allows the processor to run more instructions in
parallel, improving IPC.

