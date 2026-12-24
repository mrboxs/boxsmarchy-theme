#!/usr/bin/env bash
# Keep the original Last Stop build command working.
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/build-live.sh" last-stop
