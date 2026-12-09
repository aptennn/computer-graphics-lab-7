#ifndef COMPUTER_GRAPHICS7_UV_MAPPING_H
#define COMPUTER_GRAPHICS7_UV_MAPPING_H

#include "geometry.h"

namespace geometry {

    // Лаба 9 — Михаил — развёртка правильных многогранников:
    // у каждой грани своя плоскость, грань занимает весь квадрат [0, 1] x [0, 1].
    Polyhedron withFaceUv(const Polyhedron& model);

    // Глобальная плоская развёртка по доминирующей оси нормали.
    // Нужна для поверхностей и фигур вращения: текстура непрерывна по всей модели.
    Polyhedron withPlanarUv(const Polyhedron& model);

    // Заполнить UV только там, где их нет (OBJ: если vt заданы — сохраняем как есть).
    Polyhedron withFaceUvIfMissing(const Polyhedron& model);

} // namespace geometry
#endif //COMPUTER_GRAPHICS7_UV_MAPPING_H
