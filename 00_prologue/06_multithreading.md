# Multithreading
"Multiple CPUs *should* be faster than one CPU, right?"

A "core" is a physical concept: a physical processing unit on a CPU package/
chip, that you can hand instructions to and it will execute them.

A "thread" is an OS term. You can give the OS a thread and the expectation is
that the OS will hand that thread to a core. It represents an instruction
stream that needs to be executed.

Multithreading can have two significant advantages, for a given problem size:
1. You can utilize more physical CPU cores
2. By splitting the problem into multiple smaller problems, each smaller problem
   can have better cache utilization. We increase the overall amount of L1 and L2
   cache memory available to us. 2x cores = 2x L1/L2 cache.

When writing multithreaded code, one performance bottleneck you may start bumping
into is the memory bandwidth of the CPU, since that is "shared" by all the cores
(though not necessarily equally...)

This is arguably the only multiplier that can be as significant as waste, given
the core counts that are in play in datacentre servers.
