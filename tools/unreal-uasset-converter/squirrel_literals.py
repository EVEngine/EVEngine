"""Literal encoding shared by the Unreal-to-EveScript data generators."""
import json
import math


def string(value: str) -> str:
    if not isinstance(value, str):
        raise ValueError('EveScript string literal requires text')
    return json.dumps(value, ensure_ascii=False)


def number(value: float, precision: str = '.9g') -> str:
    if type(value) not in (int, float):
        raise ValueError('EveScript numeric literal requires a finite number')
    try:
        finite = math.isfinite(value)
    except OverflowError:
        finite = False
    if not finite:
        raise ValueError('EveScript numeric literal requires a finite number')
    encoded = format(float(value), precision)
    return encoded if any(marker in encoded for marker in '.eE') else encoded + '.0'
