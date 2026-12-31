# FoldSeat

**A printable net with a matching landing place for every glue tab.** Feed a small, closed polygon mesh to a C++20 solver. It unfolds the faces, chooses which side owns each seam and optimizes trapezoid geometry. Teal tabs match numbered gold footprints on the faces that receive them.

[Download the Word study](docs/FoldSeat.docx) · [600 paired trials](docs/trials.csv)

<img src="docs/box.png" alt="Browser capture of the generated seven-seam box sheet" width="630">

## Build and print

From the repository root on Linux with GNU Make, g++ 11 or later and Python 3.10+ for tests and the study. The solver uses the C++ standard library. The Python scripts use the standard library.

```sh
make
make test
make demo
./build/foldseat examples/box.obj 1 out/best.svg 20
```

The demo uses seed 17. The second sheet searches seeds 1 through 20, keeping the earliest optimum.

```text
Seed 17 | 6 faces | 7 seams
Minimum depth 12 mm | contact 1624.80 mm^2
Seed 6 | 6 faces | 7 seams
Minimum depth 12 mm | contact 2248.80 mm^2
```

Open `out/box.svg` or `out/best.svg` in a browser. Print at 100% on a sheet large enough for the SVG's physical dimensions. Check the 20 mm scale bar. Cut solid lines and score dashed lines. Bring like numbers together, aligning teal tabs with gold targets. The sheet illustrates the final placement. Assembly order is up to the maker.

### Your own mesh

```text
build/foldseat mesh.obj first_seed sheet.svg [count]
```

- Use millimetres. Only `v x y z`, `f i j k ...`, blanks and # comments are accepted. Indices are positive, one-based and bare. Orient adjacent faces oppositely along their common edge. See [the box](examples/box.obj).
- Supply a connected, closed, genus-zero surface with 4–100 planar, strictly convex faces of 3–64 vertices each. Limit coordinates to ±10,000 mm, edges to at least 0.01 mm and the mesh to 200 vertices. The parser checks face geometry, edge incidence, connectivity and Euler count. The caller is responsible for a non-self-intersecting solid.
- Use a uint32 seed and 1–10,000 consecutive trials without wraparound. An infeasible search exits with an error. Try another seed range or a larger model. The output directory must exist. A successful export replaces the named SVG.
- Omit the SVG for one benchmark record. The output is `overlap` or a CSV row starting with `net`, seam count, five pairs of minimum depth and area (exact, uniform, single taper, greedy, flat only), validity of the flat-only choice under both checks, search nodes and microseconds. Zero depth means no complete assignment was returned.

## What is optimized?

```text
OBJ → edge incidence → shuffled Kruskal tree → rigid face placement
                                                     ↓
SVG ← recheck ← branch and bound ← candidate conflict masks
                                        ↑            ↑
                                  flat sheet    receiving face
```

The dual spanning tree selects hinges. A breadth-first traversal maps each child's oriented edge onto the reversed parent edge. Reject sheets with overlapping face interiors. Each remaining seam gets exactly one tab. For a base length L, choose a side, depth d in {2, 4, 6, 8, 10, 12} mm and taper t in {0.65, 1.05, 1.8}. Both top corners move inward by td. Require a positive top edge. Area is d(L − td), rounded per tab to 10⁻⁶ mm² for comparison.

A candidate has two polygons. The outer trapezoid must clear all faces and other tabs. Its inward copy on the partner face must fit inside that face and clear other footprints there. Convex separating axes detect interior overlap, with edge contact allowed and tolerance 10⁻⁶ mm. Both polygons use the same edge geometry and symmetric taper.

### Exact search for a fixed net

Maximize minimum depth first, then total contact area. Try depth thresholds from 12 down to 2. Each seam has up to 36 choices in a bit mask. For each choice and neighboring seam, precompute the mask of incompatible alternatives. Iterate two safe deletions to a fixed point.

1. Drop choices that lack support in any neighboring domain.
2. Replace a choice when an earlier, at least equally valuable alternative forbids a subset of its currently forbidden choices. Earlier indices break ties without deleting both.

