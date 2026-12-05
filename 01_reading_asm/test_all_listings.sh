#!/bin/bash -e

for file in ./*.asm; do
  echo "Testing $file:"
  ./test_sim8086.sh "$file"
done
