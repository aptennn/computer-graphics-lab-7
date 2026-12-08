#pragma once

#include "geometry.h"

#include <iosfwd>

namespace geometry {

// Лаба 9 — Егор — обмен OBJ: позиции, грани и их атрибуты vt/vn.
Polyhedron readObj(std::istream& input);
void writeObj(std::ostream& output, const Polyhedron& model);

} // namespace geometry
