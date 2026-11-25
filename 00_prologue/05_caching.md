# Caching
We now need to talk about how the CPU gets things from memory and stores things
in memory.

Two main instruction types:
- LOAD (read memory)
- STORE (write memory)

When we do something like
```
ADD A, INPUT[0]
```
we end up doing a LOAD to get the `INPUT[0]` value.

We covered the dependency we had between one ADD and the next in our serial
dependency chain(s).

There is another dependency though for an ADD, which is the LOAD needed to get
the `INPUT[0]` value.

What determines how fast the LOADs are? The **cache**. This is the 4th
multiplier.

### Main memory is slow
Reading a piece of data from main memory is so slow compared to executing an
ADD instruction that there's no way we could achieve the performance we see
in scalar_add_loops.c if there wasn't something else going on.

The "something else" is a hierarchy of caches.

### Cache hierarchy
A CPU instruction operates on data stored in CPU registers, which exist on a
"register file". The name is a bit strange - it is not a software file, it is
a super duper fast memory array on the CPU core that is tiny and can be read
and written essentially more or less "instantly" for our purposes here - within
a clock cycle.

The aim is to get data into the register file to be able to perform
instructions with it.

If data is not in the register file, it needs to be LOADed.

A LOAD checks whether the data is in one of several locations. It checks these
locations in order of speed:
1. L1 cache
2. L2 cache
3. L3 cache
4. [[L4 cache]]
5. Main memory (RAM)

On an Intel Skylake CPU, the sizes and LOAD times are approximately as follows:
1. L1 cache: 32K, ~3-4 cycles
2. L2 cache: 256K, ~14 cycles
3. L3 cache: 4-8M, ~80 cycles
4. Main memory: GBs, 100s of cycles

Caches don't return a single register's worth of data at a time. They return
much more, like 64 bytes of data or more.

Also, CPUs today are primarily multi-core, with L1 and L2 caches often being
per-core and L3 and above being shared among all cores.

