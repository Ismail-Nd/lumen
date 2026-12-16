#!/usr/bin/env python3
"""Rewrites src/i18n/en.json to list exactly the strings the sources pass to
qsTr()/tr(), keeping existing entries. A call with a count (a third argument)
gets plural forms. Other catalogs drop entries that en.json no longer has."""
import json, pathlib, re, sys

root = pathlib.Path(__file__).resolve().parent.parent
src = root / "src"
call = re.compile(r"\b(qsTr|tr)\s*\(\s*")

def literal(code, i):
    q = code[i]; i += 1; out = []
    while i < len(code) and code[i] != q:
        if code[i] == "\\" and i + 1 < len(code):
            e = code[i + 1]; out.append({"n": "\n", "t": "\t"}.get(e, e)); i += 2
        else:
            out.append(code[i]); i += 1
    return "".join(out), i + 1

def strip_comments(code):
    out, i = [], 0
    while i < len(code):
        if code.startswith("//", i):
            j = code.find("\n", i); i = len(code) if j < 0 else j
        elif code.startswith("/*", i):
            j = code.find("*/", i + 2); i = len(code) if j < 0 else j + 2
        elif code[i] in "\"'":
            _, j = literal(code, i); out.append(code[i:j]); i = j
        else:
            out.append(code[i]); i += 1
    return "".join(out)

found = {}
for f in sorted(list(src.glob("*.qml")) + list(src.glob("*.cpp")) + list(src.glob("*.h")) + list(src.glob("*.js"))):
    code = strip_comments(f.read_text())
    for m in call.finditer(code):
        i = m.end()
        if i >= len(code) or code[i] not in "\"'":
            continue
        text = ""
        while True:
            part, i = literal(code, i); text += part
            while i < len(code) and code[i].isspace(): i += 1
            if i < len(code) and code[i] == '"': continue
            break
        depth = commas = 0
        while i < len(code):
            d = code[i]
            if d in "\"'":
                _, i = literal(code, i); continue
            if d in "([{": depth += 1
            elif d in ")]}":
                if depth == 0: break
                depth -= 1
            elif d == "," and depth == 0: commas += 1
            i += 1
        found[text] = found.get(text, False) or commas >= 2

en_path = src / "i18n" / "en.json"
old = json.loads(en_path.read_text()) if en_path.exists() else {}
new = {}
for text in sorted(found, key=str.lower):
    if found[text]:
        prev = old.get(text)
        if isinstance(prev, dict):
            new[text] = prev
        else:
            one = text.replace("%Ln", "%Ln").replace("%n", "%n")
            new[text] = {"one": one, "other": text}
    else:
        new[text] = text
en_path.write_text(json.dumps(new, ensure_ascii=False, indent=2) + "\n")
for cat in (src / "i18n").glob("*.json"):
    if cat.name == "en.json": continue
    data = json.loads(cat.read_text())
    kept = {k: v for k, v in data.items() if k in new and isinstance(v, dict) == isinstance(new[k], dict)}
    cat.write_text(json.dumps(kept, ensure_ascii=False, indent=2) + "\n")
print(f"{len(new)} strings")