The first rule removes impossible assignments. The second preserves at least one optimum by substitution. Branch on the smallest unresolved domain. Summing the best remaining area on each seam bounds every completion from above. The remaining branches cover every potentially improving solution. Thus the first feasible threshold gives the optimal minimum depth and its search gives optimal rounded area. Exactness applies to the computed finite conflict graph. Floating-point geometry near contact can change that graph.

For S seams and C choices, pair generation tests O(S²C²) polygon pairs and the tables use O(S²C) machine words. Search is exponential in the worst case. The seed range samples possible trees. Longer cut edges can raise total area, and the objective ignores sheet size.

## Experiment

```sh
make study
```

Fetches [five MIT models and their license](https://github.com/thinks/platonic-solids/tree/ead421162b2efbbf2e385f13f5c4d39ffb387554) into `.cache`. The [preprocessor](study/models.py) restores rounded golden-ratio coordinates, merges coplanar triangles and scales the initial edge to 32 mm. Apply xyz multipliers (1,1,1), (1.3,1,0.55) or (0.7,0.85,1.5). Seeds 1–5 were development probes. The table uses 100–139 on the same 15 meshes. All methods see identical fixed nets. Repeated shapes and symmetric unfoldings make the 600 attempts dependent. These are descriptive results for this workload. Compare `out/trials.csv` to [the archived run](docs/trials.csv) excluding elapsed time.

**Hypothesis.** Allowing per-seam depth increases area over the strongest uniform-depth assignment at the same bottleneck. Shrinking each tab at fixed taper produces a subset of its footprint in each space, so uniform depth can always attain the same minimum in ideal geometry. Both optimizers choose sides and tapers freely.

| Shape family | Full solutions / 200 | Greedy complete | Strict area wins vs uniform | Mean area gain on solved nets |
|---|---:|---:|---:|---:|
| Regular | 200 | 172 | 40 | 5.376% |
| Pressed | 137 | 125 | 97 | 13.302% |
| Tall | 161 | 146 | 104 | 7.660% |
| All | 498 / 600 | 443 | 241 | 8.295% |

- Uniform depth tied the optimum on 257 solved nets. Gains average the paired relative changes including ties. All 102 failures concerned stretched dodecahedra or icosahedra.
- Greedy scans seams in generated order, takes the largest available area, propagates immediate conflicts and retries lower thresholds on failure. It matched minimum depth on 362 nets. **Greedy had more total area in 9 cases** at a lower minimum. For the pressed cube, seed 124, greedy scored 1,956.8 mm² at 4 mm versus 1,917.6 mm² at 12 mm.
- Fixing taper at 1.05 left 240 complete assignments. Dropping receiving-face checks returned 498 flat solutions, 472 of which failed rechecking. Only 216 exceeded the true objective. The other 256 invalid returns were tied with a valid optimum and depend on tie breaking.
- Median measured time was 732.5 µs, maximum 6,721 µs, with at most 34 search nodes. Each timing covers candidate construction, conflict masks and the full solver for one clear net, excluding unfolding, other methods, process startup and SVG. These small inputs have at most 19 seams.

Tests include 120 reduced-domain box products and 16 full-domain tetrahedron products checked by enumeration, 5,000 separating-axis comparisons against polygon clipping, independent area checks on box witnesses, invalid OBJ cases, seed-range replay and parsing the exported SVG.

## Context and limitations

[Straub & Prautzsch, §2.4](https://geom.ivd.kit.edu/downloads/pubs/pub-prautzsch-straub_2011.pdf) already model trapezoids, side choices and 2D/3D overlap clauses. [Lamina](https://github.com/marcelfarres/lamina/blob/v0.4.3/docs/folded-panels.md) documents a broader panel pipeline, [PolyZamboni](https://github.com/AntonFlorey/PolyZamboni) provides interactive Blender tooling and [Korpitsch et al.](https://doi.org/10.24132/jwscg.2020.28.6) study simulated annealing. FoldSeat isolates a discrete two-level optimum on each sampled net, includes exact uniform-depth and greedy comparisons and prints the receiving footprints. Comparison results concern the implementations in this repository.

The model covers zero-thickness final contact on individual faces. It omits moving-part collisions during folding, material thickness, tool clearance, adhesive strength, label legibility on tiny tabs and page packing. Physical builds remain untested. Code and the original box example are MIT licensed.
