import subprocess
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET


def run(path, seed, out, success=False):
    result = subprocess.run(
        ["build/foldseat", path, str(seed), out], capture_output=True, text=True
    )
    assert result.returncode == (0 if success else 1), result
    return result.stdout


with tempfile.TemporaryDirectory() as tmp:
    box = Path("examples/box.obj")
    bad = Path(tmp) / "input.obj"
    sheet = Path(tmp) / "sheet.svg"
    assert "1624.80" in run(box, 17, sheet, True)
    drawing = ET.parse(sheet)
    assert len(drawing.findall(".//{*}polygon")) == 20
    labels = [e.text for e in drawing.findall(".//{*}text")]
    assert all(labels.count(str(n)) == 2 for n in range(1, 8))
    original = sheet.read_bytes()
    multi = Path(tmp) / "best.svg"
    result = subprocess.check_output(
        ["build/foldseat", box, "1", multi, "20"], text=True
    )
    chosen = int(result.split()[1])
    scores = []
    for seed in range(1, 21):
        data = subprocess.check_output(
            ["build/foldseat", box, str(seed)], text=True
        ).split(",")
        scores.append((int(data[2]), float(data[3])))
    assert chosen == 1 + scores.index(max(scores))
    run(box, chosen, sheet, True)
    assert multi.read_bytes() == sheet.read_bytes()
    for start, count in [("4294967295", "2"), ("1", "0")]:
        proc = subprocess.run(
            ["build/foldseat", box, start, multi, count], capture_output=True
        )
        assert proc.returncode == 1
    run(box, 17, sheet, True)
    assert original == sheet.read_bytes()
    for seed in ["-1", "23x", "4294967296"]:
        run(box, seed, sheet)
    for old, new in [
        ("v 0 0 0", "v nan 0 0"),
        ("f 4 3 2 1", ""),
        ("f 4 3 2 1", "f 1 2 3 4"),
        ("f 4 3 2 1", "f 4 3 2 9"),
        ("f 4 3 2 1", "f 4 2 3 1"),
        ("v 0 0 0", "v 0 0 2"),
    ]:
        bad.write_text(box.read_text().replace(old, new))
        run(bad, 1, sheet)
    run(box, 17, Path(tmp) / "not-svg")
    run(box, 17, Path(tmp) / "missing" / "out.svg")
    bad.write_text(box.read_text().replace("40", "1"))
    run(bad, 17, sheet)
    assert original == sheet.read_bytes()
print("SVG replay and rejection checks passed")
