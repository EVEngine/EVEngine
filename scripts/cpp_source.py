"""Shared lexical masking for source-derived build declarations."""

import re
from collections import Counter
from collections.abc import Iterator

INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^">\n]+)[">]', re.MULTILINE)
INCLUDE_NEXT = re.compile(r'^\s*#\s*include_next\s*([<"])([^">\n]+)[">]', re.MULTILINE)

STRING = re.compile(r'"(?:\\.|[^"\\])*"', re.DOTALL)
ESCAPE = re.compile(r'\\(?:[0-7]{1,3}|x[0-9a-fA-F]+|u[0-9a-fA-F]{4}|U[0-9a-fA-F]{8}|\r?\n|.)', re.DOTALL)


def string_literals(text: str) -> list[str]:
    """Decode ordinary C++ string tokens after removing comments."""
    escapes = dict(zip("abfnrtv", "\a\b\f\n\r\t\v"))

    def decode(match: re.Match) -> str:
        value = match[0][1:]
        if value in {"\n", "\r\n"}:
            return ""
        if value[0] in "01234567":
            return chr(int(value, 8))
        if value[0] in "xuU":
            return chr(int(value[1:], 16))
        return escapes.get(value, value)

    return [ESCAPE.sub(decode, match[0][1:-1]) for match in STRING.finditer(mask_comments(text))]

# Same-length lexical mask: comments and literals cannot invent test declarations
# or upset the brace matching used to separate cases from adjacent helpers.
LEXEME = re.compile(
    r'//[^\n]*|/\*.*?\*/|R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"'
    r'|"(?:\\.|[^"\\])*"|(?<![A-Za-z0-9_])(?:u8|[uUL])?\'(?:\\.|[^\'\\\r\n])*\'', re.DOTALL
)
def mask_cpp(text: str) -> str:
    """Keep source positions/newlines while hiding comments and literal contents."""
    return LEXEME.sub(lambda m: re.sub(r"[^\n]", " ", m[0]), text)


def mask_comments(text: str) -> str:
    """Hide comments at their original positions, preserving literal contents."""
    return LEXEME.sub(
        lambda m: re.sub(r"[^\n]", " ", m[0]) if m[0].startswith(("//", "/*")) else m[0], text
    )


def literal_includes(text: str, *, include_next: bool = False) -> Iterator[tuple[str, str]]:
    """Yield literal include delimiters and paths, excluding comments and strings."""
    code = mask_cpp(text)
    text = mask_comments(text)
    pattern = INCLUDE_NEXT if include_next else INCLUDE
    for match in pattern.finditer(text):
        marker = text.index("#", match.start(), match.end())
        if code[marker] == "#":
            yield match.group(1), match.group(2)




def in_macro_definition(masked: str, position: int) -> bool:
    """True when `position` sits inside a `#define` body, continuation lines included.

    The script-test files define their own case macro
    (`#define TestScript(func) \\` then `TEST_CASE_FIXTURE(FilesystemTest, "FilesystemTest." #func)`),
    so the macro *definition* looks like a case declaration with a strange name -- and its body
    is on the line *after* the `#define`. Only invocations declare cases.
    """
    lines = masked.splitlines(keepends=True)
    consumed = 0
    index = 0
    for number, line in enumerate(lines):
        consumed += len(line)
        if consumed > position:
            index = number
            break
    while index >= 0:
        stripped = lines[index].strip()
        if stripped.startswith("#define"):
            return True
        # A line continued with a trailing backslash belongs to the previous line's macro.
        if index > 0 and lines[index - 1].rstrip().endswith("\\"):
            index -= 1
            continue
        return False
    return False



def macro_registration_collisions(text: str, pattern: re.Pattern) -> list[tuple[int, int]]:
    """Collisions using GCC opening lines and MSVC/Clang closing lines."""
    masked = mask_cpp(text)
    opening: Counter[int] = Counter()
    closing: Counter[int] = Counter()
    for match in pattern.finditer(masked):
        if in_macro_definition(masked, match.start()):
            continue
        depth = 1
        for index in range(match.end(), len(masked)):
            if masked[index] == "(":
                depth += 1
            elif masked[index] == ")":
                depth -= 1
                if depth == 0:
                    opening[text.count("\n", 0, match.start()) + 1] += 1
                    closing[text.count("\n", 0, index) + 1] += 1
                    break
    counts = opening | closing
    return [(line, count) for line, count in sorted(counts.items()) if count > 1]
