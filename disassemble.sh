#!/bin/bash

filepath=$1
shift
filename=$(basename $filepath)
name_no_ext="${filename%.*}"
bin_path="./bin/$name_no_ext"
cc_flags=$@

set -x
clang -g $cc_flags $filepath -o $bin_path
llvm-objdump -d -S -M intel $bin_path
