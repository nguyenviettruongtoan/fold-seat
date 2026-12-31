"""Prepare the MIT-licensed benchmark inputs locally."""

import math
from pathlib import Path
from urllib.request import urlopen

SOURCE = "https://raw.githubusercontent.com/thinks/platonic-solids/ead421162b2efbbf2e385f13f5c4d39ffb387554"
SOLIDS = [
    "4_tetrahedron",
    "6_hexahedron",
    "8_octahedron",
    "12_dodecahedron",
    "20_icosahedron",
]
CACHE = Path(".cache")


def normal(vertices, face):
    p, q, r = [vertices[i - 1] for i in face[:3]]
    a, b = [[x - y for x, y in zip(v, p)] for v in (q, r)]
    n = [a[i - 2] * b[i - 1] - a[i - 1] * b[i - 2] for i in range(3)]
    return tuple(x / math.hypot(*n) for x in n)


def merge(vertices, triangles):
    # Each Platonic solid has just one face per outward normal.
    groups = {}
    for tri in triangles:
        n = normal(vertices, tri)
        key = next((k for k in groups if math.dist(k, n) < 1e-4), n)
        edges = groups.setdefault(key, set())
        for a, b in zip(tri, tri[1:] + tri[:1]):
            if (b, a) in edges:
                edges.remove((b, a))
            else:
                edges.add((a, b))
    for edges in groups.values():
        chain = dict(edges)
        face = [min(chain)]
        while len(face) < len(edges):
            face.append(chain[face[-1]])
        if len(set(face)) != len(face) or chain[face[-1]] != face[0]:
            raise ValueError("Broken face loop")
        yield face


def download(name):
    path = CACHE / name
    if not path.exists():
        with urlopen(f"{SOURCE}/{name}", timeout=30) as response:
            data = response.read()
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return path.read_text()


def restore(value):
    # Recover the golden ratio before merging coplanar triangles.
    phi = (1 + math.sqrt(5)) / 2
    exact = {1.61803: phi, 0.618034: phi - 1}
    return math.copysign(exact.get(abs(value), abs(value)), value)


def prepare():
    download("LICENSE")
    for solid in SOLIDS:
        lines = download(f"models/{solid}.obj").splitlines()
        vertices = [
            tuple(restore(float(x)) for x in line.split()[1:])
            for line in lines
            if line.startswith("v ")
        ]
        triangles = [
            list(map(int, line.split()[1:])) for line in lines if line.startswith("f ")
        ]
        faces = list(merge(vertices, triangles))
        if len(faces) != int(solid.split("_")[0]):
            raise ValueError(f"Unexpected face count for {solid}")
        length = math.dist(*(vertices[i - 1] for i in faces[0][:2]))
        for variant, scale in {
            "regular": (1, 1, 1),
            "pressed": (1.3, 1, 0.55),
            "tall": (0.7, 0.85, 1.5),
        }.items():
            path = CACHE / f"{solid}-{variant}.obj"
            with path.open("w") as out:
                for v in vertices:
                    print(
                        "v", *(32 * x * s / length for x, s in zip(v, scale)), file=out
                    )
                for face in faces:
                    print("f", *face, file=out)
            yield solid, variant, path


if __name__ == "__main__":
    print(len(list(prepare())), "meshes ready")
