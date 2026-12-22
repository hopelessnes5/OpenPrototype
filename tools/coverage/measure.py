"""Registry inputs. All status and counting rules live in reconstruction.py."""
from reconstruction import METRICS, inventory, summarize

SLUG = 'openprototype'
NAME = 'OpenPrototype'
REPO = 'OpenPrototype'
TARGETS = (('DLL', 'docs/progress/functions.json'), ('EXE', 'docs/exe/functions.json'))
PATHS = ('research/renderer/', 'research/exe/') + tuple(path for _, path in TARGETS)


def records(files):
    return inventory(files, TARGETS)


def measure(files, pending=None):
    return summarize(records(files), pending)
