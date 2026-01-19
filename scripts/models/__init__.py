def strip_code_wrapper(code: str):
    lines = code.strip().split("\n")
    if lines[0].startswith("```") and lines[-1].startswith("```"):
        return "\n".join(lines[1:-1])
    return code
