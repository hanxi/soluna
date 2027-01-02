"""Register the Soluna bindings after emdawnwebgpu's own JS library."""
from pathlib import Path

LICENSE = "MIT"
deps = ["emdawnwebgpu"]


def linker_setup(ports, settings):
    settings.JS_LIBRARIES.append(str(Path(__file__).resolve().with_suffix(".js")))


def get(ports, settings, shared):
    return []


def clear(ports, settings, shared):
    pass
