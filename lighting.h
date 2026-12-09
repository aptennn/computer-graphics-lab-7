#pragma once

#include "geometry.h"

#include <QRgb>

// Лаба 9 — Егор — параметры точечного света в мировых координатах.
struct Light {
    geometry::Point position{4.0, 4.0, 6.0};
    double ambient = 0.15;
    double diffuse = 0.85;
};

namespace lighting {

// Лаба 9 — Егор — интенсивность и цвет вершины для закраски Гуро.
double lambertFactor(const geometry::Point& n, const geometry::Point& p, const Light& light);
QRgb lambertColor(const geometry::Point& n, const geometry::Point& p, const Light& light, QRgb base);

// Лилия: Туншейдинг: квантование N·L на toonLevels ступеней 
QRgb toonColor(const geometry::Point& n, const geometry::Point& p,
               const Light& light, QRgb base, int toonLevels);

} // namespace lighting
