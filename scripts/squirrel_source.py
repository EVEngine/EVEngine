"""Lexical masking shared by EveScript source maintenance tools."""

import re


LEXEME = re.compile(
    r'//[^\n]*|\#[^\n]*|/\*.*?\*/|@"(?:""|[^"])*"'
    r'|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.DOTALL
)


def mask_squirrel(source: str) -> str:
    """Hide comments and literals while keeping every source offset and newline."""
    return LEXEME.sub(lambda match: re.sub(r"[^\n]", " ", match[0]), source)
