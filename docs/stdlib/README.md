# Standard Library

Standard-library source files live under `cbg/`. Import names omit the `.cbg` suffix. Each source file has its own reference page:

- [Algorithms.cbg](Algorithms.md)
- [IO.cbg](IO.md)
- [Math.cbg](Math.md)
- [Math/LinearAlgebra.cbg](LinearAlgebra.md)
- [Math/LinearAlgebra/Vector.cbg](Vector.md)
- [Math/LinearAlgebra/Matrix.cbg](Matrix.md)
- [Math/LinearAlgebra/Complex.cbg](Complex.md)
- [Math/LinearAlgebra/Decomposition.cbg](Decomposition.md)
- [Math/LinearAlgebra/Solver.cbg](Solver.md)
- [Math/LinearAlgebra/Sparse.cbg](Sparse.md)
- [Math/LinearAlgebra/Geometry.cbg](Geometry.md)
- [Random.cbg](Random.md)
- [Time.cbg](Time.md)
- [Algorithms/BigInt.cbg](BigInt.md)
- [Algorithms/DSU.cbg](DSU.md)
- [Algorithms/Graph.cbg](Graph.md)
- [Algorithms/ModInt.cbg](ModInt.md)
- [Algorithms/SparseTable.cbg](SparseTable.md)
- [Algorithms/String.cbg](String.md)
- [Algorithms/String/KMP.cbg](KMP.md)
- [Algorithms/String/Manacher.cbg](Manacher.md)
- [Algorithms/String/Trie.cbg](Trie.md)
- [Algorithms/String/ACAM.cbg](ACAM.md)
- [Algorithms/String/SA.cbg](SA.md)
- [Algorithms/String/SAM.cbg](SAM.md)
- [Algorithms/String/ZFunction.cbg](ZFunction.md)

The `Math/LinearAlgebra` umbrella file also defines the `LinearAlgebra` facade, which wraps the most common entry points of the modules it imports.

The root `Algorithms.cbg` also defines the standard container classes `Deque`, `Stack`, `Queue`, `PriorityQueue`, `BitSet`, ordered/unordered sets, and ordered/unordered maps.
