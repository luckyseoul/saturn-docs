"""film.py NAME saves verified 320x224 RGB fields and aligned stereo sound in build/NAME.{raw,wav}."""

import sys

from check import run

run(sys.argv[1], record=True)
