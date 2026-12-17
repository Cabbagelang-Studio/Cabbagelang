# `cbg/Math/LinearAlgebra/Geometry.cbg`

Import with `import "Math/LinearAlgebra/Geometry";`. Package: `cbg_linalg`.

Rotations and rigid motions for graphics, robotics and simulation, built on `Vector` and `Matrix`. Angles are in radians everywhere, and a rotation axis does not have to be normalized.

## Quaternion

A unit quaternion describing an orientation. The components are exposed as `w()`, `x()`, `y()`, `z()`; the raw field names carry a `Component` suffix so they never collide with those accessors.

| Signature | Description |
|---|---|
| `identity()` | No rotation |
| `of(double w, double x, double y, double z)` | Raw components |
| `fromAxisAngle(Vector axis, double angle)` | Rotation of `angle` around `axis` |
| `fromEuler(double roll, double pitch, double yaw)` | Intrinsic `x`, `y`, `z` rotations, applied in that order |
| `fromRotationMatrix(Matrix matrix)` | From a `3 x 3` rotation matrix |
| `w()` / `x()` / `y()` / `z()` | Components |
| `norm()` | Length |
| `normalized()` | Unit quaternion |
| `conjugate()` | `(w, -x, -y, -z)` |
| `inverse()` | Conjugate divided by the squared norm |
| `multiply(Quaternion other)` | Quaternion product, the composition of the two rotations |
| `add` / `scale(double)` / `dot(Quaternion)` | Component-wise utilities |
| `rotate(Vector vector)` | Rotate a three component vector |
| `toRotationMatrix()` | `3 x 3` rotation matrix |
| `slerp(Quaternion other, double ratio)` | Shortest arc interpolation, `ratio` in `[0, 1]` |
| `operator*(Quaternion other)` | Same as `multiply` |

`fromAxisAngle` raises `ArgumentException` for a zero axis, `normalized` and `inverse` raise `ArithmeticException` for a zero quaternion, and `fromRotationMatrix` requires a `3 x 3` matrix. `slerp` flips the target when the two orientations are more than 180 degrees apart, so the interpolation always takes the short way round, and it falls back to a normalized linear blend when the two are almost parallel, which keeps the angle computation well conditioned.

```cbg
Vector axis = Vector.of(Array.Array(0.0, 0.0, 1.0));
Quaternion quarter = Quaternion.fromAxisAngle(axis, Math.Pi / 2.0);
Vector x = Vector.of(Array.Array(1.0, 0.0, 0.0));
Vector rotated = quarter.rotate(x);
IO.printLine(rotated.toString());
IO.printf("w=%f z=%f\n", quarter.w(), quarter.z());
```

## Transform

A rigid transformation: a rotation followed by a translation.

| Signature | Description |
|---|---|
| `identity()` | Identity |
| `fromTranslation(Vector offset)` | Pure translation |
| `fromRotation(Matrix matrix)` | Pure rotation from a `3 x 3` matrix |
| `fromAxisAngle(Vector axis, double angle)` | Pure rotation |
| `fromQuaternion(Quaternion value)` | Pure rotation |
| `fromEuler(double roll, double pitch, double yaw)` | Pure rotation |
| `fromMatrix(Matrix matrix)` | From a `4 x 4` homogeneous matrix |
| `rotationMatrix()` / `translationVector()` | The two parts |
| `apply(Vector point)` | Rotate, then translate |
| `applyDirection(Vector direction)` | Rotate only, for directions and normals |
| `compose(Transform other)` | The transform that applies `other` first and then this one |
| `inverse()` | The inverse motion |
| `toMatrix()` | `4 x 4` homogeneous matrix |
| `toQuaternion()` | The rotation as a quaternion |

`compose` follows the convention `self.compose(other)` applies `other` first: the translation of `self` ends up outside. Points passed to `apply` and directions passed to `applyDirection` must have three components, and `fromMatrix` requires a `4 x 4` matrix with the last row of the affine form.

```cbg
Transform move = Transform.fromTranslation(Vector.of(Array.Array(1.0, 2.0, 3.0)));
Transform turn = Transform.fromAxisAngle(Vector.of(Array.Array(0.0, 0.0, 1.0)), Math.Pi / 2.0);
Transform both = move.compose(turn);
Vector corner = Vector.of(Array.Array(1.0, 0.0, 0.0));
Vector walked = both.apply(corner);
IO.printLine(walked.toString());
Matrix homogeneous = both.toMatrix();
IO.printLine(homogeneous.toString());
```

## Plane

A plane in Hessian normal form: `n . x + d = 0`, with `n` normalized.

| Signature | Description |
|---|---|
| `of(Vector normal, double offset)` | From a normal and an offset; both are divided by `|normal|` |
| `throughPoint(Vector point, Vector normal)` | Plane through a point |
| `throughPoints(Vector first, Vector second, Vector third)` | Plane spanned by three points |
| `normal()` / `offset()` | The two defining values |
| `signedDistance(Vector point)` | `n . x + d`, positive on the side the normal points to |
| `distance(Vector point)` | Absolute distance |
| `project(Vector point)` | Orthogonal projection onto the plane |
| `flip()` | Same plane, opposite orientation |
| `intersectLine(Vector origin, Vector direction)` | Intersection with the line `origin + t * direction` |

`of` and `throughPoint` raise `ArgumentException` for a zero normal; `throughPoints` raises it for collinear points; `intersectLine` raises `ArithmeticException` when the line is parallel to the plane. `of` scales the offset by the length of the normal, so `Plane.of(Vector.of(Array.Array(0.0, 0.0, 2.0)), -4.0)` is the plane `z = 2`.

```cbg
Plane ground = Plane.of(Vector.of(Array.Array(0.0, 0.0, 1.0)), -2.0);
Vector point = Vector.of(Array.Array(1.0, 0.0, 5.0));
IO.printf("signed=%f\n", ground.signedDistance(point));
Vector projected = ground.project(point);
IO.printLine(projected.toString());
Vector hit = ground.intersectLine(Vector.of(Array.Array(0.0, 0.0, 0.0)),
                                  Vector.of(Array.Array(0.0, 0.0, 1.0)));
IO.printLine(hit.toString());
```
