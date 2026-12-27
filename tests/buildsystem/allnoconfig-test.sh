#!/bin/bash
set -euo pipefail

post_pass() {
  :
}

post_fail() {
  echo -e "${RED}===== Test Log =====${NC}"
  cat build-log.log
  echo -e "${RED}===== Failed .config =====${NC}"
  cat .config
  echo -e "${RED}===== Log End =====${NC}"
}

run_test() {
builddir="$(mktemp -d)"
clean() {
  rm -rf "$builddir"
}
trap clean EXIT INT STOP TERM
scripts/make-standalone-builddir.sh "$builddir"
pushd "$builddir" > /dev/null
{
  make allnoconfig
  sed -i 's/# CONFIG_WERROR is not set/CONFIG_WERROR=y/' .config
  make
} > build-log.log 2>&1 && pass || fail
popd > /dev/null
}

. tests/include/starttest.sh

# vim: set ft=sh ts=2 sw=2 et:
