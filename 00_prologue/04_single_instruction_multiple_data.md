# Single Instruction, Multiple Data
This brings us back to trying to reduce the number of instructions our program
runs.

The third multiplier is **SIMD**. Single CPU instructions that can operate on
multiple pieces of data at once.

### Addition example
In scalar_add_loops.c we have examples of loops that add lots of numbers
together.

We had loop bodies doing things like this (this is pseudocode):
```
ADD A, INPUT[0]
ADD B, INPUT[1]
ADD C, INPUT[2]
ADD D, INPUT[3]
```

What if we could have a single instruction that adds values from INPUT into
each of the 4 accumulators in one go?

On x64, there is an instruction set extension called SSE which provides
instructions like this.

For addition, there is an SSE instruction called `PADDD`. The `P` stands for
"packed". It can do 4 ADDs in one go.

Inside the CPU, what is going on is that now we have registers that aren't just
32 or 64 bits in size, but we have ones that are say, 128 bits, which are
divided into 4 lanes:

-------------------------------------------------------------------------
|      0..31      |     32..63      |     64..95      |     96..127     |
-------------------------------------------------------------------------

It feels like working with vectors and doing:
```
|A|   |INPUT[0]|
|B| + |INPUT[1]|
|C|   |INPUT[2]|
|D|   |INPUT[3]|
```

This saves a bunch of overhead in fetching and decoding instructions. Instead
of fetching and decoding 4 ADD instructions, we just fetch and decode a single
PADDD.

There are a few x64 SIMD extensions which each increase the number of 32-bit
lanes:
- SSE:     4 lanes
- AVX:     8 lanes
- AVX-512: 16 lanes

However, we can actually choose to use smaller lane widths for all of these.

So its more useful to talk about the overall number of bits that can be worked
on at once:
- SSE:     128 bits
- AVX:     256 bits
- AVX-512: 512 bits


## Interesting observations
I tried implementing SSE and AVX versions of the addition loops in
scalar_add_loops.c and saw that SSE was quicker but AVX was slower. This seemed
odd.

Turns out that it is because I had compiled without *any* optimizations.

Adding `-O1` compiler flag (clang) made it work.

What made me wonder about this was seeing the disassembly of the functions.

With no optimization, the AVX function had soooo many instructions moving
things around. A ton of `mov` and `vmovaps` instructions.

With `-O1`, this was all tidied up and the number of instructions was small,
and performance increased accordingly.

