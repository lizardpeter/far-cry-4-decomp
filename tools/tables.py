"""TSV tables that stay under GitHub's file limit. A table over PART bytes is written as <stem>.part-NN.tsv, each part
with the header; read_tsv takes the plain path and reads whichever form exists."""
import csv
from pathlib import Path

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
    for old in parts(path):
        old.unlink()
    head = "\t".join(header) + "\n"
    files, f, size = [], None, 0
    for r in rows:
        line = "\t".join("" if v is None else str(v).replace("\t", " ").replace("\n", " ") for v in r) + "\n"
        n = len(line.encode())
        if f is None or size + n > PART:
            if f:
                f.close()
            files.append(path.parent / f"{path.stem}.part-{len(files):02d}{path.suffix}")
            f = open(files[-1], "w", newline="\n", encoding="utf-8")
            f.write(head)
            size = len(head)
        f.write(line)
        size += n
    if f:
        f.close()
    if not files:
        path.write_text(head)
    elif len(files) == 1:
        files[0].rename(path)
