# `cbg/Algorithms/Graph.cbg`

Import with `import "Algorithms/Graph";`.

## Edge

`Edge.__init__(int to = 0, int weight = 1)` creates a directed adjacency entry with destination and weight.

## TreeEdge

`TreeEdge.__init__(int from = 0, int to = 0, int weight = 1)` describes one chosen tree edge: both endpoints and its weight. `minimumSpanningTree` returns these.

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
| `minimumSpanningTree()` | Kruskal forest as an array of `TreeEdge` |
| `totalWeight(Array tree)` | Sum of the weights in a `TreeEdge` array |
| `topologicalOrder()` | Kahn order of a directed acyclic graph |
| `stronglyConnectedComponents()` | Tarjan groups, sinks first |
| `vertexBiconnectedComponents()` | Blocks: maximal subgraphs without a cut vertex |
| `edgeBiconnectedComponents()` | Groups separated by bridges |

`shortestPaths` selects a dense or heap-based nonnegative-weight algorithm, and switches to relaxation when negative edges are present. A detected negative cycle raises `ArgumentException`. Invalid vertex indices raise `RangeException`.

## Spanning trees

`minimumSpanningTree` runs Kruskal over every arc of the graph, so it treats the arc list as undirected candidates. Duplicate arcs from `addEdge` only cost comparisons; self loops are skipped by the union-find. A connected graph yields `size() - 1` edges in nondecreasing weight order, and a disconnected graph yields a spanning forest. `Graph.totalWeight` sums the returned array.

```cbg
Graph graph = new Graph(4);
graph.addEdge(0, 1, 3);
graph.addEdge(1, 2, 1);
graph.addEdge(0, 2, 2);
Array tree = graph.minimumSpanningTree();
long weight = Graph.totalWeight(tree);
```

## Topological order

`topologicalOrder` returns every vertex once, with each arc pointing forwards. A graph that holds a directed cycle raises `ArgumentException`. The order is the first one Kahn's queue produces, so vertices with an equal indegree keep their index order. Call it on directed graphs built with `addArc`.

## Components

All three component methods return an array of vertex groups, each group an `Array` of vertex indices. The methods are iterative, so deep graphs do not exhaust the call stack.

- `stronglyConnectedComponents` groups vertices that reach each other, and emits the groups sink first. On a directed acyclic graph every group holds one vertex, and the list starts at the deepest sink.
- `edgeBiconnectedComponents` groups vertices that stay connected after every bridge is cut. Within a group the vertices are ascending, and groups are ordered by their smallest vertex. Isolated vertices form single-vertex groups.
- `vertexBiconnectedComponents` lists the blocks: the maximal subgraphs without a cut vertex, where each single edge that is a bridge is a block of its own. A cut vertex appears in every block it joins, so the groups overlap; isolated vertices form single-vertex groups.

```cbg
Array groups = graph.stronglyConnectedComponents();
int index = 0;
while (index < groups.size()) {
    Array members = (Array)groups[index];
    index = index + 1;
}
```