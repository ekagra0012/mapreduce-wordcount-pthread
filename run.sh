#!/usr/bin/env bash
set -e

if [ -z "$1" ]; then
  echo "Usage: ./run.sh <num_mappers> <num_reducers>"
  echo "Runs with data/sample.txt"
  exit 1
fi

M="$1"
R="$2"

if [ -z "$R" ]; then
  R=$M
fi

./wordcount data/sample.txt "$M" "$R"