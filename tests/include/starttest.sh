#!/bin/bash
set -euo pipefail

GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m'

if [ ! -f "Makefile" ]; then
  echo -e "${RED}ERROR${NC}: Current directory is NOT MyOS Source tree!" >&2
  exit 1
fi

pass() {
  echo -e "${GREEN}Pass${NC}"
  post_pass
  exit 0
}

fail() {
  echo -e "${RED}FAILED!${NC}"
  post_fail
  exit 0
}

echo -n "Running test: $0..."
run_test

# vim: set ft=sh ts=2 sw=2 et:
