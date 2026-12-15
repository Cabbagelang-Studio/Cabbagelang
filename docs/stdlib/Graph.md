# `cbg/Algorithms/Graph.cbg`

Import with `import "Algorithms/Graph";`.

## Edge

`Edge.__init__(int to = 0, int weight = 1)` creates a directed adjacency entry with destination and weight.

## Graph API

| Signature | Description |
|---|---|
| `__init__(int size = 0)` | Create vertices |
| `size()` | Vertex count |
| `addVertex()` | Add vertex and return ID |
| `addEdge(int left, int right, int weight = 1)` | Add an undirected edge |
| `addArc(int left, int right, int weight = 1)` | Add directed arc |
| `clear()` | Clear graph |
| `infinity()` | Unreachable-distance sentinel |
| `reached(long distance)` | Test whether distance is reachable |
| `shortestPaths(int source)` | Single-source distance array |
| `Floyd()` | All-pairs distance matrix |

`shortestPaths` selects a dense or heap-based nonnegative-weight algorithm, and switches to relaxation when negative edges are present. A detected negative cycle raises `ArgumentException`. Invalid vertex indices raise `RangeException`.
