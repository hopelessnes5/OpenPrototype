"""Count distinct renderer entries referenced in C++ models with matching tests."""
from __future__ import annotations

import json
import re
from pathlib import PurePosixPath

SLUG = "openprototype"
NAME = REPO = "OpenPrototype"
PATHS = ("research/renderer/", "research/exe/", "docs/exe/functions.json")
METRICS = [
    ("renderer", "Адреса в моделях", "Уникальные точки входа DLL из заголовков Function с полем entry в research/renderer/evidence/*.txt. Зелёная ячейка означает, что адрес встречается в файле модели .cpp с одноимённым тестом. Учитываются комментарии и упоминания вызываемых функций. Это связь с кодом, без гарантии отдельной реализации. Группа определяется первым по алфавиту файлом с этим адресом."),
    ("tests", "Модели с тестами", "Для каждого research/renderer/X.cpp ищем непустой tests/X_test.cpp. Присутствие файла не подтверждает прохождение теста."),
    ("exe", "Модели EXE", "Записи docs/exe/functions.json со статусом model и существующим файлом модели C++ среди всех записей этого отдельного реестра EXE."),
]
ENTRY = re.compile(rb"^Function:[^\r\n]*?\bentry=(?:0x)?(10[0-9a-f]{6})\b", re.I | re.M)
ADDRESS = re.compile(rb"\b0x(10[0-9a-f]{6})\b", re.I)


def measure(files, pending=None):
    seen, linked = set(), set()
    result = {}
    def add(key, name, done):
        groups = result.setdefault(key, {})
        a, b = groups.get(name, (0, 0))
        groups[name] = (a + int(done), b + 1)

    for path, body in sorted(files.items()):
        p = PurePosixPath(path)
        if p.parent.as_posix() != "research/renderer" or p.suffix != ".cpp":
            continue
        tested = bool(files.get(f"research/renderer/tests/{p.stem}_test.cpp", b"").strip())
        add("tests", p.stem.split("_")[0], tested)
        if tested:
            linked.update(addr.lower() for addr in ADDRESS.findall(body))
    for path, body in sorted(files.items()):
        p = PurePosixPath(path)
        if p.parent.as_posix() != "research/renderer/evidence" or p.suffix != ".txt":
            continue
        name = p.stem.replace("_", " ").replace("-", " ")
        for address in ENTRY.findall(body):
            address = address.lower()
            if address not in seen:
                add("renderer", name, address in linked)
                if pending is not None and address not in linked:
                    pending.setdefault(name, []).append("0x"+address.decode().upper())
                seen.add(address)
    if "docs/exe/functions.json" in files:
        entries = json.loads(files["docs/exe/functions.json"])["functions"]
        if len({item["address"].lower() for item in entries}) != len(entries):
            raise ValueError("Repeated EXE entry")
        for item in entries:
            source = item.get("source", "").split(":")[0]
            add("exe", item["subsystem"], item["status"] == "model" and
                source.endswith(".cpp") and bool(files.get(source)))
    return result
