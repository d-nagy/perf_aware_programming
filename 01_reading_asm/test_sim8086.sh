#!/bin/bash

test_file_asm=$1

# Steps:
#  1. assemble test file
#  2. disassemble it using sim8086
#  3. assemble the disassembly
#  4. compare the reassembled file with original assembly

test_file_bin=$(mktemp)
nasm -o "$test_file_bin" "$test_file_asm"

dis_asm=$(mktemp)
dis_stderr=$(mktemp)
./sim8086 "$test_file_bin" >|"$dis_asm" 2>"$dis_stderr"

reassembled_bin=$(mktemp)
nasm -o "$reassembled_bin" "$dis_asm"

diff <(xxd "$test_file_bin") <(xxd "$reassembled_bin")
status=$?

if [[ $status == 0 ]]; then
  echo "PASS :)"
else
  echo "FAIL :("
  echo "============================="
  echo "sim8086 stderr:"
  echo "-----------------------------"
  cat "$dis_stderr"
  echo "============================="
  echo "test file asm:"
  echo "-----------------------------"
  cat "$test_file_asm"
  echo "============================="
  echo "disassembly:"
  echo "-----------------------------"
  cat "$dis_asm"
  echo "============================="
fi

rm "$test_file_bin"
rm "$dis_asm"
rm "$dis_stderr"
rm "$reassembled_bin"

exit $status
