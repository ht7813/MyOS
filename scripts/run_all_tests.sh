#!/bin/bash

if [ ! -f "Makefile" ]; then
  echo "Error: Current directory is NOT MyOS Source tree"
  exit 1
fi

find tests -name '*.sh' ! -name 'starttest.sh' -exec {} \;
