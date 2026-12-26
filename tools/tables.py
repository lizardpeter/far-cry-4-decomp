"""TSV tables that stay under GitHub's file limit. A table over PART bytes is written as <stem>.part-NN.tsv, each part
with the header; read_tsv takes the plain path and reads whichever form exists."""
import csv
from pathlib import Path
from tempfile import TemporaryDirectory

PART = 45 << 20
csv.field_size_limit(1 << 30)


def parts(path):
    path = Path(path)
    return [path] if path.is_file() else sorted(path.parent.glob(f"{path.stem}.part-*{path.suffix}"))


def read_tsv(path):
    """Rows as dicts, one at a time; nothing when the table doesn't exist."""
    for p in parts(path):
        with open(p, newline="", encoding="utf-8") as f:
            yield from csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE)


def write_tsv(path, header, rows):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    # A producer can read the table it is replacing, or fail halfway through a long export.
    # Stage in the same filesystem before publishing any part of the new table.
    with TemporaryDirectory(dir=path.parent) as tmp:
        files = _stage(Path(tmp) / path.name, header, rows)
        old = set(parts(path))
        for f in files:
            target = path.parent / f.name
            f.replace(target)
            old.discard(target)
        for obsolete in old:
            obsolete.unlink()


def _stage(path, header, rows):
    head = ("\t".join(header) + "\n").encode()
    files, f, size = [], None, 0
    try:
        for r in rows:
            fields = ("" if v is None else str(v).replace("\t", " ").replace("\n", " ").replace("\r", " ") for v in r)
            line = ("\t".join(fields) + "\n").encode()
            if f is None or size + len(line) > PART:
                if f:
                    f.close()
                files.append(path.parent / f"{path.stem}.part-{len(files):02d}{path.suffix}")
                f = files[-1].open("wb")
                f.write(head)
                size = len(head)
            f.write(line)
            size += len(line)
    finally:
        if f:
            f.close()
    if not files:
        path.write_bytes(head)
        return [path]
    if len(files) == 1:
        files[0].rename(path)
        return [path]
    return files
