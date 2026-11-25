# Waste
Number 1 multiplier for why programs get very slow: waste.

Literal waste: many instructions going into CPU are nothing to do with the actual
*work* your program is trying to do.

## Adding numbers
To demonstrate waste, we will use the example of adding two numbers together.

In x64 assembly language, two common instructions used for addition are:
```asm
ADD A,B       ; A+=B
LEA C,[A+B]   ; C=A+B (LEA = "Load Effective Address")
```

Question:
- How much waste in a Python program that adds two numbers together? What about
  C?

We know the baseline is 1 instruction on x64.

Turns out CPython needs >100 instructions to do the same thing (Cpython 3.11.1
needed ~180 instructions...)
