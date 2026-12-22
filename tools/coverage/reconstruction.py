"""One function per image and numeric address. Shared by all three repositories."""
import json
from pathlib import PurePosixPath

LABELS = {"done": "Восстановлено", "partial": "Частично", "studied": "Изучено", "unknown": "Только адрес"}
METRICS = [(key, label, rule) for (key, label), rule in zip(LABELS.items(), [
    "Доля функций с самостоятельной реализацией C++ по реестру. Одна запись на образ и адрес. Подключение патча и упоминание адреса не дают зачёта.",
    "Восстановлена часть логики, остаются известные пробелы или расхождения.",
    "Есть разбор контракта или поведения без самостоятельной реализации.",
    "Точка входа известна, степень восстановления не установлена.",
])]
STATES = {
    "cplusplus": "done", "model": "done", "implemented": "done", "behavior_verified": "done",
    "mixed": "partial", "partial": "partial", "partially_implemented": "partial",
    "analyzed": "studied", "covered": "studied", "studied": "studied",
    "native": "unknown", "unverified": "unknown", "planned": "unknown", "discovered": "unknown",
    "unknown": "unknown", "done": "done",
}


def inventory(files, targets):
    records = {}
    for image, path in targets:
        if path not in files:
            continue
        registry = json.loads(files[path].decode("utf-8-sig"))
        for entry in registry["functions"]:
            if ".." in entry.get("address", ""):
                continue  # Historical analysis spans are not function entry points.
            relative = "rva" in entry
            address = int(entry["rva" if relative else "address"], 16)
            identity = (image, address)
            if identity in records:
                raise ValueError(f"Repeated entry {identity} in {path}")
            source = (entry.get("source") or entry.get("implementation") or "").split("#")[0].split(":")[0]
            status = STATES[entry.get("status") or entry["state"]]
            if status in ("done", "partial") and not (
                source.endswith((".cpp", ".cc", ".hpp", ".h", ".inl")) and files.get(source, b"").strip()
            ):
                status = "unknown"
            group = entry["subsystem"].replace("_", " ")
            if len(targets) > 1:
                group = image + " · " + group.removeprefix(image + " ")
            module = entry.get("module") or PurePosixPath(source).stem or entry.get("category") or image
            records[identity] = dict(image=image, address=("RVA " if relative else "") + f"0x{address:08X}",
                                     group=group, module=module.replace("_", " "), name=entry.get("name") or entry["id"],
                                     status=status, source=source)
    return list(records.values())


def summarize(records, pending=None):
    result = {}
    for item in records:
        group, status = item["group"], item["status"]
        for key in LABELS:
            groups = result.setdefault(key, {})
            count, total = groups.get(group, (0, 0))
            groups[group] = (count + int(status == key), total + 1)
        if pending is not None and status != "done":
            pending.setdefault(group, []).append(f'{item["address"]} · {item["name"]} · {LABELS[status]}')
    return result
