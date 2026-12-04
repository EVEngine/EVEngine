"""Shared validation for measurements produced by the native render benchmark."""

import math


def require_timings(metrics, fields):
    if not isinstance(metrics, dict):
        raise ValueError("timings must be an object")
    for field in fields:
        value = metrics.get(field)
        if type(value) not in (int, float) or value < 0 or not math.isfinite(value):
            raise ValueError(f"invalid timing: {field}")


def reject_nonfinite(token):
    raise ValueError(f"nonfinite JSON number: {token}")


def finite_float(token):
    value = float(token)
    if not math.isfinite(value):
        reject_nonfinite(token)
    return value
