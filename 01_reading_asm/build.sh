#!/bin/bash

source=${1:-"./sim8086.c"}
binary=${2:-"./sim8086"}

cmd="clang -Wall -Wextra -Wpedantic -Wconversion -std=c23 -g -o $binary $source"
echo Running: "$cmd"
$cmd
